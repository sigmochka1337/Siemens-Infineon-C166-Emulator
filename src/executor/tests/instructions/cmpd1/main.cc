#include "instructions/compare_update_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckCompareAndUpdate(checks, c166::Mnemonic::kCmpD1, 14, 0xFFFF, 0xFFFE);
  return checks.Result();
}
