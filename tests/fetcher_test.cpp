// Golden-векторы Fetch/Decode по C166S V1 SubSystem User's Manual, гл. 5–6.
#include <algorithm>
#include <cstdio>
#include <exception>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

#include "exceptions.h"
#include "fetcher.h"
#include "operands.h"

namespace {

using namespace c166;

class TestMachine final : public IMachine {
 public:
  Byte Read8(PhysicalAddress address) const override {
    if (address >= memory_.size()) {
      throw PhysicalAddressOutOfRange(address);
    }
    return memory_[address];
  }

  void Write8(PhysicalAddress address, Byte value) override { memory_.at(address) = value; }
  CodeAddress GetPC() const override { return pc_; }
  void SetPC(CodeAddress pc) override { pc_ = pc; }
  void ClearMemory() { std::ranges::fill(memory_, 0); }

  Word Read16(PhysicalAddress) const override { UnexpectedMachineAccess(); }
  void Write16(PhysicalAddress, Word) override { UnexpectedMachineAccess(); }
  Word ReadRegister(RegisterId) const override { UnexpectedMachineAccess(); }
  void WriteRegister(RegisterId, Word) override { UnexpectedMachineAccess(); }
  void Reset() override { UnexpectedMachineAccess(); }
  PhysicalAddress Resolve(LogicalAddress) override { UnexpectedMachineAccess(); }

 private:
  [[noreturn]] static void UnexpectedMachineAccess() {
    throw std::logic_error("Fetcher must read instruction bytes via Read8");
  }

