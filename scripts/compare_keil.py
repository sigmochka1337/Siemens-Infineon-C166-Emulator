"""Compile one Embedded C++ program with Keil and compare both C166 simulators."""
import argparse
import ctypes
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import xml.etree.ElementTree as ET

DEFAULT_REGISTERS = ["PC", "PSW"] + ["R%d" % i for i in range(16)] + [
    "SP", "CP", "DPP0", "DPP1", "DPP2", "DPP3", "MDL", "MDH", "MDC", "STKOV", "STKUN"
]
INITIAL_REGISTERS = {
    "CP": 0xFC00, "SP": 0xFC00, "STKOV": 0xFA00, "STKUN": 0xFC00,
    "DPP0": 0, "DPP1": 1, "DPP2": 2, "DPP3": 3,
    "MDL": 0, "MDH": 0, "MDC": 0, "SYSCON": 0, "TFR": 0,
    **{"R%d" % i: 0 for i in range(16)}, "PSW": 0,
}


class ComparisonError(Exception):
    pass


def read_text(path):
    return path.read_text(encoding="utf-8-sig", errors="replace")


def short_path(path):
    """Old Keil tools accept ANSI paths. Use Windows short names where available."""
    path = str(Path(path).resolve())
    buffer = ctypes.create_unicode_buffer(32768)
    if ctypes.windll.kernel32.GetShortPathNameW(path, buffer, len(buffer)):
        return buffer.value
    path.encode("ascii")
    return path


def run(command, cwd, log, timeout, input_text=None, keil=False):
    options = {}
    if os.name == "nt":
        info = subprocess.STARTUPINFO()
        info.dwFlags |= subprocess.STARTF_USESHOWWINDOW
        info.wShowWindow = 0
        options["startupinfo"] = info
    try:
        completed = subprocess.run(
            [str(part) for part in command], cwd=cwd, input=input_text,
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
            text=True, encoding="utf-8", errors="replace", timeout=timeout, **options
        )
    except subprocess.TimeoutExpired as error:
        log.write_text(str(error), encoding="utf-8")
        raise ComparisonError("Timed out. See " + str(log)) from error
    if not keil:
        log.write_text(completed.stdout, encoding="utf-8")
    if completed.returncode not in ((0, 1) if keil else (0,)):
        raise ComparisonError("Command failed (%d). See %s" % (completed.returncode, log))
    return completed.stdout


def make_project(work, source, keil):
    template = keil / "c166/Examples/EC++/langec/LangEC.uvproj"
    startup = keil / "c166/LIB/START167.A66"
    tree = ET.parse(template)
    targets = tree.getroot().find("Targets")
    for item in list(targets)[1:]:
        targets.remove(item)
    target = targets[0]

    def set_value(path, value):
        node = target.find(path)
        if node is None:
            raise ComparisonError("Unexpected Keil project template field " + path)
        node.text = value

    set_value("TargetName", "Compare")
    common = "TargetOption/TargetCommonOption/"
    for key, value in {
        "OutputDirectory":".\\", "ListingPath":".\\", "OutputName":"program",
        "CreateHexFile":"1", "DebugInformation":"1",
    }.items():
        set_value(common + key, value)
    set_value("TargetOption/Target166/Target166Misc/MemoryModel", "1")
    for tool in ("C166", "Ec166"):
        set_value("TargetOption/Target166/" + tool + "/VariousControls/IncludePath",
                  short_path(source.parent))
    set_value("TargetOption/DebugOption/Simulator/RunToMain", "0")
    for node in target.findall("TargetOption/DebugOption/Simulator/*"):
        if node.tag.startswith("Restore"):
            node.text = "0"
    set_value("TargetOption/DebugOption/SimDlls/InitializationFile", "debug.ini")
    groups = target.find("Groups")
    groups.clear()
    group = ET.SubElement(groups, "Group")
    ET.SubElement(group, "GroupName").text = "Compare"
    files = ET.SubElement(group, "Files")
    for name, kind in (("runner.cpp", "8"), ("START167.A66", "2")):
        entry = ET.SubElement(files, "File")
        for key, value in (("FileName", name), ("FileType", kind), ("FilePath", name)):
            ET.SubElement(entry, key).text = value
    tree.write(work / "compare.uvproj", encoding="utf-8", xml_declaration=True)
    shutil.copyfile(startup, work / "START167.A66")
    shutil.copyfile(source, work / "input.cpp")
    (work / "runner.cpp").write_text(
        '#define main comparison_user_main\n#include "input.cpp"\n#undef main\n'
        'extern "C" void __sti__init__();\n'
        'extern "C" void _main() { __sti__init__(); }\n'
        'extern "C" void comparison_done() { for (;;) {} }\n'
        'int main() { comparison_user_main(); comparison_done(); return 0; }\n',
        encoding="ascii",
    )


