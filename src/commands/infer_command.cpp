#include "commands/infer_command.hpp"
#include "commands/exit_code.hpp"
#include "network/network.hpp"
#include "task/task.hpp"

#include <cstdio>
#include <iostream>
#include <print>
#include <string>

namespace nn {

std::expected<InferCommand, ExitCode> InferCommand::parse(Arguments arguments) {
  if (arguments.empty()) {
    std::println(stderr, "Missing network file\nUsage: nn-calculator {}",
                 usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  if (arguments.size() > 1) {
    std::println(stderr,
                 "Too many arguments: unexpected '{}'\nUsage: nn-calculator {}",
                 arguments[1], usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  return InferCommand{arguments[0]};
}

ExitCode InferCommand::run() const {
  const auto load_result = Network::load(_in);
  if (!load_result) {
    std::println(stderr, "Loading failed: {}", to_string(load_result.error()));
    return ExitCode::LOAD_FAILED;
  }

  const auto &network = load_result.value();
  auto line = std::string{};
  for (auto line_number = 1uz; std::getline(std::cin, line); ++line_number) {
    // Windows line endings leave a '\r' behind.
    if (line.ends_with('\r')) {
      line.pop_back();
    }
    auto from_string_result = Input::from_string(line);
    if (!from_string_result) {
      const auto &error = from_string_result.error();
      if (const auto column = get_column(error)) {
        std::println(stderr, "{}\n{:>{}}", line, '^', *column);
      }
      std::println(stderr, "Invalid line {}: {}\nFormat: {}", line_number,
                   to_string(error), Input::get_string_format());
      std::println();
      continue;
    }
    auto infer_result = network.infer(from_string_result.value());
    std::println("{}", infer_result.result);
  }

  return ExitCode::SUCCESS;
}

} // namespace nn