  std::vector<Byte> memory_ = std::vector<Byte>(0x20000);
  CodeAddress pc_{};
};

int g_checks = 0;
int g_failures = 0;

void Check(bool condition, const char* expression, int line) {
  ++g_checks;
  if (!condition) {
    ++g_failures;
    std::printf("  FAIL (line %d): %s\n", line, expression);
  }
}

#define CHECK(condition) Check((condition), #condition, __LINE__)

constexpr PhysicalAddress kBase = 0x100;

void Put(TestMachine& machine, PhysicalAddress address,
         std::initializer_list<Byte> bytes) {
  PhysicalAddress current = address;
  for (Byte byte : bytes) {
    machine.Write8(current, byte);
    ++current;
  }
}

std::string FetchText(TestMachine& machine, std::initializer_list<Byte> bytes,
                      Byte* size = nullptr) {
  machine.ClearMemory();
  Put(machine, kBase, bytes);
  Fetcher fetcher(machine);
  const Instruction instruction = fetcher.Fetch(CodeAddress{0, kBase});
  if (size != nullptr) {
    *size = instruction.size;
  }
  return instruction.ToString();
}

template <typename Callable>
bool ThrowsUnreadable(Callable&& callable) {
  try {
    callable();
  } catch (const UnreadableInstruction&) {
    return true;
  } catch (...) {
    return false;
  }
  return false;
}

void TestGoldenVectors() {
  std::printf("fetcher: golden vectors\n");

  TestMachine machine;

  struct Case {
    std::initializer_list<Byte> bytes;
    Byte size;
    const char* text;
  };

  const Case cases[] = {
      // Управление, стек, системные.
      {{0xCC, 0x00}, 2, "nop"},
      {{0xCB, 0x00}, 2, "ret"},
      {{0xDB, 0x00}, 2, "rets"},
      {{0xFB, 0x88}, 2, "reti"},
      {{0xEC, 0xF3}, 2, "push R3"},
      {{0xFC, 0xF3}, 2, "pop R3"},
      {{0xEC, 0x88}, 2, "push PSW"},
      {{0xFC, 0x88}, 2, "pop PSW"},
      {{0xEC, 0x09}, 2, "push SP"},
      {{0xEC, 0x08}, 2, "push CP"},
      {{0xEC, 0x00}, 2, "push DPP0"},
      {{0xEC, 0x07}, 2, "push MDL"},
      {{0xEC, 0x06}, 2, "push MDH"},
      {{0xEC, 0x87}, 2, "push MDC"},
      {{0xEC, 0x0A}, 2, "push STKOV"},
      {{0xEC, 0x0B}, 2, "push STKUN"},
      {{0xEB, 0xF3}, 2, "retp R3"},
      {{0xEB, 0x88}, 2, "retp PSW"},
      {{0xEB, 0x09}, 2, "retp SP"},
      {{0x9B, 0x02}, 2, "trap #0x0001"},
      {{0xA5, 0x5A, 0xA5, 0xA5}, 4, "diswdt"},
      {{0xB5, 0x4A, 0xB5, 0xB5}, 4, "einit"},
      {{0x0A, 0x86, 0x3F, 0x2E}, 4, "bfldl 0xFF0C, #0x002E, #0x003F"},
      {{0x1A, 0xF6, 0xF0, 0xAB}, 4, "bfldh 0xFFEC, #0x00F0, #0x00AB"},
      {{0xA7, 0x58, 0xA7, 0xA7}, 4, "srvwdt"},
      {{0x87, 0x78, 0x87, 0x87}, 4, "idle"},
      {{0x97, 0x68, 0x97, 0x97}, 4, "pwrdn"},
      {{0xB7, 0x48, 0xB7, 0xB7}, 4, "srst"},
      {{0xC6, 0x08, 0x00, 0xFA}, 4, "scxt CP, #0xFA00"},
      {{0xD6, 0xF3, 0x00, 0x30}, 4, "scxt R3, 0x3000"},
      {{0xC6, 0xE2, 0x34, 0x12}, 4, "scxt 0xFFC4, #0x1234"},
      {{0xD6, 0x09, 0x00, 0x30}, 4, "scxt SP, 0x3000"},
      {{0x6A, 0xF2, 0x00, 0xA3}, 4, "band 0xFD00.3, 0xFFE4.10"},
      {{0x2A, 0x80, 0x7F, 0xF0}, 4, "bcmp 0xFDFE.0, 0xFF00.15"},
      {{0x4A, 0x00, 0xFF, 0x1F}, 4, "bmov 0xFFFE.15, 0xFD00.1"},
      {{0x3A, 0xEF, 0xF0, 0x29}, 4, "bmovn 0xFFE0.9, 0xFFDE.2"},
      {{0x5A, 0xF1, 0xF2, 0x34}, 4, "bor 0xFFE4.4, 0xFFE2.3"},
      {{0x7A, 0x86, 0x87, 0xB5}, 4, "bxor 0xFF0E.5, 0xFF0C.11"},
      {{0x2B, 0x3F}, 2, "prior R3, R15"},
      {{0x80, 0xF3}, 2, "cmpi1 R3, #0x000F"},
      {{0x86, 0xF3, 0xFF, 0xFF}, 4, "cmpi1 R3, #0xFFFF"},
      {{0x82, 0xF3, 0x00, 0x30}, 4, "cmpi1 R3, 0x3000"},
      {{0x90, 0x0F}, 2, "cmpi2 R15, #0x0000"},
      {{0x96, 0xFF, 0x00, 0x80}, 4, "cmpi2 R15, #0x8000"},
      {{0x92, 0xFF, 0xFE, 0xFF}, 4, "cmpi2 R15, 0xFFFE"},
      {{0xA0, 0x10}, 2, "cmpd1 R0, #0x0001"},
      {{0xA6, 0xF0, 0x34, 0x12}, 4, "cmpd1 R0, #0x1234"},
      {{0xA2, 0xF0, 0x00, 0x30}, 4, "cmpd1 R0, 0x3000"},
      {{0xB0, 0x2E}, 2, "cmpd2 R14, #0x0002"},
      {{0xB6, 0xFE, 0xFF, 0x00}, 4, "cmpd2 R14, #0x00FF"},
      {{0xB2, 0xFE, 0x00, 0x30}, 4, "cmpd2 R14, 0x3000"},
      {{0xD1, 0x80}, 2, "extr #0x0001"},
      {{0xD1, 0x90}, 2, "extr #0x0002"},
      {{0xD1, 0xA0}, 2, "extr #0x0003"},
      {{0xD1, 0x00}, 2, "atomic #0x0001"},
      {{0xD1, 0x10}, 2, "atomic #0x0002"},

      // EXTended: #seg8/#pag10 и Rw, пределы #irang2.
      {{0xD7, 0x00, 0xFF, 0x00}, 4, "exts #0x00FF, #0x0001"},
      {{0xDC, 0x3F}, 2, "exts R15, #0x0004"},
      {{0xD7, 0x50, 0x34, 0x02}, 4, "extp #0x0234, #0x0002"},
      {{0xDC, 0x62}, 2, "extp R2, #0x0003"},
      {{0xD7, 0xA0, 0x43, 0x00}, 4, "extsr #0x0043, #0x0003"},
      {{0xDC, 0x91}, 2, "extsr R1, #0x0002"},
      {{0xD7, 0xF0, 0xFF, 0x03}, 4, "extpr #0x03FF, #0x0004"},
      {{0xDC, 0xC0}, 2, "extpr R0, #0x0001"},

      // Ветвление.
      {{0xBB, 0x17}, 2, "callr +23"},
      {{0xDA, 0x01, 0x34, 0x12}, 4, "calls 0x01:0x1234"},
      {{0xFA, 0x03, 0x34, 0x12}, 4, "jmps 0x03:0x1234"},
      {{0xCA, 0x20, 0x34, 0x12}, 4, "calla cc_Z, 0x1234"},
      {{0xEA, 0x80, 0x34, 0x12}, 4, "jmpa cc_C, 0x1234"},
      {{0xAB, 0x22}, 2, "calli cc_Z, [R2]"},
      {{0x9C, 0x94}, 2, "jmpi cc_NC, [R4]"},
      {{0xE2, 0xF0, 0x34, 0x12}, 4, "pcall R0, 0x1234"},
      {{0xE2, 0x88, 0x34, 0x12}, 4, "pcall PSW, 0x1234"},

      // JB/JNB/JBC/JNBS + BSET/BCLR (P3.10 = 0xFFC4.10).
      {{0x8A, 0xE2, 0x06, 0xA0}, 4, "jb 0xFFC4.10, +6"},
      {{0x9A, 0xE2, 0x05, 0xA0}, 4, "jnb 0xFFC4.10, +5"},
      {{0xAA, 0xE2, 0x04, 0xA0}, 4, "jbc 0xFFC4.10, +4"},
      {{0xBA, 0xE2, 0x03, 0xA0}, 4, "jnbs 0xFFC4.10, +3"},
      {{0xAF, 0xE2}, 2, "bset 0xFFC4.10"},
      {{0xAE, 0xE2}, 2, "bclr 0xFFC4.10"},
      {{0x0F, 0xE2}, 2, "bset 0xFFC4.0"},
      {{0x0F, 0x00}, 2, "bset 0xFD00.0"},
      {{0x0E, 0xE2}, 2, "bclr 0xFFC4.0"},
      {{0x8A, 0xE2, 0x06, 0x00}, 4, "jb 0xFFC4.0, +6"},

      // ALU, word.
      {{0x00, 0x01}, 2, "add R0, R1"},
      {{0x10, 0x01}, 2, "addc R0, R1"},
      {{0x20, 0x01}, 2, "sub R0, R1"},
      {{0x30, 0x01}, 2, "subc R0, R1"},
      {{0x40, 0x01}, 2, "cmp R0, R1"},
      {{0x08, 0x01}, 2, "add R0, #0x0001"},
      {{0x48, 0x03}, 2, "cmp R0, #0x0003"},
      {{0x46, 0xF0, 0x34, 0x12}, 4, "cmp R0, #0x1234"},
      {{0x48, 0x09}, 2, "cmp R0, [R1]"},
      {{0x48, 0x0D}, 2, "cmp R0, [R1+]"},
      {{0x42, 0xF0, 0x34, 0x12}, 4, "cmp R0, 0x1234"},
      {{0x08, 0x1E}, 2, "add R1, [R2+]"},
      {{0x18, 0x09}, 2, "addc R0, [R1]"},
      {{0x14, 0xF0, 0x34, 0x12}, 4, "addc 0x1234, R0"},
      {{0x32, 0xF0, 0x34, 0x12}, 4, "subc R0, 0x1234"},
      {{0x06, 0xF0, 0x34, 0x12}, 4, "add R0, #0x1234"},
      {{0x02, 0xF0, 0x34, 0x12}, 4, "add R0, 0x1234"},
      {{0x04, 0xF0, 0x34, 0x12}, 4, "add 0x1234, R0"},
      {{0x76, 0xE2, 0x00, 0x04}, 4, "or 0xFFC4, #0x0400"},
      {{0x66, 0xE3, 0xFF, 0xF7}, 4, "and 0xFFC6, #0xF7FF"},
      {{0x06, 0xE2, 0x01, 0x00}, 4, "add 0xFFC4, #0x0001"},
      {{0x74, 0xF0, 0xC4, 0xFF}, 4, "or 0xFFC4, R0"},
      {{0x72, 0xF0, 0xC4, 0xFF}, 4, "or R0, 0xFFC4"},
      {{0x81, 0x30}, 2, "neg R3"},
      {{0x0B, 0x34}, 2, "mul R3, R4"},
      {{0x1B, 0x34}, 2, "mulu R3, R4"},
      {{0x4B, 0x33}, 2, "div R3"},
      {{0x6B, 0x33}, 2, "divl R3"},
      {{0x5B, 0x33}, 2, "divu R3"},
      {{0x7B, 0x33}, 2, "divlu R3"},

      // ALU, byte.
      {{0x01, 0x02}, 2, "addb RL0, RL1"},
      {{0x11, 0x02}, 2, "addcb RL0, RL1"},
      {{0x21, 0x02}, 2, "subb RL0, RL1"},
      {{0x31, 0x02}, 2, "subcb RL0, RL1"},
      {{0x41, 0x02}, 2, "cmpb RL0, RL1"},
      {{0x09, 0x03}, 2, "addb RL0, #0x0003"},
      {{0x49, 0x03}, 2, "cmpb RL0, #0x0003"},
      {{0x07, 0xF0, 0x12, 0x00}, 4, "addb RL0, #0x0012"},
      {{0x09, 0x09}, 2, "addb RL0, [R1]"},
      {{0x09, 0x0D}, 2, "addb RL0, [R1+]"},
      {{0x03, 0xF0, 0x34, 0x12}, 4, "addb RL0, 0x1234"},
      {{0x05, 0xF0, 0x34, 0x12}, 4, "addb 0x1234, RL0"},
      {{0x07, 0xE2, 0x01, 0x00}, 4, "addb 0xFFC4, #0x0001"},
      {{0x43, 0xF0, 0x34, 0x12}, 4, "cmpb RL0, 0x1234"},
      {{0xA1, 0x60}, 2, "negb RL3"},

      // BitProcessor.
      {{0x60, 0x01}, 2, "and R0, R1"},
      {{0x70, 0x01}, 2, "or R0, R1"},
      {{0x50, 0x01}, 2, "xor R0, R1"},
      {{0x64, 0xF0, 0x34, 0x12}, 4, "and 0x1234, R0"},
      {{0x74, 0xF0, 0x34, 0x12}, 4, "or 0x1234, R0"},
      {{0x68, 0x0E}, 2, "and R0, [R2+]"},
      {{0x78, 0x03}, 2, "or R0, #0x0003"},
      {{0x91, 0x30}, 2, "cpl R3"},
      {{0x61, 0x02}, 2, "andb RL0, RL1"},
      {{0x71, 0x02}, 2, "orb RL0, RL1"},
      {{0x51, 0x02}, 2, "xorb RL0, RL1"},
      {{0xB1, 0x60}, 2, "cplb RL3"},
      {{0x5C, 0x83}, 2, "shl R3, #0x0008"},
      {{0x5C, 0xF0}, 2, "shl R0, #0x000F"},
      {{0x0C, 0x01}, 2, "rol R0, R1"},
      {{0x2C, 0x01}, 2, "ror R0, R1"},
      {{0x4C, 0x01}, 2, "shl R0, R1"},
      {{0x6C, 0x01}, 2, "shr R0, R1"},
      {{0xAC, 0x01}, 2, "ashr R0, R1"},
      {{0x7C, 0x30}, 2, "shr R0, #0x0003"},
      {{0xBC, 0x30}, 2, "ashr R0, #0x0003"},
      {{0x1C, 0x30}, 2, "rol R0, #0x0003"},
      {{0x3C, 0x30}, 2, "ror R0, #0x0003"},

      // MOV.
      {{0xE0, 0x10}, 2, "mov R0, #0x0001"},
      {{0xE0, 0x21}, 2, "mov R1, #0x0002"},
      {{0xE0, 0xF0}, 2, "mov R0, #0x000F"},
      {{0xE0, 0x0F}, 2, "mov R15, #0x0000"},
      {{0xE6, 0xF0, 0x34, 0x12}, 4, "mov R0, #0x1234"},
      {{0xF0, 0x01}, 2, "mov R0, R1"},
      {{0xA8, 0x01}, 2, "mov R0, [R1]"},
      {{0x98, 0x01}, 2, "mov R0, [R1+]"},
      {{0xB8, 0x01}, 2, "mov [R1], R0"},
      {{0xD4, 0x08, 0x02, 0x00}, 4, "mov R0, [R8 + #0x000002]"},
      {{0xC4, 0x01, 0x02, 0x00}, 4, "mov [R1 + #0x000002], R0"},
      {{0xF2, 0xF0, 0x34, 0x12}, 4, "mov R0, 0x1234"},
      {{0xF6, 0xF0, 0x34, 0x12}, 4, "mov 0x1234, R0"},
      {{0xE6, 0xE2, 0x34, 0x12}, 4, "mov 0xFFC4, #0x1234"},
      {{0xE6, 0x5A, 0x40, 0x00}, 4, "mov 0xFEB4, #0x0040"},
      {{0xF2, 0xF0, 0xC4, 0xFF}, 4, "mov R0, 0xFFC4"},
      {{0xF6, 0xF0, 0xC4, 0xFF}, 4, "mov 0xFFC4, R0"},
      {{0x84, 0x01, 0x34, 0x12}, 4, "mov [R1], 0x1234"},
      {{0x94, 0x01, 0x34, 0x12}, 4, "mov 0x1234, [R1]"},
      {{0x88, 0x01}, 2, "mov [-R1], R0"},
      {{0xC8, 0x12}, 2, "mov [R1], [R2]"},
      {{0xD8, 0x12}, 2, "mov [R1+], [R2]"},
      {{0xE8, 0x12}, 2, "mov [R1], [R2+]"},

      // MOVB.
      {{0xE1, 0x30}, 2, "movb RL0, #0x0003"},
      {{0xE7, 0xF0, 0x12, 0x00}, 4, "movb RL0, #0x0012"},
      {{0xF1, 0x02}, 2, "movb RL0, RL1"},
      {{0xF1, 0x6B}, 2, "movb RL3, RH5"},
      {{0xF1, 0x7A}, 2, "movb RH3, RL5"},
      {{0xA9, 0x01}, 2, "movb RL0, [R1]"},
      {{0x99, 0x01}, 2, "movb RL0, [R1+]"},
      {{0xB9, 0x01}, 2, "movb [R1], RL0"},
      {{0xF4, 0x01, 0x12, 0x00}, 4, "movb RL0, [R1 + #0x000012]"},
      {{0xE4, 0x01, 0x12, 0x00}, 4, "movb [R1 + #0x000012], RL0"},
      {{0xF3, 0xF0, 0x34, 0x12}, 4, "movb RL0, 0x1234"},
      {{0xF7, 0xF0, 0x34, 0x12}, 4, "movb 0x1234, RL0"},
      {{0xE7, 0xE2, 0x12, 0x00}, 4, "movb 0xFFC4, #0x0012"},
      {{0xF3, 0xF0, 0xC4, 0xFF}, 4, "movb RL0, 0xFFC4"},
      {{0xF7, 0xF0, 0xC4, 0xFF}, 4, "movb 0xFFC4, RL0"},
      {{0x89, 0x01}, 2, "movb [-R1], RL0"},
      {{0xC9, 0x12}, 2, "movb [R1], [R2]"},
      {{0xD9, 0x12}, 2, "movb [R1+], [R2]"},
      {{0xE9, 0x31}, 2, "movb [R3], [R1+]"},
      {{0xA4, 0x0F, 0x35, 0x12}, 4, "movb [R15], 0x1235"},
      {{0xB4, 0x03, 0x35, 0x12}, 4, "movb 0x1235, [R3]"},

      // reg8 адресует SFR/ESFR для всех длинных форм.
      {{0xE6, 0x09, 0x00, 0xFB}, 4, "mov SP, #0xFB00"},
      {{0x06, 0x09, 0x02, 0x00}, 4, "add SP, #0x0002"},
      {{0xF2, 0x00, 0x34, 0x12}, 4, "mov DPP0, 0x1234"},
      {{0x24, 0x8F, 0x00, 0x90}, 4, "sub 0x9000, 0xFF1E"},
      {{0x63, 0x88, 0x35, 0x12}, 4, "andb PSW, 0x1235"},
      {{0xF7, 0xD6, 0x35, 0x12}, 4, "movb 0x1235, TFR"},
      {{0xEB, 0x04}, 2, "retp 0xFE08"},
      {{0xEC, 0xD6}, 2, "push TFR"},
      {{0xE2, 0xD7, 0x34, 0x12}, 4, "pcall 0xFFAE, 0x1234"},

      // Последний байт формы #data8 не входит в константу.
      {{0xE7, 0xF1, 0x34, 0xAB}, 4, "movb RH0, #0x0034"},
      {{0x67, 0x88, 0x12, 0xFF}, 4, "andb PSW, #0x0012"},
      {{0x47, 0xF0, 0x80, 0xFF}, 4, "cmpb RL0, #0x0080"},

      // MOVBS/MOVBZ.
      {{0xD0, 0x20}, 2, "movbs R0, RL1"},
      {{0xC0, 0x20}, 2, "movbz R0, RL1"},
      {{0xD2, 0xF0, 0x34, 0x12}, 4, "movbs R0, 0x1234"},
      {{0xC2, 0xF0, 0x34, 0x12}, 4, "movbz R0, 0x1234"},
      {{0xC5, 0xF0, 0x34, 0x12}, 4, "movbz 0x1234, RL0"},
      {{0xD5, 0xF0, 0x34, 0x12}, 4, "movbs 0x1234, RL0"},
      {{0xD2, 0x06, 0x35, 0x12}, 4, "movbs MDH, 0x1235"},
      {{0xC5, 0x88, 0x34, 0x12}, 4, "movbz 0x1234, PSW"},
  };

  for (const Case& test : cases) {
    Byte size = 0;
    const std::string text = FetchText(machine, test.bytes, &size);
    if (text != test.text || size != test.size) {
      std::printf("  case failed: expected '%s' (%u bytes), got '%s' (%u bytes)\n",
                  test.text, test.size, text.c_str(), size);
    }
    CHECK(text == test.text);
    CHECK(size == test.size);
  }
}

void TestConditions() {
  std::printf("fetcher: condition codes\n");

  TestMachine machine;
  const char* names[] = {"cc_UC",  "cc_NET", "cc_Z",  "cc_NZ",
                         "cc_V",   "cc_NV",  "cc_N",  "cc_NN",
                         "cc_C",   "cc_NC",  "cc_SGT", "cc_SLE",
                         "cc_SLT", "cc_SGE", "cc_UGT", "cc_ULE"};

  for (int condition = 0; condition < 16; ++condition) {
    const Byte opcode = static_cast<Byte>((condition << 4) | 0x0D);
    const std::string text = FetchText(machine, {opcode, 0x00});
    const std::string expected =
        std::string("jmpr ") + names[condition] + ", +0";
    if (text != expected) {
      std::printf("  condition %d: expected '%s', got '%s'\n", condition,
                  expected.c_str(), text.c_str());
    }
    CHECK(text == expected);
  }
}

void TestErrors() {
  std::printf("fetcher: errors\n");

  TestMachine machine;
  Fetcher fetcher(machine);

  machine.ClearMemory();
  Put(machine, kBase, {0xF8, 0x00});  // нет такой инструкции
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));

  machine.ClearMemory();
  Put(machine, kBase, {0xCC, 0x01});  // NOP с ненулевым вторым байтом
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));

  machine.ClearMemory();
  Put(machine, kBase, {0x81, 0x01});  // NEG с младшим нибблом != 0
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));

  machine.ClearMemory();
  Put(machine, kBase, {0x4B, 0x34});  // DIV: reg в обоих нибблах должен совпадать
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));

  machine.ClearMemory();
  Put(machine, kBase, {0xCA, 0x01, 0x34, 0x12});  // CALLA с мусором в byte1
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));

  const std::initializer_list<Byte> invalid_encodings[] = {
      {0xFB, 0x00},                    // RETI: фиксированный второй байт.
      {0x9B, 0xFF},                    // TRAP: фиксированный нулевой бит.
      {0xD1, 0x40},                    // D1 допускает только ATOMIC и EXTR.
      {0xD7, 0x01, 0x00, 0x00},        // D7: фиксированный младший полубайт.
      {0xD7, 0x00, 0x00, 0x01},        // EXTS: сегмент шириной 8 бит.
      {0xD7, 0x40, 0x00, 0x04},        // EXTP: номер страницы шириной 10 бит.
      {0xA4, 0xF1, 0x35, 0x12},        // MOVB [Rw], mem: фиксированный полубайт.
  };
  for (const auto bytes : invalid_encodings) {
    machine.ClearMemory();
    Put(machine, kBase, bytes);
    CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch(CodeAddress{0, kBase}); }));
  }

  // C166S V1, p. 3-31. Executor вызывает PRTFLT при нарушении защиты.
  struct ProtectedCase {
    Byte opcode;
    Byte complement;
    Mnemonic mnemonic;
  };
  const ProtectedCase protected_cases[] = {
      {0xA5, 0x5A, Mnemonic::kDiswdt},
      {0xA7, 0x58, Mnemonic::kSrvwdt},
      {0xB5, 0x4A, Mnemonic::kEinit},
      {0x87, 0x78, Mnemonic::kIdle},
      {0x97, 0x68, Mnemonic::kPwrdn},
      {0xB7, 0x48, Mnemonic::kSrst},
  };
  for (const auto& test : protected_cases) {
    for (PhysicalAddress offset = 0; offset < 4; ++offset) {
      machine.ClearMemory();
      Put(machine, kBase, {test.opcode, test.complement, test.opcode, test.opcode});
      if (offset != 0) machine.Write8(kBase + offset, 0);
      const auto instruction = fetcher.Fetch(CodeAddress{0, kBase});
      CHECK(instruction.mnemonic == test.mnemonic);
      CHECK(instruction.size == 4);
      CHECK(instruction.operands.empty());
      CHECK(instruction.protection_fault == (offset != 0));
    }
  }

  // Инструкция на 4 байта не должна пересекать границу 64-КБ сегмента.
  machine.ClearMemory();
  Put(machine, 0xFFFF, {0xE6, 0xF0});
  CHECK(ThrowsUnreadable(
      [&] { (void)fetcher.Fetch(CodeAddress{0, 0xFFFF}); }));

  // Fetch не меняет PC.
  machine.ClearMemory();
  Put(machine, kBase, {0xCC, 0x00});
  machine.SetPC(CodeAddress{0, 0x200});
  (void)fetcher.Fetch(CodeAddress{0, kBase});
  CHECK(machine.GetPC() == (CodeAddress{0, 0x200}));
}

