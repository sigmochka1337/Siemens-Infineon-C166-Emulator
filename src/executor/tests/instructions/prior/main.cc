#include "instructions/instruction_test.h"

int main() {
  using namespace c166;
  using namespace c166::test;
  using enum RegisterId;
  Checks checks;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  // C166S V1 p. 6-74. Z describes the source, even if the count is zero.
  struct Case {
    const char* name;
    Word source;
    Word result;
    Word flags;
  };
  for (const auto& item : {Case{"zero", 0, 0, kZero}, Case{"already normalized", 0x8001, 0, 0},
                           Case{"lowest bit only", 1, 15, 0}}) {
    checks.BeginCase(item.name);
    Prepare(machine);
    machine.WriteRegister(kR4, item.source);
    ExecuteInstruction(checks, executor, Mnemonic::kPrior, 2, std::nullopt,
                       std::make_unique<RegisterOperand>(kR4),
                       std::make_unique<RegisterOperand>(kR4));
    checks.Equal("shift count", machine.ReadRegister(kR4), item.result);
    CheckCompleted(checks, machine, 2, kControlPsw | item.flags);
  }
  return checks.Result();
}
