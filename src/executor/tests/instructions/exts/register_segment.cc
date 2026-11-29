#include "instructions/instruction_test.h"

namespace c166::test::exts {

void TestRegisterSegment(Checks& checks) {
  using enum RegisterId;

  checks.BeginCase("EXTS register selects data addresses for two instructions");
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);
  Prepare(machine);
  machine.Write16(0xC020, 0x3456);
  machine.Write16(0x05C020, 0x1234);
  machine.WriteRegister(kR2, 0xFF05);
  ExecuteInstruction(checks, executor, Mnemonic::kExts, 2, std::nullopt,
                     std::make_unique<RegisterOperand>(kR2), std::make_unique<ImmediateOperand>(2));
  CheckCompleted(checks, machine, 2, kInitialPsw);
  ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kMDH),
                     std::make_unique<DirectMemoryOperand>(0xC020));
  checks.Equal("short SFR destination", machine.Read16(0xFE0C), 0x1234);
  machine.WriteRegister(kR3, 0xC020);
  ExecuteInstruction(checks, executor, Mnemonic::kMov, 2, std::nullopt,
                     std::make_unique<RegisterOperand>(kR4),
                     IndirectMemoryOperand::CreatePlain(kR3));
  checks.Equal("indirect load", machine.ReadRegister(kR4), 0x1234);
  ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kMDH),
                     std::make_unique<DirectMemoryOperand>(0xC020));
  checks.Equal("standard SFR and page restored", machine.ReadRegister(kMDH), 0x3456);
  CheckCompleted(checks, machine, 12, kPreservedPsw);

  // C166S V1, pp. 6-44–6-45. The segment is captured as part of EXTS.
  checks.BeginCase("EXTS latches the low byte of R15 for the following instructions");
  machine.Reset();
  Prepare(machine);
  machine.WriteRegister(kR15, 0x01FF);
  machine.Write8(0xFFFFFF, 0x42);
  ExecuteInstruction(checks, executor, Mnemonic::kExts, 2, std::nullopt,
                     std::make_unique<RegisterOperand>(kR15),
                     std::make_unique<ImmediateOperand>(2));
  ExecuteInstruction(checks, executor, Mnemonic::kMov, 2, std::nullopt,
                     std::make_unique<RegisterOperand>(kR15),
                     std::make_unique<ImmediateOperand>(0));
  ExecuteInstruction(checks, executor, Mnemonic::kMovB, 4, std::nullopt,
                     std::make_unique<RegisterOperand>(kRL4),
                     std::make_unique<DirectMemoryOperand>(0xFFFF));
  checks.Equal("R15 was overwritten", machine.ReadRegister(kR15), 0);
  checks.Equal("last byte of segment FF", machine.ReadRegister(kRL4), 0x42);
  CheckCompleted(checks, machine, 8, kPreservedPsw);

  checks.BeginCase("EXTS register requires a word GPR and a two-byte encoding");
  Prepare(machine);
  for (const RegisterId reg : {kRL0, kDPP0}) {
    CheckInvalidInstruction(checks, executor, Mnemonic::kExts, 2,
                            std::make_unique<RegisterOperand>(reg),
                            std::make_unique<ImmediateOperand>(1));
  }
  CheckInvalidInstruction(checks, executor, Mnemonic::kExts, 4,
                          std::make_unique<RegisterOperand>(kR2),
                          std::make_unique<ImmediateOperand>(1));
  CheckCompleted(checks, machine, 0, kInitialPsw);
}

}  // namespace c166::test::exts
