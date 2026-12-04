#include "commands/train_command.hpp"
#include "commands/exit_code.hpp"
#include "network/network.hpp"

#include <atomic>
#include <csignal>
#include <cstdio>
#include <print>

namespace nn {

static std::atomic_bool finish_request = false;
static_assert(decltype(finish_request)::is_always_lock_free);

std::expected<TrainCommand, ExitCode> TrainCommand::parse(Arguments arguments) {
  if (arguments.empty()) {
    std::println(stderr, "Missing network file\nUsage: nn-calculator {}",
                 usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  if (arguments.size() > 2) {
    std::println(stderr,
                 "Too many arguments: unexpected '{}'\nUsage: nn-calculator {}",
                 arguments[2], usage);
    return std::unexpected(ExitCode::USAGE_ERROR);
  }
  return TrainCommand{arguments.front(), arguments.back()};
}

static void on_interrupt(int) {
  std::signal(SIGINT, SIG_DFL);
  finish_request = true;
}

ExitCode TrainCommand::run() const {
  auto load_result = Network::load(_in);
  if (!load_result) {
    std::println(stderr, "Loading failed: {}", to_string(load_result.error()));
    return ExitCode::LOAD_FAILED;
  }
  std::signal(SIGINT, on_interrupt);
  auto &network = *load_result;
  network.train(finish_request);
  auto save_result = network.save(_out);
  if (!save_result) {
    std::println(stderr, "Saving failed: {}", to_string(save_result.error()));
    return ExitCode::SAVE_FAILED;
  }
  return ExitCode::SUCCESS;
}

} // namespace nn
