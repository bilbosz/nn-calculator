#pragma once

#include "commands/arguments.hpp"
#include "commands/exit_code.hpp"
#include "commands/help_command.hpp"
#include "commands/infer_command.hpp"
#include "commands/new_command.hpp"
#include "commands/train_command.hpp"

#include <array>
#include <concepts>
#include <cstdio>
#include <expected>
#include <print>
#include <string_view>
#include <variant>

namespace nn {

template <typename T>
concept Command = requires(T command, Arguments arguments) {
  { T::name } -> std::convertible_to<std::string_view>;
  { T::summary } -> std::convertible_to<std::string_view>;
  { T::usage } -> std::convertible_to<std::string_view>;
  { T::parse(arguments) } -> std::same_as<std::expected<T, ExitCode>>;
  { command.run() } -> std::same_as<ExitCode>;
};

// Checking against Command concept - better diagnostics
static_assert(Command<HelpCommand>);
static_assert(Command<NewCommand>);
static_assert(Command<InferCommand>);
static_assert(Command<TrainCommand>);

struct CommandInfo {
  std::string_view name;
  std::string_view summary;
  std::string_view usage;
};

template <typename> struct CommandList;

template <Command... Commands> struct CommandList<std::variant<Commands...>> {
  using AnyCommand = std::variant<Commands...>;

  static constexpr std::array<CommandInfo, sizeof...(Commands)> infos{
      CommandInfo{Commands::name, Commands::summary, Commands::usage}...};

  static std::expected<AnyCommand, ExitCode> parse(std::string_view name,
                                                   Arguments arguments) {
    std::expected<AnyCommand, ExitCode> result =
        std::unexpected(ExitCode::USAGE_ERROR);
    const bool found = ((name == Commands::name &&
                         (result = Commands::parse(arguments), true)) ||
                        ...);
    if (!found) {
      std::println(stderr, "Unknown command '{}'", name);
    }
    return result;
  }
};

using AnyCommand =
    std::variant<HelpCommand, NewCommand, InferCommand, TrainCommand>;

} // namespace nn
