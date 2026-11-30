#pragma once

#include "commands/arguments.hpp"
#include "commands/exit_code.hpp"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <optional>
#include <random>
#include <string_view>
#include <utility>

namespace nn {

class NewCommand {
public:
  static constexpr std::string_view name = "new";
  static constexpr std::string_view summary =
      "Create a network with random weights and save it to a file";
  static constexpr std::string_view usage = "new <out> [--seed N]";

  static std::expected<NewCommand, ExitCode> parse(Arguments arguments);
  ExitCode run() const;

private:
  explicit NewCommand(std::filesystem::path out,
                      std::optional<std::uint32_t> seed)
      : _out(std::move(out)), _seed(seed ? *seed : std::random_device()()) {
  }
  std::filesystem::path _out;
  std::uint32_t _seed;
};

} // namespace nn
