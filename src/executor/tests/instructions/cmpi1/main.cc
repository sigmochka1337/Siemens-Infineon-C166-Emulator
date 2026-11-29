#include "instructions/compare_update_test.h"

int main() {
  using namespace c166::test;
  Checks checks;
  CheckCompareAndUpdate(checks, c166::Mnemonic::kCmpI1, 16, 1, 0);
  return checks.Result();
}
