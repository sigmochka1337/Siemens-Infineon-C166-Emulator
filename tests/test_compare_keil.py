import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "compare_keil.py"
spec = importlib.util.spec_from_file_location("compare_keil", SCRIPT)
compare_keil = importlib.util.module_from_spec(spec)
spec.loader.exec_module(compare_keil)


class ComparisonTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.work = Path(self.temp.name)

    def tearDown(self):
        self.temp.cleanup()

    def write_hex(self):
        path = self.work / "memory-0.hex"
        path.write_text(":020000040001F9\n:0300010011223396\n:00000001FF\n")
        return path

    def test_hex_extended_address_and_checksum(self):
        path = self.write_hex()
        self.assertEqual(compare_keil.load_hex(path), {0x10001: 0x11, 0x10002: 0x22, 0x10003: 0x33})
        path.write_text(path.read_text().replace("3396", "3397"))
        with self.assertRaises(compare_keil.ComparisonError):
            compare_keil.load_hex(path)

    def test_hex_requires_eof(self):
        path = self.write_hex()
        path.write_text(":0000000000\n")
        with self.assertRaises(compare_keil.ComparisonError):
            compare_keil.load_hex(path)

    def test_linker_public_symbols_ignore_symbol_table_metadata(self):
        path = self.work / "program.M66"
        path.write_text(
            "      000020H     comparison_done LABEL --- NCODE ?PR?RUNNER\n"
            "      010200H     result VAR --- NDATA0 ?ND0?RUNNER\n"
            "      000020H     PUBLIC LABEL --- --- comparison_done\n"
            "      010200H     PUBLIC VAR --- --- result\n"
            "      000004H     SYMBOL VAR --- --- temporary\n"
        )
        self.assertEqual(compare_keil.map_symbols(path), {"comparison_done": 0x20, "result": 0x10200})

    def test_missing_register_never_matches(self):
        with self.assertRaises(compare_keil.ComparisonError):
            compare_keil.compare(["R1"], [], {"R1": 7}, {}, self.work, {})

    def test_detects_register_and_odd_byte_memory_mismatch(self):
        self.write_hex()
        region = {"name": "result", "address": 0x10001, "size": 3}
        differences, memory = compare_keil.compare(
            ["R1"], [region], {"R1": 7}, {"R1": 8}, self.work,
            {0x10001: 0x11, 0x10002: 0xFF, 0x10003: 0x33})
        self.assertEqual(differences, [
            {"register": "R1", "keil": 7, "emulator": 8},
            {"address": 0x10002, "keil": 0x22, "emulator": 0xFF}])
        self.assertEqual(memory[0]["keil"], "112233")

    def test_missing_memory_never_matches(self):
        self.write_hex()
        with self.assertRaises(compare_keil.ComparisonError):
            compare_keil.compare([], [{"name": "result", "address": 0x10001, "size": 3}],
                                 {}, {}, self.work, {})

    def test_register_parser_ignores_keil_echo(self):
        text = 'printf("REG R0=%06lX\\n", R0);\nREG R0=00FC00\n'
        self.assertEqual(compare_keil.parse_registers(text, keil=True), {"R0": 0xFC00})


if __name__ == "__main__":
    unittest.main()
