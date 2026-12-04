#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace experiment {

using Scalar = float;
using Bits = std::uint32_t;

enum class Operator : std::uint8_t {
  ADD = 0,
  MULTIPLY = 1,
  XOR = 2,
  RETURN_A = 3,
};

inline constexpr std::size_t OPERATOR_COUNT = 4;
inline constexpr std::size_t OPERATOR_BITS = 2;
inline constexpr std::array<char, OPERATOR_COUNT> OPERATOR_CHARS{'+', '*', '^',
                                                                 '='};

enum class TaskKind : std::uint8_t {
  OPERATORS,
  LINEAR,
};

enum class LinearPart : std::uint8_t {
  WHOLE,
  MULTIPLY_ONLY,
  ADD_ONLY,
};

struct Example {
  Bits a = 0;
  Bits b = 0;
  Operator op = Operator::ADD;
  Bits x = 0;
};

struct Task {
  std::size_t operand_bits = 8;
  std::vector<Operator> operators{Operator::ADD, Operator::MULTIPLY,
                                  Operator::XOR, Operator::RETURN_A};
  TaskKind kind = TaskKind::OPERATORS;
  LinearPart linear_part = LinearPart::WHOLE;

  static Task linear(std::size_t operand_bits,
                     LinearPart part = LinearPart::WHOLE) {
    return {operand_bits, {Operator::ADD}, TaskKind::LINEAR, part};
  }

  std::size_t input_bits() const {
    return kind == TaskKind::LINEAR ? 3 * operand_bits
                                    : 2 * operand_bits + OPERATOR_BITS;
  }
  std::size_t result_bits() const {
    return 2 * operand_bits;
  }
  Bits operand_values() const {
    return Bits{1} << operand_bits;
  }

  Bits input_as_bits(const Example &example) const;
  Bits true_result(const Example &example) const;
  Example random_example(std::mt19937 &rng) const;
};

constexpr Scalar bit_as_scalar(Bits bits, std::size_t index) {
  return static_cast<Scalar>((bits >> index) & 1u);
}

} // namespace experiment
