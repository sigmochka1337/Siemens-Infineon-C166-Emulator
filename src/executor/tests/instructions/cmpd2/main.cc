#include "instructions/compare_update_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckCompareAndUpdate(checks, c166::Mnemonic::kCmpD2, 13, 0xFFFE, 0xFFFD);
  return checks.Result();
}