def map_symbols(path):
    symbols = {}
    for address, name in re.findall(
            r"^\s*([0-9A-Fa-f]{6,8})H\s+(\S+)\s+(?:LABEL|VAR)\s", read_text(path), re.M):
        if name in {"PUBLIC", "GLOBAL", "LOCAL", "SYMBOL", "BLOCK"}:
            continue
        value = int(address, 16)
        if name in symbols and symbols[name] != value:
            raise ComparisonError("Ambiguous linker symbol " + name)
        symbols[name] = value
    return symbols


def resolve_address(value, symbols):
    if value in symbols:
        return symbols[value]
    try:
        address = int(value, 0)
    except ValueError as error:
        raise ComparisonError("Unknown symbol/address " + value) from error
    if not 0 <= address <= 0xFFFFFF:
        raise ComparisonError("Address outside C166 memory: " + value)
    return address


def memory_ranges(specs, symbols):
    ranges = []
    for spec in specs:
        try:
            name, size_text = spec.rsplit(":", 1)
            address = resolve_address(name, symbols)
            size = int(size_text, 0)
        except ValueError as error:
            raise ComparisonError("Use --memory symbol:bytes or 0xADDRESS:bytes") from error
        if size <= 0 or address + size > 0x1000000:
            raise ComparisonError("Invalid memory range " + spec)
        ranges.append({"name": name, "address": address, "size": size})
    return ranges


def keil_script(work, registers, ranges, stop):
    lines = ["LOG > keil.log"]
    lines += ["%s = 0x%X" % item for item in INITIAL_REGISTERS.items()]
    lines += ["G, 0x%X" % stop]
    for name in dict.fromkeys(["PC"] + registers):
        expression = "$" if name == "PC" else name
        lines.append('printf("REG %s=%%06lX\\n", (unsigned long)(%s));' % (name, expression))
    for index, region in enumerate(ranges):
        lines.append("SAVE memory-%d.hex 0x%X, 0x%X" % (
            index, region["address"], region["address"] + region["size"] - 1))
    lines += ["LOG OFF", "EXIT"]
    (work / "debug.ini").write_text("\n".join(lines) + "\n", encoding="ascii")


def load_hex(path):
    memory = {}
    base = 0
    ended = False
    for line in read_text(path).splitlines():
        if not line.startswith(":"):
            raise ComparisonError("Invalid HEX record in " + str(path))
        data = bytes.fromhex(line[1:])
        if len(data) < 5 or len(data) != data[0] + 5 or sum(data) & 255:
            raise ComparisonError("Invalid HEX checksum in " + str(path))
        offset = int.from_bytes(data[1:3], "big")
        kind = data[3]
        payload = data[4:-1]
        if kind == 0:
            memory.update((base + offset + i, byte) for i, byte in enumerate(payload))
        elif kind in (2, 4):
            base = int.from_bytes(payload, "big") << (4 if kind == 2 else 16)
        elif kind == 1:
            ended = True
            break
        elif kind not in (3, 5):
            raise ComparisonError("Unsupported HEX record")
    if not ended:
        raise ComparisonError("Missing HEX end record")
    return memory


