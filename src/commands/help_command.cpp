#include "commands/help_command.hpp"

#include "commands/command.hpp"
#include "commands/exit_code.hpp"

#include <algorithm>
#include <cstdio>
#include <expected>
#include <optional>
#include <print>
#include <ranges>

namespace nn {

std::expected<HelpCommand, ExitCode> HelpCommand::parse(Arguments arguments) {
  if (arguments.size() > 1) {
    std::println(stderr, "Too many arguments\nUsage: nn-calculator {}", usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  if (arguments.empty()) {
    return HelpCommand(std::nullopt);
  }
  return HelpCommand(arguments[0]);
}

ExitCode HelpCommand::run() const {
  constexpr auto &commands = CommandList<AnyCommand>::infos;

  if (!_topic) {
    constexpr auto width = std::ranges::max(
        commands | std::views::transform([](const CommandInfo &info) {
          return info.name.size();
        }));
    std::println("Usage: nn-calculator <command> [arguments...]");
    std::println();
    std::println("Commands:");
    for (const auto &command : commands) {
      std::println("  {:<{}}  {}", command.name, width, command.summary);
    }
    std::println();
    std::println("Run 'nn-calculator help <command>' for details.");
    return ExitCode::SUCCESS;
  }

  const auto found = std::ranges::find(commands, *_topic, &CommandInfo::name);
  if (found == commands.end()) {
    std::println(stderr, "Unknown command '{}'", *_topic);
    return ExitCode::USAGE_ERROR;
  }

  std::println("Usage: nn-calculator {}", found->usage);
  std::println();
  std::println("{}", found->summary);
  return ExitCode::SUCCESS;
}

} // namespace nn
