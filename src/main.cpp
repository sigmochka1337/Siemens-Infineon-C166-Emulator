#include <exception>
#include <iostream>
#include <string_view>

#include "debugger/debugger.h"
#include "debugger/debugger_cli.h"
#include "executor/executor.h"
#include "fetcher.h"
#include "memory/machine.h"
#include "memory/raw_memory.h"

int main(int argc, char* argv[]) {
  const bool has_format_option = argc > 1 && std::string_view(argv[1]) == "--format";
  if (argc != (has_format_option ? 4 : 2)) {
    std::cerr << "Использование: c166 [--format intelhex|rawbinary] <файл прошивки>\n";
    return 1;
  }

  const std::string_view format = has_format_option ? argv[2] : "intelhex";
  if (format != "intelhex" && format != "rawbinary") {
    std::cerr << "Неизвестный формат прошивки: " << format << ". Допустимы intelhex и rawbinary.\n";
    return 1;
  }
  const char* path = argv[argc - 1];

  c166::RawMemory raw_memory;
  c166::Machine machine(raw_memory);
  try {
    if (format == "intelhex") {
      machine.LoadIntelHexFile(path);
    } else {
      machine.LoadBinaryFile(0, path);
    }
  } catch (const std::exception& error) {
    std::cerr << "Ошибка загрузки прошивки: " << error.what() << '\n';
    return 1;
  }

  c166::Fetcher fetcher(machine);
  c166::Executor executor(machine);
  c166::Debugger debugger(machine, fetcher, executor);
  c166::DebuggerCli cli(debugger, std::cin, std::cout);
  cli.Loop();
}
