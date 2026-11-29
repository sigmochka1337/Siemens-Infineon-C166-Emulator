#include "instructions/instruction_test.h"

int main() {
  using namespace c166;
  using namespace c166::test;
  using enum RegisterId;
  Checks checks;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  // C166S V1 p. 6-90. Software reset follows the machine's reset path.
  checks.BeginCase("SRST resets CPU state without changing the program image");
  Prepare(machine, kInitialPsw, {3, 0x0200});
  machine.WriteRegister(kDPP0, 7);
  machine.WriteRegister(kSP, 0xFBF0);
  machine.WriteRegister(kTFR, 0x8000);
  machine.Write16(0x0120, 0x1234);
  machine.Cpu().sequence = {Mnemonic::kExts, 3, 2};
  machine.Cpu().previous_pages[0] = 5;
  machine.Cpu().trap_frames.push_back(TrapClass::kSoftware);
  ExecuteInstruction(checks, executor, Mnemonic::kSrst, 4);
  CheckCompleted(checks, machine, {0, 0}, 0);
  checks.Equal("SP", machine.ReadRegister(kSP), kResetStackPointer);
  checks.Equal("DPP0", machine.ReadRegister(kDPP0), 0);
  checks.Equal("resolved address", machine.ResolveOperand(0x0120), 0x0120);
  checks.Equal("memory word", ReadWord(raw, 0x0120), 0x1234);
  if (!machine.Cpu().trap_frames.empty()) checks.Fail("trap frames survived reset");

  checks.BeginCase("SRST with broken protection does not reset the machine");
  machine.WriteRegister(kDPP0, 7);
  CheckProtectionFault(checks, executor, machine, raw, Mnemonic::kSrst);
  checks.Equal("DPP0", machine.ReadRegister(kDPP0), 7);
  return checks.Result();
}
