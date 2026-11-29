#include "instructions/bit_pair_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckBitPairs(checks, c166::Mnemonic::kBXor, {false, true, true, false}, kLogicalBitFlags);
  return checks.Result();
}