def parse_registers(text, keil=False):
    pattern = r"^REG (\w+)=([0-9A-Fa-f]+)$" if keil else r"^(\w+)\s*=\s*0x([0-9A-Fa-f]+)$"
    return {name: int(value, 16) for name, value in re.findall(pattern, text, re.M)}


def run_emulator(exe, work, stop, ranges, timeout):
    addresses = sorted({
        address & ~1
        for region in ranges
        for address in range(region["address"], region["address"] + region["size"])
    })
    commands = ["set %s %X" % item for item in INITIAL_REGISTERS.items()]
    commands += ["break %X" % stop, "run", "trace"]
    commands += ["read %X" % address for address in addresses]
    commands += ["quit"]
    text = run([exe, work / "program.H86"], work, work / "emulator.log",
               timeout, "\n".join(commands) + "\n")
    if "error:" in text.lower():
        raise ComparisonError("Emulator reported an error. See " + str(work / "emulator.log"))
    # CLI prompts prefix PC and physical reads.
    text = text.replace("(c166) ", "")
    registers = parse_registers(text)
    if registers.get("PC") != stop:
        raise ComparisonError("Emulator did not reach the stop address (run limit or early trap)")
    memory = {}
    for address, value in re.findall(r"phys\[0x([0-9A-Fa-f]+)\] = 0x([0-9A-Fa-f]+)", text):
        location, word = int(address, 16), int(value, 16)
        memory[location] = word & 255
        memory[location + 1] = word >> 8
    return registers, memory


def build_emulator(repo, build_dir, timeout, work):
    run(["cmake", "-S", short_path(repo), "-B", build_dir, "-G", "Ninja",
         "-DBUILD_TESTING=OFF"], repo, work / "cmake.log", timeout)
    run(["cmake", "--build", build_dir, "--parallel", "4"],
        repo, work / "emulator-build.log", timeout)
    exe = build_dir / "c166.exe"
    if not exe.is_file():
        raise ComparisonError("Build did not produce " + str(exe))
    return exe


def compare(registers, regions, expected_regs, actual_regs, work, actual_memory):
    differences = []
    for name in registers:
        if name not in expected_regs or name not in actual_regs:
            raise ComparisonError("Missing register " + name)
        if expected_regs[name] != actual_regs[name]:
            differences.append({"register": name, "keil": expected_regs[name],
                                "emulator": actual_regs[name]})
    memory_results = []
    for index, region in enumerate(regions):
        expected = load_hex(work / ("memory-%d.hex" % index))
        expected_bytes, actual_bytes = bytearray(), bytearray()
        for address in range(region["address"], region["address"] + region["size"]):
            if address not in expected or address not in actual_memory:
                raise ComparisonError("Missing memory byte at 0x%06X" % address)
            left, right = expected[address], actual_memory[address]
            expected_bytes.append(left)
            actual_bytes.append(right)
            if left != right:
                differences.append({"address": address, "keil": left, "emulator": right})
        (work / ("keil-memory-%d.bin" % index)).write_bytes(expected_bytes)
        (work / ("emulator-memory-%d.bin" % index)).write_bytes(actual_bytes)
        memory_results.append({**region, "keil": expected_bytes.hex(),
                               "emulator": actual_bytes.hex()})
    return differences, memory_results


