#pragma once

#include "calculator.hpp"
#include "calculator_rules.hpp"
#include "task.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace experiment {

struct Options {
  bool self_test = false;
  Rule rule = Rule::FLIP_STRENGTH;
  std::vector<std::size_t> hidden_layers{64, 64};
  std::size_t calculator_layer = 2;
  std::size_t operand_bits = 8;
  bool commands = false;
  OffMode off = OffMode::ZERO;
  std::vector<Operator> operators{Operator::ADD, Operator::MULTIPLY,
                                  Operator::XOR, Operator::RETURN_A};
  std::uint64_t steps = 2'000'000;
  std::uint64_t reports = 20;
  std::uint64_t helper_steps = 0;
  std::vector<Operator> first_operators;
  std::uint64_t first_steps = 0;
  bool sample_inputs = false;
  bool inputs_visible = false;
  bool visible_inputs_learn = true;
  Scalar learning_rate = 0.1f;
  Scalar calculator_scale = 1.0f;
  Scalar calculator_to_answer = 0.0f;
  Scalar command_scale = 1.0f;
  std::optional<Rule> command_rule;
  std::optional<Command> start_command;
  Scalar start_command_bias = 4.0f;
  std::uint32_t seed = 1;

  static std::optional<Options> parse(int argc, char **argv);
  static std::string usage();
  std::string summary() const;

  Calculator calculator() const {
    return Calculator{operand_bits, commands, off};
  }
};

std::string_view to_string(Rule rule);

} // namespace experiment
