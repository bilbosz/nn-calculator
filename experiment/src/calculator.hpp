#pragma once

#include "task.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace experiment {

enum class Command : std::uint8_t {
  ADD = 0,
  SUBTRACT = 1,
  MULTIPLY = 2,
  DIVIDE = 3,
  AND = 4,
  OR = 5,
  NOT = 6,
  OFF = 7,
};

inline constexpr std::size_t COMMAND_COUNT = 8;
inline constexpr std::size_t COMMAND_BITS = 3;
inline constexpr std::array<std::string_view, COMMAND_COUNT> COMMAND_NAMES{
    "+", "-", "*", "/", "and", "or", "not", "off"};

enum class CalculatorKind : std::uint8_t {
  MULTIPLIER,
  COMMANDS,
  ADDER,
};

enum class OffMode : std::uint8_t {
  ZERO,
  BITS,
  NEURONS,
};

struct Calculator {
  std::size_t operand_bits = 8;
  CalculatorKind kind = CalculatorKind::MULTIPLIER;
  OffMode off = OffMode::ZERO;

  constexpr bool has_commands() const {
    return kind == CalculatorKind::COMMANDS;
  }
  constexpr std::size_t command_position() const {
    return 2 * operand_bits;
  }
  constexpr std::size_t input_bits() const {
    return 2 * operand_bits + (has_commands() ? COMMAND_BITS : 0);
  }
  constexpr std::size_t output_bits() const {
    return kind == CalculatorKind::ADDER ? operand_bits : 2 * operand_bits;
  }
  constexpr Bits operand_mask() const {
    return (Bits{1} << operand_bits) - 1;
  }
  constexpr Bits output_mask() const {
    return (Bits{1} << output_bits()) - 1;
  }
  constexpr Bits pack(Bits first, Bits second,
                      Command command = Command::MULTIPLY) const {
    const auto operands = first | (second << operand_bits);
    return has_commands() ? operands | (Bits{std::to_underlying(command)}
                                        << command_position())
                          : operands;
  }
  constexpr Bits first(Bits inputs) const {
    return inputs & operand_mask();
  }
  constexpr Bits second(Bits inputs) const {
    return (inputs >> operand_bits) & operand_mask();
  }
  constexpr Command command(Bits inputs) const {
    switch (kind) {
    case CalculatorKind::MULTIPLIER:
      return Command::MULTIPLY;
    case CalculatorKind::ADDER:
      return Command::ADD;
    case CalculatorKind::COMMANDS:
      break;
    }
    return static_cast<Command>((inputs >> command_position()) &
                                (COMMAND_COUNT - 1));
  }
  constexpr bool passes_neurons(Bits inputs) const {
    return off == OffMode::NEURONS && command(inputs) == Command::OFF;
  }
  constexpr Bits run(Bits inputs) const {
    const auto a = first(inputs);
    const auto b = second(inputs);
    switch (command(inputs)) {
    case Command::ADD:
      return (a + b) & output_mask();
    case Command::SUBTRACT:
      return (a - b) & output_mask();
    case Command::MULTIPLY:
      return a * b;
    case Command::DIVIDE:
      return b == 0 ? 0 : a / b;
    case Command::AND:
      return a & b;
    case Command::OR:
      return a | b;
    case Command::NOT:
      return ~a & operand_mask();
    case Command::OFF:
      return off == OffMode::ZERO ? 0 : inputs & output_mask();
    }
    return 0;
  }
};

static_assert(Calculator{8}.run(Calculator{8}.pack(255, 255)) == 65025);
static_assert(Calculator{4}.run(Calculator{4}.pack(5, 3)) == 15);
static_assert(Calculator{8}.input_bits() == 16);

namespace calculator_checks {

inline constexpr auto COMMANDS =
    Calculator{8, CalculatorKind::COMMANDS, OffMode::ZERO};
inline constexpr auto PASSING =
    Calculator{8, CalculatorKind::COMMANDS, OffMode::BITS};
inline constexpr auto ADDER = Calculator{16, CalculatorKind::ADDER};

constexpr Bits answer(Bits first, Bits second, Command command) {
  return COMMANDS.run(COMMANDS.pack(first, second, command));
}

static_assert(COMMANDS.input_bits() == 19);
static_assert(COMMANDS.output_bits() == 16);
static_assert(COMMANDS.command(COMMANDS.pack(1, 2, Command::NOT)) ==
              Command::NOT);
static_assert(answer(200, 100, Command::ADD) == 300);
static_assert(answer(5, 3, Command::SUBTRACT) == 2);
static_assert(answer(3, 5, Command::SUBTRACT) == 65534);
static_assert(answer(255, 255, Command::MULTIPLY) == 65025);
static_assert(answer(200, 7, Command::DIVIDE) == 28);
static_assert(answer(200, 0, Command::DIVIDE) == 0);
static_assert(answer(0b1100, 0b1010, Command::AND) == 0b1000);
static_assert(answer(0b1100, 0b1010, Command::OR) == 0b1110);
static_assert(answer(0b1100, 0b1010, Command::NOT) == 0b11110011);
static_assert(answer(200, 100, Command::OFF) == 0);
static_assert(PASSING.run(PASSING.pack(200, 100, Command::OFF)) ==
              (200 | (100 << 8)));

static_assert(ADDER.input_bits() == 32);
static_assert(ADDER.output_bits() == 16);
static_assert(ADDER.run(ADDER.pack(65025, 255)) == 65280);
static_assert(ADDER.run(ADDER.pack(65535, 2)) == 1);
static_assert(ADDER.second(ADDER.pack(65025, 255)) == 255);

} // namespace calculator_checks

} // namespace experiment
