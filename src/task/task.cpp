#include "task/task.hpp"
#include "task/task_error.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <variant>

namespace nn {

using InOpGenInt = short;
static_assert(std::numeric_limits<InOpGenInt>::max() >=
              std::numeric_limits<std::underlying_type_t<Operator>>::max());

using InNumGenInt = short;
static_assert(std::numeric_limits<InNumGenInt>::max() >=
              std::numeric_limits<Operand>::max());

static std::mt19937 rng(std::random_device{}());

Input generate_input() {
  std::uniform_int_distribution<InNumGenInt> number_distribution(
      std::numeric_limits<Operand>::min(), std::numeric_limits<Operand>::max());
  std::uniform_int_distribution<InOpGenInt> operator_distribution(
      std::to_underlying(Operator::ADD),
      std::to_underlying(Operator::RETURN_A));
  return {
      .a = static_cast<Operand>(number_distribution(rng)),
      .b = static_cast<Operand>(number_distribution(rng)),
      .op = static_cast<Operator>(operator_distribution(rng)),
  };
}

Output calculate_output(const Input &input) {
  switch (input.op) {
  case Operator::ADD:
    return {.result = static_cast<Result>(input.a + input.b)};
  case Operator::MULTIPLY:
    return {.result = static_cast<Result>(input.a * input.b)};
  case Operator::XOR:
    return {.result = static_cast<Result>(input.a ^ input.b)};
  case Operator::RETURN_A:
    return {.result = static_cast<Result>(input.a)};
  }
  std::unreachable();
}

static std::string get_operator_chars() {
  auto operator_chars = std::string{};
  for (const auto ch : operator_to_char) {
    if (!operator_chars.empty()) {
      operator_chars += ' ';
    }
    operator_chars += ch;
  }
  return operator_chars;
}

std::string Input::get_string_format() {
  return std::format(
      "a b op, separated by single spaces (a, b: {} to {}; op: {})",
      std::numeric_limits<Operand>::min(), std::numeric_limits<Operand>::max(),
      get_operator_chars());
}

static std::string part_at(const char *it, const char *end) {
  const auto part_end = std::find(it == end ? it : it + 1, end, ' ');
  return std::string(it, part_end);
}

std::expected<Input, InputParsingError>
Input::from_string(const std::string &str) {
  if (str.empty()) {
    return std::unexpected(EmptyLineError{});
  }

  auto input = Input{};
  auto size = str.size();
  auto begin = str.data();
  auto end = begin + size;
  auto it = begin;
  const auto column_of = [begin](const char *position) {
    return static_cast<std::size_t>(position - begin) + 1;
  };
  for (auto i = 0; i < 2; ++i) {
    auto &operand = i == 0 ? input.a : input.b;
    const auto [it_end, error] = std::from_chars(it, end, operand);
    if (error != std::errc{}) {
      return std::unexpected(
          InvalidOperandError{column_of(it), part_at(it, end)});
    }
    it = it_end;
    if (it == end) {
      return std::unexpected(UnexpectedEndError{
          column_of(it), i == 0 ? "second number" : "operator"});
    }
    if (*it != ' ') {
      return std::unexpected(MissingSpaceError{column_of(it), *it});
    }
    ++it;
  }
  if (it == end) {
    return std::unexpected(UnexpectedEndError{column_of(it), "operator"});
  }
  const auto op_position = it;
  auto op = get_operator_for_char(*it);
  ++it;
  if (it != end) {
    return std::unexpected(
        TrailingTextError{column_of(it), std::string(it, end)});
  }
  if (op == std::nullopt) {
    return std::unexpected(
        UnknownOperatorError{column_of(op_position), *op_position});
  }
  input.op = op.value();
  return input;
}

std::string to_string(const EmptyLineError &) {
  return "the line is empty";
}

std::string to_string(const InvalidOperandError &error) {
  return std::format("{:?} at column {} is not a whole number from {} to {}",
                     error.text, error.column,
                     std::numeric_limits<Operand>::min(),
                     std::numeric_limits<Operand>::max());
}

std::string to_string(const UnexpectedEndError &error) {
  return std::format("the line ends after column {}, before the {}",
                     error.column - 1, error.what);
}

std::string to_string(const MissingSpaceError &error) {
  return std::format("expected a single space at column {}, found {:?}",
                     error.column, std::string_view{&error.found, 1uz});
}

std::string to_string(const UnknownOperatorError &error) {
  return std::format("{:?} at column {} is not an operator, expected one of {}",
                     std::string_view{&error.found, 1uz}, error.column,
                     get_operator_chars());
}

std::string to_string(const TrailingTextError &error) {
  return std::format("unexpected {:?} at column {}, after the operator",
                     error.text, error.column);
}

std::optional<std::size_t> get_column(const InputParsingError &error) {
  return std::visit(
      [](const auto &kind) -> std::optional<std::size_t> {
        if constexpr (requires { kind.column; }) {
          return kind.column;
        } else {
          return std::nullopt;
        }
      },
      error);
}

} // namespace nn
