#include "commands/new_command.hpp"
#include "commands/exit_code.hpp"
#include "network/network.hpp"

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <expected>
#include <filesystem>
#include <limits>
#include <optional>
#include <print>
#include <system_error>
#include <utility>

namespace nn {

std::expected<NewCommand, ExitCode> NewCommand::parse(Arguments arguments) {
  auto seed = std::optional<std::uint32_t>();
  auto out = std::filesystem::path{};
  for (auto it = arguments.cbegin(); it != arguments.cend(); ++it) {
    const auto arg_str = *it;
    const auto is_opt_arg = std::strncmp(arg_str, "--", 2) == 0;
    if (is_opt_arg) {
      const auto opt_arg_str = arg_str + 2;
      if (std::strcmp(opt_arg_str, "seed") == 0) {
        ++it;
        if (it == arguments.cend()) {
          std::println(stderr,
                       "Option '--seed' needs a value\nUsage: nn-calculator {}",
                       usage);
          return std::unexpected(ExitCode::USAGE_ERROR);
        }
        const auto val_str = *it;
        const auto val_str_len = std::strlen(val_str);
        std::uint32_t val = 0;
        const auto [val_str_end, error] =
            std::from_chars(val_str, val_str + val_str_len, val);
        if (error != std::errc{} || val_str_end != val_str + val_str_len) {
          std::println(
              stderr,
              "Invalid seed '{}': expected a whole number from 0 to {}\n"
              "Usage: nn-calculator {}",
              val_str, std::numeric_limits<std::uint32_t>::max(), usage);
          return std::unexpected(ExitCode::USAGE_ERROR);
        }
        seed = val;
      } else {
        std::println(stderr, "Unknown option '{}'\nUsage: nn-calculator {}",
                     arg_str, usage);
        return std::unexpected(ExitCode::USAGE_ERROR);
      }
    } else if (out.empty()) {
      out = arg_str;
    } else {
      std::println(
          stderr,
          "Too many arguments: unexpected '{}'\nUsage: nn-calculator {}",
          arg_str, usage);
      return std::unexpected(ExitCode::USAGE_ERROR);
    }
  }
  if (out.empty()) {
    std::println(stderr, "Missing output file\nUsage: nn-calculator {}", usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  return NewCommand{std::move(out), seed};
}

ExitCode NewCommand::run() const {
  const auto network = Network::create(_seed);
  if (const auto save_result = network.save(_out); !save_result) {
    std::println(stderr, "Saving failed: {}", to_string(save_result.error()));
    return ExitCode::SAVE_FAILED;
  }
  return ExitCode::SUCCESS;
}

} // namespace nn
