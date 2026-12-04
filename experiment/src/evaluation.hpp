#pragma once

#include "calculator.hpp"
#include "network.hpp"
#include "task.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace experiment {

struct OperatorScore {
  std::uint64_t examples = 0;
  std::uint64_t correct_bits = 0;
  std::uint64_t correct_answers = 0;
};

struct Evaluation {
  std::array<OperatorScore, OPERATOR_COUNT> operators{};
  double loss_sum = 0.0;
  std::uint64_t examples = 0;

  std::vector<std::uint64_t> multiply_correct_per_bit;

  std::uint64_t calculator_examples = 0;
  std::uint64_t calculator_exact = 0;
  std::vector<std::uint64_t> operand_matches_straight;
  std::vector<std::uint64_t> operand_matches_swapped;
  std::vector<std::uint64_t> operand_ones;
  std::array<std::uint64_t, OPERATOR_COUNT> calculator_gives_zero{};
  std::array<std::uint64_t, OPERATOR_COUNT> calculator_gives_product{};
  std::array<std::uint64_t, OPERATOR_COUNT> calculator_gives_answer{};
  std::array<std::array<std::uint64_t, COMMAND_COUNT>, OPERATOR_COUNT>
      command_chosen{};

  double mean_loss() const;
  double bit_accuracy(Operator op, std::size_t result_bits) const;
  double answer_accuracy(Operator op) const;
  double calculator_accuracy() const;
  double operand_agreement() const;
  double calculator_answer_share(Operator op) const;
  double command_share(Operator op, Command command) const;
};

Evaluation evaluate(const Network &network, const Task &task,
                    bool true_operands, Pass &pass);

} // namespace experiment
