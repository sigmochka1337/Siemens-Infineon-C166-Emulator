#include "instructions/compare_update_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckCompareAndUpdate(checks, c166::Mnemonic::kCmpI2, 17, 2, 1);
  return checks.Result();
}
