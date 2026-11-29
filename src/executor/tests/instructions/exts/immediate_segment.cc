#include "instructions/instruction_test.h"

namespace c166::test::exts {

void TestImmediateSegment(Checks& checks) {
  using enum RegisterId;

  checks.BeginCase("EXTS immediate selects data addresses for two instructions");
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);
  Prepare(machine);
  machine.Write16(0xC020, 0x3456);
  machine.Write16(0x05C020, 0x1234);
  ExecuteInstruction(checks, executor, Mnemonic::kExts, 4, std::nullopt,
                     std::make_unique<ImmediateOperand>(0x05),
                     std::make_unique<ImmediateOperand>(2));
  CheckCompleted(checks, machine, 4, kInitialPsw);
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
  CheckCompleted(checks, machine, 14, kPreservedPsw);

  // C166S V1, pp. 3-13 and 6-44. NMI waits for every instruction in the sequence.
  for (Word count = 1; count <= 4; ++count) {
    constexpr Word kNmi = 0x8000;
    const auto case_name = std::format("EXTS #0xFF, #{} defers NMI for the exact range", count);
    checks.BeginCase(case_name);
    machine.Reset();
    Prepare(machine);
    machine.Write16(0xFFC020, 0x2468);
    ExecuteInstruction(checks, executor, Mnemonic::kExts, 4, std::nullopt,
                       std::make_unique<ImmediateOperand>(0xFF),
                       std::make_unique<ImmediateOperand>(count));
    machine.WriteRegister(kTFR, kNmi);
    for (Word step = 1; step < count; ++step) {
      ExecuteInstruction(checks, executor, Mnemonic::kNop, 2);
      CheckPc(checks, machine, {0, static_cast<Word>(kStart.offset + 4 + step * 2)});
    }
    ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                       std::make_unique<RegisterOperand>(kR0),
                       std::make_unique<DirectMemoryOperand>(0xC020));
    checks.Equal("last load uses the selected segment", machine.ReadRegister(kR0), 0x2468);
    CheckHardwareTrap(checks, machine, {0, 0x0008}, kNmi);
    checks.Equal("saved IP", ReadWord(raw, kResetStackPointer - 6),
                 kStart.offset + 8 + (count - 1) * 2);
  }

  {
    checks.BeginCase("ILLOPA ends EXTS before entering the class B handler");
    machine.Reset();
    Prepare(machine);
    machine.Write16(0xC020, 0x3456);
    machine.Write16(0x05C020, 0x1234);
    ExecuteInstruction(checks, executor, Mnemonic::kExts, 4, std::nullopt,
                       std::make_unique<ImmediateOperand>(0x05),
                       std::make_unique<ImmediateOperand>(4));
    ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                       std::make_unique<RegisterOperand>(kR0),
                       std::make_unique<DirectMemoryOperand>(0xC021));
    CheckTrap(checks, machine, raw, 8, kIllegalWord);
    ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                       std::make_unique<RegisterOperand>(kR0),
                       std::make_unique<DirectMemoryOperand>(0xC020));
    checks.Equal("handler uses DPP", machine.ReadRegister(kR0), 0x3456);
    machine.WriteRegister(kTFR, 0);
    ExecuteInstruction(checks, executor, Mnemonic::kReti, 2);
    CheckCompleted(checks, machine, 8, kInitialPsw);
    ExecuteInstruction(checks, executor, Mnemonic::kMov, 4, std::nullopt,
                       std::make_unique<RegisterOperand>(kR1),
                       std::make_unique<DirectMemoryOperand>(0xC020));
    checks.Equal("resumed instruction uses DPP", machine.ReadRegister(kR1), 0x3456);
  }

  checks.BeginCase("EXTS immediate rejects an out-of-range segment and counter");
  machine.Reset();
  Prepare(machine);
  CheckInvalidInstruction(checks, executor, Mnemonic::kExts, 4,
                          std::make_unique<ImmediateOperand>(0x100),
                          std::make_unique<ImmediateOperand>(1));
  for (const Word count : {0, 5}) {
    CheckInvalidInstruction(checks, executor, Mnemonic::kExts, 4,
                            std::make_unique<ImmediateOperand>(0x05),
                            std::make_unique<ImmediateOperand>(count));
  }
  CheckInvalidInstruction(checks, executor, Mnemonic::kExts, 2,
                          std::make_unique<ImmediateOperand>(0x05),
                          std::make_unique<ImmediateOperand>(1));
  CheckCompleted(checks, machine, 0, kInitialPsw);
}

}  // namespace c166::test::exts
