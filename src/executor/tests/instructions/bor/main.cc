#include "instructions/bit_pair_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckBitPairs(checks, c166::Mnemonic::kBOr, {false, true, true, true}, kLogicalBitFlags);
  return checks.Result();
}
