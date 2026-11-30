#include "commands/command.hpp"
#include "commands/help_command.hpp"

#include <cstddef>
#include <span>
#include <string_view>
#include <utility>
#include <variant>

int main(int argc, char *argv[]) {
  auto arguments = std::span(argv, static_cast<std::size_t>(argc));
  if (arguments.size() < 2) {
    (void)nn::HelpCommand::parse({})->run();
    return std::to_underlying(nn::ExitCode::USAGE_ERROR);
  }

  auto command = nn::CommandList<nn::AnyCommand>::parse(arguments[1],
                                                        arguments.subspan(2));
  if (!command) {
    return std::to_underlying(command.error());
  }
  return std::to_underlying(std::visit(
      [](auto &c) {
        return c.run();
      },
      *command));
}
