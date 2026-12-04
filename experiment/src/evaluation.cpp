#include "evaluation.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <utility>

namespace experiment {

static double ratio(std::uint64_t part, std::uint64_t whole) {
  return whole == 0 ? 0.0
                    : static_cast<double>(part) / static_cast<double>(whole);
}

double Evaluation::mean_loss() const {
  return examples == 0 ? 0.0 : loss_sum / static_cast<double>(examples);
}

double Evaluation::bit_accuracy(Operator op, std::size_t result_bits) const {
  const auto &score = operators[std::to_underlying(op)];
  return ratio(score.correct_bits, score.examples * result_bits);
}

double Evaluation::answer_accuracy(Operator op) const {
  const auto &score = operators[std::to_underlying(op)];
  return ratio(score.correct_answers, score.examples);
}

double Evaluation::calculator_accuracy() const {
  return ratio(calculator_exact, calculator_examples);
}

double Evaluation::operand_agreement() const {
  const auto straight = std::reduce(operand_matches_straight.begin(),
                                    operand_matches_straight.end());
  const auto swapped = std::reduce(operand_matches_swapped.begin(),
                                   operand_matches_swapped.end());
  return ratio(std::max(straight, swapped),
               calculator_examples * operand_matches_straight.size());
}

static void score_calculator(const Network &network, const Example &example,
                             const Pass &pass, Evaluation &evaluation) {
  const auto &calculator = network.calculator->calculator;
  const auto straight = calculator.pack(example.a, example.b);
  const auto swapped = calculator.pack(example.b, example.a);

  ++evaluation.calculator_examples;
  if (pass.product == calculator.run(straight)) {
    ++evaluation.calculator_exact;
  }
  for (auto index = 0uz; index < calculator.input_bits(); ++index) {
    const auto bit = Bits{1} << index;
    if (((pass.operand_bits ^ straight) & bit) == 0) {
      ++evaluation.operand_matches_straight[index];
    }
    if (((pass.operand_bits ^ swapped) & bit) == 0) {
      ++evaluation.operand_matches_swapped[index];
    }
    if ((pass.operand_bits & bit) != 0) {
      ++evaluation.operand_ones[index];
    }
  }
}

Evaluation evaluate(const Network &network, const Task &task,
                    bool true_operands, Pass &pass) {
  auto evaluation = Evaluation{};
  evaluation.multiply_correct_per_bit.assign(task.result_bits(), 0);
  if (network.calculator) {
    const auto input_bits = network.calculator->calculator.input_bits();
    evaluation.operand_matches_straight.assign(input_bits, 0);
    evaluation.operand_matches_swapped.assign(input_bits, 0);
    evaluation.operand_ones.assign(input_bits, 0);
  }

  const auto result_mask = (Bits{1} << task.result_bits()) - 1;
  for (const auto op : task.operators) {
    auto &score = evaluation.operators[std::to_underlying(op)];
    for (auto a = Bits{0}; a < task.operand_values(); ++a) {
      for (auto b = Bits{0}; b < task.operand_values(); ++b) {
        const auto example = Example{a, b, op};
        forward_pass(network, task, example, {.true_operands = true_operands},
                     pass);

        const auto target = task.true_result(example);
        auto answer = Bits{0};
        const auto &outputs = pass.neurons.back();
        for (auto index = 0uz; index < outputs.size(); ++index) {
          if (outputs[index] >= 0.5f) {
            answer |= Bits{1} << index;
          }
          const auto error = static_cast<double>(outputs[index]) -
                             static_cast<double>(bit_as_scalar(target, index));
          evaluation.loss_sum += 0.5 * error * error;
        }

        const auto wrong_bits = (answer ^ target) & result_mask;
        ++evaluation.examples;
        ++score.examples;
        score.correct_bits +=
            task.result_bits() -
            static_cast<std::size_t>(std::popcount(wrong_bits));
        if (wrong_bits == 0) {
          ++score.correct_answers;
        }

        if (network.calculator && pass.product == 0) {
          ++evaluation.calculator_gives_zero[std::to_underlying(op)];
        }
        if (network.calculator && pass.product == a * b) {
          ++evaluation.calculator_gives_product[std::to_underlying(op)];
        }

        if (op == Operator::MULTIPLY) {
          for (auto index = 0uz; index < task.result_bits(); ++index) {
            if ((wrong_bits & (Bits{1} << index)) == 0) {
              ++evaluation.multiply_correct_per_bit[index];
            }
          }
          if (network.calculator) {
            score_calculator(network, example, pass, evaluation);
          }
        }
      }
    }
  }
  return evaluation;
}

} // namespace experiment
