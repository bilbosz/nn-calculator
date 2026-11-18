#include "network.hpp"

#include <cstdint>
#include <cstdio>
#include <format>
#include <limits>
#include <print>
#include <random>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

enum class Operator {
  ADD = 0,
  MULTIPLY = 1,
  XOR = 2,
  RETURN_A = 3,
};

constexpr std::string_view to_string(Operator op) {
  switch (op) {
  case Operator::ADD:
    return "ADD";
  case Operator::MULTIPLY:
    return "MULTIPLY";
  case Operator::XOR:
    return "XOR";
  case Operator::RETURN_A:
    return "RETURN_A";
  }
  std::unreachable();
}

template <> struct std::formatter<Operator> : std::formatter<std::string_view> {
  auto format(Operator op, std::format_context &ctx) const {
    return std::formatter<std::string_view>::format(to_string(op), ctx);
  }
};

struct Input {
  uint8_t a = 0;
  uint8_t b = 0;
  Operator op = Operator::ADD;
};

struct Output {
  uint16_t result = 0;
};

static std::mt19937 rng(2137);

Input generate_input() {
  std::uniform_int_distribution<int> number_distribution(
      0, std::numeric_limits<uint8_t>::max());
  std::uniform_int_distribution<std::underlying_type_t<Operator>>
      operator_distribution(std::to_underlying(Operator::ADD),
                            std::to_underlying(Operator::RETURN_A));
  return {
      .a = static_cast<uint8_t>(number_distribution(rng)),
      .b = static_cast<uint8_t>(number_distribution(rng)),
      .op = static_cast<Operator>(operator_distribution(rng)),
  };
}

Output calculate_output(const Input &input) {
  switch (input.op) {
  case Operator::ADD:
    return {.result = static_cast<uint16_t>(input.a + input.b)};
  case Operator::MULTIPLY:
    return {.result = static_cast<uint16_t>(input.a * input.b)};
  case Operator::XOR:
    return {.result = static_cast<uint16_t>(input.a ^ input.b)};
  case Operator::RETURN_A:
    return {.result = input.a};
  }
  std::unreachable();
}

enum class ExitCode {
  SUCCESS = 0,
  SAVE_FAILED = 2,
  LOAD_FAILED = 3,
};

int main() {
  const auto seed = 2137;
  const std::string network_file = "network.nn";
  auto network = nn::Network::create(seed);
  if (const auto result = network.save(network_file); !result) {
    std::println(stderr, "Saving failed: {}", nn::to_string(result.error()));
    return std::to_underlying(ExitCode::SAVE_FAILED);
  }

  const auto loaded_network = nn::Network::load(network_file);
  if (!loaded_network) {
    std::println(stderr, "Loading failed: {}",
                 nn::to_string(loaded_network.error()));
    return std::to_underlying(ExitCode::LOAD_FAILED);
  }

  std::println("Saved and loaded '{}'", network_file);
  return std::to_underlying(ExitCode::SUCCESS);
}