def main():
    parser = argparse.ArgumentParser(description=__doc__, epilog=(
        "Input must define main() and return. Keil EC166 supports Embedded C++. "
        "Memory lengths are bytes, for example --memory result:18. "
        "Exit codes: 0 match, 1 mismatch, 2 build/run/input error."))
    parser.add_argument("--cpp", type=Path, required=True, help="C++ source with main()")
    parser.add_argument("--keil", type=Path, default=Path("C:/Keil_v5"))
    parser.add_argument("--emulator", type=Path, help="existing CLI c166.exe; otherwise build it")
    parser.add_argument("--registers", default=",".join(DEFAULT_REGISTERS),
                        help="comma-separated names, or none for memory-only comparison")
    parser.add_argument("--memory", action="append", default=[], metavar="SYMBOL:BYTES",
                        help="physical address or linker symbol plus byte count; repeatable")
    parser.add_argument("--stop", default="comparison_done", help="stop symbol or physical address")
    parser.add_argument("--timeout", type=float, default=120, help="seconds per build/run stage")
    parser.add_argument("--output", type=Path, help="new directory for logs and comparison.json")
    args = parser.parse_args()
    work = None
    try:
        if os.name != "nt":
            raise ComparisonError("Keil C166 requires Windows")
        source = args.cpp.resolve(strict=True)
        keil = args.keil.resolve(strict=True)
        registers = [] if args.registers.lower() == "none" else args.registers.upper().split(",")
        if any(name not in DEFAULT_REGISTERS for name in registers):
            raise ComparisonError("Unknown register in --registers")
        if not registers and not args.memory:
            raise ComparisonError("Select registers or at least one memory range")
        if args.timeout <= 0:
            raise ComparisonError("--timeout must be positive")
        if args.output:
            work = args.output.resolve()
            work.mkdir(parents=True, exist_ok=False)
        else:
            work = Path(tempfile.mkdtemp(prefix="c166-compare-"))
        print("Artifacts: " + str(work), flush=True)
        make_project(work, source, keil)
        # Work under an ANSI path, even if --output contains Unicode.
        command_work = Path(short_path(work))
        uv = keil / "UV4/UV4.exe"
        run([uv, "-b", "compare.uvproj", "-t", "Compare", "-j0", "-o", "build.log"],
            command_work, work / "build.log", args.timeout, keil=True)
        if not (work / "program.H86").is_file():
            raise ComparisonError("Keil produced no firmware. See " + str(work / "build.log"))
        symbols = map_symbols(work / "program.M66")
        stop = resolve_address(args.stop, symbols)
        if stop & 1:
            raise ComparisonError("Stop address must be word-aligned")
        regions = memory_ranges(args.memory, symbols)
        keil_script(work, registers, regions, stop)
        print("Running Keil, stop=0x%06X" % stop, flush=True)
        run([uv, "-d", "compare.uvproj", "-t", "Compare", "-j0"],
            command_work, work / "keil.log", args.timeout, keil=True)
        text = read_text(work / "keil.log")
        if "*** error" in text.lower():
            raise ComparisonError("Keil debugger reported an error. See " + str(work / "keil.log"))
        expected = parse_registers(text, keil=True)
        if expected.get("PC") != stop:
            raise ComparisonError("Keil did not reach the requested stop address")
        if args.emulator:
            exe = args.emulator.resolve(strict=True)
        else:
            repo = Path(__file__).resolve().parents[1]
            exe = build_emulator(repo, work / "emulator-build", args.timeout, work)
        print("Running emulator: " + str(exe), flush=True)
        actual, memory = run_emulator(exe, command_work, stop, regions, args.timeout)
        differences, memory_results = compare(registers, regions, expected, actual, work, memory)
        report = {"match": not differences, "source": str(source), "emulator": str(exe),
                  "stop": stop, "keil_registers": expected, "emulator_registers": actual,
                  "memory": memory_results, "differences": differences}
        (work / "comparison.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        for diff in differences[:30]:
            name = diff.get("register", "memory[0x%06X]" % diff.get("address", 0))
            print("%s: Keil=0x%X emulator=0x%X" % (name, diff["keil"], diff["emulator"]))
        print("%s: %d registers, %d memory bytes, %d differences" % (
            "MISMATCH" if differences else "MATCH", len(registers),
            sum(region["size"] for region in regions), len(differences)))
        return 1 if differences else 0
    except (ComparisonError, OSError, ValueError, ET.ParseError) as error:
        print("ERROR: " + str(error), file=sys.stderr)
        if work:
            print("Artifacts: " + str(work), file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
