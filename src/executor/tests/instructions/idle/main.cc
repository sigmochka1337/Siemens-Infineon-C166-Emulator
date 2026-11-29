#include "instructions/instruction_test.h"

int main() {
  using namespace c166;
  using namespace c166::test;
  Checks checks;
  RawMemory raw;
  Machine machine(raw);
  Executor executor(machine);

  // C166S V1 p. 6-48. Idle stops instruction execution until an interrupt.
  checks.BeginCase("IDLE retires and pauses execution");
  Prepare(machine);
  ExecuteInstruction(checks, executor, Mnemonic::kIdle, 4);
  if (machine.Cpu().mode != CpuMode::kIdle) checks.Fail("expected idle mode");
  ExecuteInstruction(checks, executor, Mnemonic::kNop, 2);
  CheckCompleted(checks, machine, 4, kInitialPsw);

  checks.BeginCase("NMI wakes the CPU before the next instruction");
  machine.SetNmiPinLow(true);
  ExecuteInstruction(checks, executor, Mnemonic::kNop, 2);
  if (machine.Cpu().mode != CpuMode::kRunning) checks.Fail("NMI did not wake the CPU");
  CheckHardwareTrap(checks, machine, {0, 0x0008}, 0x8000);
  checks.Equal("saved IP", ReadWord(raw, kResetStackPointer - 6), kStart.offset + 4);

  checks.BeginCase("IDLE with broken protection enters the fault handler");
  machine.Reset();
  CheckProtectionFault(checks, executor, machine, raw, Mnemonic::kIdle);
  return checks.Result();
}
