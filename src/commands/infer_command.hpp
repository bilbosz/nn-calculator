#pragma once

#include "commands/arguments.hpp"
#include "commands/exit_code.hpp"

#include <expected>
#include <filesystem>
#include <string_view>
#include <utility>

namespace nn {

class InferCommand {
public:
  static constexpr std::string_view name = "infer";
  static constexpr std::string_view summary =
      "Calculate 'a b op' lines from stdin with a network (op: + * ^ =)";
  static constexpr std::string_view usage = "infer <in>";

  static std::expected<InferCommand, ExitCode> parse(Arguments arguments);
  ExitCode run() const;

private:
  explicit InferCommand(std::filesystem::path in) : _in(std::move(in)) {
  }
  std::filesystem::path _in;
};

} // namespace nn