void TestSegmentedFetch() {
  std::printf("fetcher: segmented code address\n");
  TestMachine machine;
  Put(machine, 0x10100, {0xE0, 0x10, 0xE0, 0x21, 0x08, 0x1E});
  Fetcher fetcher(machine);

  CHECK(fetcher.Fetch({1, 0x100}).ToString() == "mov R0, #0x0001");
  CHECK(fetcher.Fetch({1, 0x102}).ToString() == "mov R1, #0x0002");
  CHECK(fetcher.Fetch({1, 0x104}).ToString() == "add R1, [R2+]");
  CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch({2, 0x100}); }));
}

void TestNewOperandEncodings() {
  TestMachine machine;
  Fetcher fetcher(machine);
  // Every second byte: long compare forms require Fn, while short forms allow #data4.
  for (Byte base : {0x80, 0x90, 0xA0, 0xB0}) {
    for (unsigned field = 0; field < 256; ++field) {
      Put(machine, kBase, {base, static_cast<Byte>(field)});
      const auto short_form = fetcher.Fetch({0, kBase});
      const auto* reg = dynamic_cast<const RegisterOperand*>(short_form.operands[0].get());
      const auto* imm = dynamic_cast<const ImmediateOperand*>(short_form.operands[1].get());
      CHECK(reg && reg->Id() == static_cast<RegisterId>(int(RegisterId::kR0) + (field & 15)));
      CHECK(imm && imm->Value() == field >> 4);
      for (unsigned offset : {2u, 6u}) {
        Put(machine, kBase, {static_cast<Byte>(base + offset),
                            static_cast<Byte>(field), 0x34, 0x12});
        CHECK(ThrowsUnreadable([&] { (void)fetcher.Fetch({0, kBase}); }) == (field < 0xF0));
      }
    }
  }
  // Both bit indices span all 16 values and retain destination/source order.
  for (Byte opcode : {0x6A, 0x2A, 0x4A, 0x3A, 0x5A, 0x7A}) {
    for (unsigned bits = 0; bits < 256; ++bits) {
      Put(machine, kBase, {opcode, 0x80, 0xF3, static_cast<Byte>(bits)});
      const auto instruction = fetcher.Fetch({0, kBase});
      const auto* dst = dynamic_cast<const BitOperand*>(instruction.operands[0].get());
      const auto* src = dynamic_cast<const BitOperand*>(instruction.operands[1].get());
      CHECK(dst && dst->WordAddress() == 0xFFE6 && dst->Bit() == (bits & 15));
      CHECK(src && src->WordAddress() == 0xFF00 && src->Bit() == bits >> 4);
    }
  }
}

}  // namespace

int main() {
  TestGoldenVectors();
  TestConditions();
  TestErrors();
  TestSegmentedFetch();
  TestNewOperandEncodings();

  std::printf("\n%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
