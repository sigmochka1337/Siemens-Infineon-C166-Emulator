#pragma once

#include "instructions/instruction_test.h"

namespace c166::test {

// C166S V1 pp. 6-27–6-30. Flags report the comparison before the register update.
inline void CheckCompareAndUpdate(Checks& checks, Mnemonic mnemonic, Word after_short,
                                  Word after_long, Word after_direct) {
  using enum RegisterId;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  checks.BeginCase("short immediate 15");
  Prepare(machine);
  machine.WriteRegister(kR3, 15);
  ExecuteInstruction(checks, executor, mnemonic, 2, std::nullopt,
                     std::make_unique<RegisterOperand>(kR3),
                     std::make_unique<ImmediateOperand>(15));
  checks.Equal("updated register", machine.ReadRegister(kR3), after_short);
  CheckCompleted(checks, machine, 2, kControlPsw | kZero);

  checks.BeginCase("long immediate 0x8000");
  Prepare(machine);
  machine.WriteRegister(kR3, 0);
  ExecuteInstruction(checks, executor, mnemonic, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kR3),
                     std::make_unique<ImmediateOperand>(0x8000));
  checks.Equal("updated register", machine.ReadRegister(kR3), after_long);
  CheckCompleted(checks, machine, 4, kControlPsw | kNegative | kOverflow | kCarry | kEndOfTable);

  checks.BeginCase("direct memory through DPP0");
  Prepare(machine);
  machine.WriteRegister(kR3, 0xFFFF);
  machine.WriteRegister(kDPP0, 4);
  machine.Write16(0x010120, 1);
  ExecuteInstruction(checks, executor, mnemonic, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kR3),
                     std::make_unique<DirectMemoryOperand>(0x0120));
  checks.Equal("updated register", machine.ReadRegister(kR3), after_direct);
  CheckCompleted(checks, machine, 4, kControlPsw | kNegative);

  checks.BeginCase("reject a short immediate outside four bits");
  Prepare(machine);
  CheckInvalidInstruction(checks, executor, mnemonic, 2, std::make_unique<RegisterOperand>(kR3),
                          std::make_unique<ImmediateOperand>(16));
  checks.Equal("untouched register", machine.ReadRegister(kR3), after_direct);
  CheckCompleted(checks, machine, 0, kInitialPsw);
}

}  // namespace c166::test
