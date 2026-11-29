#include "instructions/instruction_test.h"

int main() {
  using namespace c166;
  using namespace c166::test;
  using enum RegisterId;
  Checks checks;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  // C166S V1 p. 6-76. The NMI pin level gates PWRDN.
  checks.BeginCase("PWRDN with high NMI pin has no effect");
  Prepare(machine);
  ExecuteInstruction(checks, executor, Mnemonic::kPwrdn, 4);
  if (machine.Cpu().mode != CpuMode::kRunning) checks.Fail("expected running mode");
  CheckCompleted(checks, machine, 4, kInitialPsw);

  checks.BeginCase("TFR.NMI does not drive the external pin low");
  Prepare(machine);
  machine.WriteRegister(kTFR, 0x8000);
  ExecuteInstruction(checks, executor, Mnemonic::kPwrdn, 4);
  CheckHardwareTrap(checks, machine, {0, 0x0008}, 0x8000);

  checks.BeginCase("PWRDN with low NMI pin stops the CPU until reset");
  machine.Reset();
  Prepare(machine);
  machine.SetNmiPinLow(true);
  machine.WriteRegister(kTFR, 0);
  ExecuteInstruction(checks, executor, Mnemonic::kPwrdn, 4);
  if (machine.Cpu().mode != CpuMode::kPowerDown) checks.Fail("expected power-down mode");
  machine.SetNmiPinLow(false);
  machine.SetNmiPinLow(true);
  ExecuteInstruction(checks, executor, Mnemonic::kNop, 2);
  CheckCompleted(checks, machine, 4, kInitialPsw);
  machine.Reset();
  if (machine.Cpu().mode != CpuMode::kRunning) checks.Fail("reset did not resume the CPU");
  CheckPc(checks, machine, {0, 0});

  checks.BeginCase("PWRDN protection is checked even with the NMI pin low");
  CheckProtectionFault(checks, executor, machine, raw, Mnemonic::kPwrdn);
  return checks.Result();
}
