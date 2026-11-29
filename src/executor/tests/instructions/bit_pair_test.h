#pragma once

#include <array>

#include "instructions/instruction_test.h"

namespace c166::test {

// C166S V1 pp. 6-11–6-20. Cases are ordered 00, 01, 10, 11.
inline constexpr std::array<Word, 4> kLogicalBitFlags{kZero, kOverflow | kNegative,
                                                      kOverflow | kNegative, kOverflow | kCarry};
inline constexpr std::array<Word, 4> kMoveBitFlags{kZero, kNegative, kZero, kNegative};

inline void CheckBitPairs(Checks& checks, Mnemonic mnemonic, std::array<bool, 4> expected_bits,
                          const std::array<Word, 4>& expected_flags) {
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);
  constexpr Word address = 0xFD00;
  constexpr Word other_bits = 0xA550;
  constexpr Word dst_mask = 0x0002;
  constexpr Word src_mask = 0x0200;
  constexpr std::array names{"bits 00", "bits 01", "bits 10", "bits 11"};

  for (size_t i = 0; i < names.size(); ++i) {
    checks.BeginCase(names[i]);
    Prepare(machine);
    const Word src = (i & 1) ? src_mask : 0;
    machine.Write16(address, other_bits | src | ((i & 2) ? dst_mask : 0));
    ExecuteInstruction(checks, executor, mnemonic, 4, std::nullopt,
                       std::make_unique<BitOperand>(address, 1),
                       std::make_unique<BitOperand>(address, 9));
    checks.Equal("bit-addressed word", ReadWord(raw, address),
                 other_bits | src | (expected_bits[i] ? dst_mask : 0));
    CheckCompleted(checks, machine, 4, kControlPsw | expected_flags[i]);
  }
}

}  // namespace c166::test
