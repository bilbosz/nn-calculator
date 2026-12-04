#pragma once

#include "task/task_error.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <iterator>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace nn {

enum class Operator : std::uint8_t {
  ADD = 0,
  MULTIPLY = 1,
  XOR = 2,
  RETURN_A = 3,
};

inline constexpr auto operator_to_char = std::array{
    '+',
    '*',
    '^',
    '=',
};
static_assert(operator_to_char[std::to_underlying(Operator::ADD)] == '+');
static_assert(operator_to_char[std::to_underlying(Operator::MULTIPLY)] == '*');
static_assert(operator_to_char[std::to_underlying(Operator::XOR)] == '^');
static_assert(operator_to_char[std::to_underlying(Operator::RETURN_A)] == '=');

inline constexpr std::size_t OPERATOR_BITS =
    std::bit_width(operator_to_char.size() - 1uz);

constexpr std::optional<Operator> get_operator_for_char(char ch) {
  const auto it = std::ranges::find(operator_to_char, ch);
  if (it == operator_to_char.cend()) {
    return std::nullopt;
  }
  return static_cast<Operator>(std::distance(operator_to_char.cbegin(), it));
}

constexpr char get_char_for_operator(Operator op) {
  return operator_to_char[std::to_underlying(op)];
}

constexpr std::string_view to_string(Operator op) {
  return std::string_view{&operator_to_char[std::to_underlying(op)], 1uz};
}

using Operand = std::uint8_t;
inline constexpr std::size_t OPERAND_BITS =
    std::numeric_limits<Operand>::digits;

struct Input {
  Operand a = 0;
  Operand b = 0;
  Operator op = Operator::ADD;

  static std::expected<Input, InputParsingError>
  from_string(const std::string &str);
  static std::string get_string_format();
  std::string to_string() const;
};
inline constexpr std::size_t INPUT_BITS = 2 * OPERAND_BITS + OPERATOR_BITS;

using Result = std::uint16_t;
inline constexpr std::size_t RESULT_BITS = std::numeric_limits<Result>::digits;

struct Output {
  Result result = 0;
};
inline constexpr std::size_t OUTPUT_BITS = RESULT_BITS;

Input generate_input();
Output calculate_output(const Input &input);

} // namespace nn

template <>
struct std::formatter<nn::Operator> : std::formatter<std::string_view> {
  auto format(nn::Operator op, std::format_context &ctx) const {
    return std::formatter<std::string_view>::format(to_string(op), ctx);
  }
};
