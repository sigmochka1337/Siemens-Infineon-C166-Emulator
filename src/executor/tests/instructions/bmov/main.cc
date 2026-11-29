#include "instructions/bit_pair_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckBitPairs(checks, c166::Mnemonic::kBMov, {false, true, false, true}, kMoveBitFlags);
  return checks.Result();
}
