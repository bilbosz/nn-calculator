#include "evaluation.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <random>
#include <utility>

namespace experiment {

static double ratio(std::uint64_t part, std::uint64_t whole) {
  return whole == 0 ? 0.0
                    : static_cast<double>(part) / static_cast<double>(whole);
}

double CalculatorScore::accuracy() const {
  return ratio(exact, examples);
}

double CalculatorScore::input_agreement() const {
  const auto straight =
      std::reduce(matches_straight.begin(), matches_straight.end());
  const auto swapped =
      std::reduce(matches_swapped.begin(), matches_swapped.end());
  return ratio(std::max(straight, swapped), examples * matches_straight.size());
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

double Evaluation::calculator_answer_share(Operator op) const {
  const auto index = std::to_underlying(op);
  return ratio(calculator_gives_answer[index], operators[index].examples);
}

double Evaluation::command_share(Operator op, Command command) const {
  const auto index = std::to_underlying(op);
  return ratio(command_chosen[index][std::to_underlying(command)],
               operators[index].examples);
}

static void score_first_calculator(const Network &network,
                                   const Example &example, const Pass &pass,
                                   Evaluation &evaluation) {
  const auto &calculator = network.calculators.front().calculator;
  const auto &state = pass.calculators.front();
  const auto straight = calculator.pack(example.a, example.b);
  const auto swapped = calculator.pack(example.b, example.a);

  ++evaluation.calculator_examples;
  if (state.output == example.a * example.b) {
    ++evaluation.calculator_exact;
  }
  for (auto index = 0uz; index < calculator.input_bits(); ++index) {
    const auto bit = Bits{1} << index;
    if ((state.inputs & bit) != 0) {
      ++evaluation.operand_ones[index];
    }
    if (index >= evaluation.operand_matches_straight.size()) {
      continue;
    }
    if (((state.inputs ^ straight) & bit) == 0) {
      ++evaluation.operand_matches_straight[index];
    }
    if (((state.inputs ^ swapped) & bit) == 0) {
      ++evaluation.operand_matches_swapped[index];
    }
  }
}

static void score_calculators(const Network &network, const Task &task,
                              const Example &example, const Pass &pass,
                              Evaluation &evaluation) {
  for (auto which = 0uz; which < network.calculators.size(); ++which) {
    const auto &calculator = network.calculators[which].calculator;
    const auto &state = pass.calculators[which];
    auto &score = evaluation.calculators[which];
    const auto straight = true_inputs(task, calculator, example);
    const auto swapped =
        calculator.pack(calculator.second(straight), calculator.first(straight),
                        calculator.command(straight));

    ++score.examples;
    if (state.output == calculator.run(straight)) {
      ++score.exact;
    }
    for (auto index = 0uz; index < calculator.input_bits(); ++index) {
      const auto bit = Bits{1} << index;
      if ((state.inputs & bit) != 0) {
        ++score.ones[index];
      }
      if (index >= score.matches_straight.size()) {
        continue;
      }
      if (((state.inputs ^ straight) & bit) == 0) {
        ++score.matches_straight[index];
      }
      if (((state.inputs ^ swapped) & bit) == 0) {
        ++score.matches_swapped[index];
      }
    }
  }
}

static void score_example(const Network &network, const Task &task,
                          const Example &example, bool true_operands,
                          Pass &pass, Evaluation &evaluation) {
  const auto op = example.op;
  auto &score = evaluation.operators[std::to_underlying(op)];
  const auto result_mask = (Bits{1} << task.result_bits()) - 1;
  const auto has_calculator = !network.calculators.empty();
  forward_pass(network, task, example, {.true_operands = true_operands}, pass);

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
      task.result_bits() - static_cast<std::size_t>(std::popcount(wrong_bits));
  if (wrong_bits == 0) {
    ++score.correct_answers;
  }
  for (auto index = 0uz; index < task.result_bits(); ++index) {
    if ((wrong_bits & (Bits{1} << index)) == 0) {
      ++evaluation.correct_per_bit[index];
    }
  }
  score_calculators(network, task, example, pass, evaluation);
  if (task.kind == TaskKind::LINEAR) {
    return;
  }

  if (has_calculator) {
    const auto &state = pass.calculators.front();
    if (state.output == 0) {
      ++evaluation.calculator_gives_zero[std::to_underlying(op)];
    }
    if (state.output == example.a * example.b) {
      ++evaluation.calculator_gives_product[std::to_underlying(op)];
    }
    if (state.output == target) {
      ++evaluation.calculator_gives_answer[std::to_underlying(op)];
    }
    const auto command =
        network.calculators.front().calculator.command(state.inputs);
    ++evaluation
          .command_chosen[std::to_underlying(op)][std::to_underlying(command)];
  }

  if (op == Operator::MULTIPLY) {
    for (auto index = 0uz; index < task.result_bits(); ++index) {
      if ((wrong_bits & (Bits{1} << index)) == 0) {
        ++evaluation.multiply_correct_per_bit[index];
      }
    }
    if (has_calculator) {
      score_first_calculator(network, example, pass, evaluation);
    }
  }
}

Evaluation evaluate(const Network &network, const Task &task,
                    bool true_operands, Pass &pass) {
  auto evaluation = Evaluation{};
  evaluation.multiply_correct_per_bit.assign(task.result_bits(), 0);
  evaluation.correct_per_bit.assign(task.result_bits(), 0);
  if (!network.calculators.empty()) {
    const auto &calculator = network.calculators.front().calculator;
    evaluation.operand_matches_straight.assign(2 * calculator.operand_bits, 0);
    evaluation.operand_matches_swapped.assign(2 * calculator.operand_bits, 0);
    evaluation.operand_ones.assign(calculator.input_bits(), 0);
  }
  for (const auto &placement : network.calculators) {
    auto &score = evaluation.calculators.emplace_back();
    score.matches_straight.assign(2 * placement.calculator.operand_bits, 0);
    score.matches_swapped.assign(2 * placement.calculator.operand_bits, 0);
    score.ones.assign(placement.calculator.input_bits(), 0);
  }

  if (task.kind == TaskKind::LINEAR) {
    auto rng = std::mt19937(LINEAR_SAMPLE_SEED);
    for (auto index = 0uz; index < LINEAR_SAMPLE_SIZE; ++index) {
      score_example(network, task, task.random_example(rng), true_operands,
                    pass, evaluation);
    }
    return evaluation;
  }

  for (const auto op : task.operators) {
    for (auto a = Bits{0}; a < task.operand_values(); ++a) {
      for (auto b = Bits{0}; b < task.operand_values(); ++b) {
        score_example(network, task, Example{a, b, op}, true_operands, pass,
                      evaluation);
      }
    }
  }
  return evaluation;
}

} // namespace experiment
