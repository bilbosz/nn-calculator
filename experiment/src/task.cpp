#include "task.hpp"

#include <cstddef>
#include <random>
#include <utility>

namespace experiment {

Bits Task::input_as_bits(const Example &example) const {
  if (kind == TaskKind::LINEAR) {
    return example.a | (example.x << operand_bits) |
           (example.b << (2 * operand_bits));
  }
  return example.a | (example.b << operand_bits) |
         (static_cast<Bits>(std::to_underlying(example.op))
          << (2 * operand_bits));
}

Bits Task::true_result(const Example &example) const {
  if (kind == TaskKind::LINEAR) {
    return example.a * example.x + example.b;
  }
  switch (example.op) {
  case Operator::ADD:
    return example.a + example.b;
  case Operator::MULTIPLY:
    return example.a * example.b;
  case Operator::XOR:
    return example.a ^ example.b;
  case Operator::RETURN_A:
    return example.a;
  }
  std::unreachable();
}

Example Task::random_example(std::mt19937 &rng) const {
  auto operand = std::uniform_int_distribution<Bits>(0, operand_values() - 1);
  if (kind == TaskKind::LINEAR) {
    auto example = Example{};
    example.a = operand(rng);
    example.x = operand(rng);
    example.b = operand(rng);
    if (linear_part == LinearPart::MULTIPLY_ONLY) {
      example.b = 0;
    }
    if (linear_part == LinearPart::ADD_ONLY) {
      example.x = 1;
    }
    return example;
  }
  auto op = std::uniform_int_distribution<std::size_t>(0, operators.size() - 1);
  return {.a = operand(rng), .b = operand(rng), .op = operators[op(rng)]};
}

} // namespace experiment
