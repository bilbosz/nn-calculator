#pragma once

#include "commands/arguments.hpp"
#include "commands/exit_code.hpp"

#include <expected>
#include <optional>
#include <string_view>

namespace nn {

class HelpCommand {
public:
  static constexpr std::string_view name = "help";
  static constexpr std::string_view summary =
      "List the commands, or show how to use one";
  static constexpr std::string_view usage = "help [command]";

  static std::expected<HelpCommand, ExitCode> parse(Arguments arguments);
  ExitCode run() const;

private:
  explicit HelpCommand(std::optional<std::string_view> topic) : _topic(topic) {
  }
  std::optional<std::string_view> _topic;
};

} // namespace nn
