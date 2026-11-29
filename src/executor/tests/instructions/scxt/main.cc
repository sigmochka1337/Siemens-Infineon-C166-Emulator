#include "instructions/instruction_test.h"

int main() {
  using namespace c166;
  using namespace c166::test;
  using enum RegisterId;
  Checks checks;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  // C166S V1 p. 6-85. Both operands are captured before the stack write.
  checks.BeginCase("SCXT CP, #data16 saves the old context pointer");
  Prepare(machine);
  ExecuteInstruction(checks, executor, Mnemonic::kScxt, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kCP),
                     std::make_unique<ImmediateOperand>(0xFA00));
  checks.Equal("new CP", machine.ReadRegister(kCP), 0xFA00);
  checks.Equal("SP", machine.ReadRegister(kSP), kResetStackPointer - 2);
  checks.Equal("stacked CP", ReadWord(raw, kResetStackPointer - 2), 0xFC00);
  CheckCompleted(checks, machine, 4, kInitialPsw);

  checks.BeginCase("SCXT SP, mem reads the source before overwriting it on the stack");
  machine.Reset();
  Prepare(machine);
  machine.Write16(kResetStackPointer - 2, 0xFABC);
  ExecuteInstruction(checks, executor, Mnemonic::kScxt, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kSP),
                     std::make_unique<DirectMemoryOperand>(kResetStackPointer - 2));
  checks.Equal("new SP", machine.ReadRegister(kSP), 0xFABC);
  checks.Equal("stacked SP", ReadWord(raw, kResetStackPointer - 2), kResetStackPointer);
  CheckCompleted(checks, machine, 4, kInitialPsw);

  checks.BeginCase("SCXT leaves its destination untouched on an illegal word read");
  machine.Reset();
  Prepare(machine);
  machine.WriteRegister(kR3, 0x4321);
  ExecuteInstruction(checks, executor, Mnemonic::kScxt, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kR3),
                     std::make_unique<DirectMemoryOperand>(0x0201));
  checks.Equal("R3", machine.ReadRegister(kR3), 0x4321);
  CheckTrap(checks, machine, raw, 4, kIllegalWord);
  return checks.Result();
}
