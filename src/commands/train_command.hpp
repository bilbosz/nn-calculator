#pragma once

#include "commands/arguments.hpp"
#include "commands/exit_code.hpp"

#include <expected>
#include <filesystem>
#include <string_view>
#include <utility>

namespace nn {

class TrainCommand {
public:
  static constexpr std::string_view name = "train";
  static constexpr std::string_view summary =
      "Train a network until Ctrl+C, then save it (to <out>, or to <in> if "
      "<out> is not given)";
  static constexpr std::string_view usage = "train <in> [out]";

  static std::expected<TrainCommand, ExitCode> parse(Arguments arguments);
  ExitCode run() const;

private:
  explicit TrainCommand(std::filesystem::path in, std::filesystem::path out)
      : _in(std::move(in)), _out(std::move(out)) {
  }
  std::filesystem::path _in;
  std::filesystem::path _out;
};

} // namespace nn
