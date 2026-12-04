#include "calculator.hpp"
#include "calculator_rules.hpp"
#include "evaluation.hpp"
#include "multiplier_circuit.hpp"
#include "network.hpp"
#include "options.hpp"
#include "task.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <print>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using namespace experiment;

static void print_header(const Task &task, bool commands) {
  auto header = std::string{"header\tstep\tloss"};
  for (const auto op : task.operators) {
    const auto ch = OPERATOR_CHARS[std::to_underlying(op)];
    header += std::format("\t{0}bits\t{0}answers", ch);
  }
  header += "\tcalculator\toperands";
  for (const auto op : task.operators) {
    if (commands) {
      header += std::format("\t{}calc", OPERATOR_CHARS[std::to_underlying(op)]);
    }
  }
  std::println("{}", header);
}

static void print_row(const Task &task, bool commands, std::uint64_t step,
                      const Evaluation &evaluation) {
  auto row = std::format("row\t{}\t{:.4f}", step, evaluation.mean_loss());
  for (const auto op : task.operators) {
    row += std::format("\t{:.4f}\t{:.4f}",
                       evaluation.bit_accuracy(op, task.result_bits()),
                       evaluation.answer_accuracy(op));
  }
  row += std::format("\t{:.4f}\t{:.4f}", evaluation.calculator_accuracy(),
                     evaluation.operand_agreement());
  for (const auto op : task.operators) {
    if (commands) {
      row += std::format("\t{:.4f}", evaluation.calculator_answer_share(op));
    }
  }
  std::println("{}", row);
}

static void print_linear_header(const Network &network) {
  auto header = std::string{"header\tstep\tloss\tbits\tanswers"};
  for (auto which = 1uz; which <= network.calculators.size(); ++which) {
    header += std::format("\tcalc{0}\tinputs{0}", which);
  }
  std::println("{}", header);
}

static void print_linear_row(const Task &task, std::uint64_t step,
                             const Evaluation &evaluation) {
  auto row = std::format(
      "row\t{}\t{:.4f}\t{:.4f}\t{:.4f}", step, evaluation.mean_loss(),
      evaluation.bit_accuracy(Operator::ADD, task.result_bits()),
      evaluation.answer_accuracy(Operator::ADD));
  for (const auto &score : evaluation.calculators) {
    row += std::format("\t{:.4f}\t{:.4f}", score.accuracy(),
                       score.input_agreement());
  }
  std::println("{}", row);
}

static void print_counts(std::string_view tag,
                         const std::vector<std::uint64_t> &counts,
                         std::uint64_t examples) {
  if (counts.empty() || examples == 0) {
    return;
  }
  auto line = std::string{tag};
  for (const auto count : counts) {
    line += std::format("\t{:.3f}", static_cast<double>(count) /
                                        static_cast<double>(examples));
  }
  std::println("{}", line);
}

static void
print_per_operator(std::string_view tag, const Task &task,
                   const Evaluation &evaluation,
                   const std::array<std::uint64_t, OPERATOR_COUNT> &counts) {
  auto line = std::string{tag};
  for (const auto op : task.operators) {
    const auto index = std::to_underlying(op);
    line += std::format(
        "\t{}\t{:.3f}", OPERATOR_CHARS[index],
        static_cast<double>(counts[index]) /
            static_cast<double>(evaluation.operators[index].examples));
  }
  std::println("{}", line);
}

static void print_commands(const Task &task, const Evaluation &evaluation) {
  auto names = std::string{"command-names\t"};
  for (const auto name : COMMAND_NAMES) {
    names += std::format("\t{}", name);
  }
  std::println("{}", names);
  for (const auto op : task.operators) {
    auto line = std::format("command-chosen\t{}",
                            OPERATOR_CHARS[std::to_underlying(op)]);
    for (auto command = 0uz; command < COMMAND_COUNT; ++command) {
      line += std::format("\t{:.3f}", evaluation.command_share(
                                          op, static_cast<Command>(command)));
    }
    std::println("{}", line);
  }
}

static void print_end_of_operators(const Task &task, bool has_calculator,
                                   bool commands,
                                   const Evaluation &evaluation) {
  print_counts(
      "multiply-bits", evaluation.multiply_correct_per_bit,
      evaluation.operators[std::to_underlying(Operator::MULTIPLY)].examples);
  print_counts("operands-straight", evaluation.operand_matches_straight,
               evaluation.calculator_examples);
  print_counts("operands-swapped", evaluation.operand_matches_swapped,
               evaluation.calculator_examples);
  print_counts("operands-ones", evaluation.operand_ones,
               evaluation.calculator_examples);
  if (has_calculator) {
    print_per_operator("calculator-gives-zero", task, evaluation,
                       evaluation.calculator_gives_zero);
    print_per_operator("calculator-gives-product", task, evaluation,
                       evaluation.calculator_gives_product);
  }
  if (commands) {
    print_per_operator("calculator-gives-answer", task, evaluation,
                       evaluation.calculator_gives_answer);
    print_commands(task, evaluation);
  }
}

static void print_end_of_linear(const Evaluation &evaluation) {
  print_counts("answer-bits", evaluation.correct_per_bit, evaluation.examples);
  for (auto which = 0uz; which < evaluation.calculators.size(); ++which) {
    const auto &score = evaluation.calculators[which];
    print_counts(std::format("inputs-straight-{}", which + 1),
                 score.matches_straight, score.examples);
    print_counts(std::format("inputs-swapped-{}", which + 1),
                 score.matches_swapped, score.examples);
    print_counts(std::format("inputs-ones-{}", which + 1), score.ones,
                 score.examples);
  }
}

static int train(const Options &options) {
  const auto is_linear = options.task == TaskKind::LINEAR;
  const auto task =
      is_linear ? Task::linear(options.operand_bits, options.linear_part)
                : Task{options.operand_bits, options.operators};

  auto neuron_counts = std::vector<std::size_t>{task.input_bits()};
  neuron_counts.append_range(options.hidden_layers);
  neuron_counts.push_back(task.result_bits());

  auto placements = std::vector<CalculatorPlacement>{};
  auto rules = std::vector<CalculatorRules>{};
  if (options.rule != Rule::PLAIN) {
    for (auto which = 0uz; which < options.calculator_kinds.size(); ++which) {
      const auto calculator = options.calculator(which);
      placements.push_back({options.calculator_layers[which] - 1, calculator,
                            options.inputs_visible,
                            options.visible_inputs_learn});
      rules.emplace_back(calculator);
    }
  }
  const auto has_calculator = !placements.empty();

  auto network = Network::create(neuron_counts, placements, options.seed);
  if (has_calculator && options.calculator_to_answer != 0.0f) {
    network.wire_calculator_to_answer(options.calculator_to_answer);
  }
  if (has_calculator && options.calculator_to_calculator != 0.0f) {
    network.wire_calculators_together(options.calculator_to_calculator);
  }
  if (has_calculator && options.adder_starts_at_zero != 0.0f) {
    network.start_adders_at_zero(options.adder_starts_at_zero);
  }
  if (has_calculator && options.start_command) {
    network.start_at_command(*options.start_command,
                             options.start_command_bias);
  }
  const auto commands = has_calculator && options.has_commands();
  auto pass = Pass(network);
  auto example_rng = std::mt19937(options.seed ^ 0x9e3779b9u);
  auto sampling_rng = std::mt19937(options.seed ^ 0x7f4a7c15u);
  const auto true_operands = options.rule == Rule::ORACLE;
  const auto calculator_input = CalculatorInput{
      .true_operands = true_operands,
      .sampling_rng = options.sample_inputs ? &sampling_rng : nullptr,
  };
  const auto is_only = [&](Operator op) {
    return options.first_operators == std::vector{op};
  };
  auto first_part = options.linear_part;
  if (is_only(Operator::MULTIPLY)) {
    first_part = LinearPart::MULTIPLY_ONLY;
  } else if (is_only(Operator::ADD)) {
    first_part = LinearPart::ADD_ONLY;
  }
  auto first_task = task;
  if (is_linear) {
    first_task = Task::linear(options.operand_bits, first_part);
  } else if (!options.first_operators.empty()) {
    first_task = Task{options.operand_bits, options.first_operators};
  }
  const auto print_measurement = [&](std::uint64_t step,
                                     const Evaluation &evaluation) {
    if (is_linear) {
      print_linear_row(task, step, evaluation);
    } else {
      print_row(task, commands, step, evaluation);
    }
  };

  std::println("config\t{}", options.summary());
  if (is_linear) {
    print_linear_header(network);
  } else {
    print_header(task, commands);
  }
  print_measurement(0, evaluate(network, task, true_operands, pass));

  const auto started = std::chrono::steady_clock::now();
  const auto report_every =
      std::max<std::uint64_t>(1, options.steps / options.reports);
  auto evaluation = Evaluation{};
  for (auto step = std::uint64_t{1}; step <= options.steps; ++step) {
    const auto example = step <= options.first_steps
                             ? first_task.random_example(example_rng)
                             : task.random_example(example_rng);
    const auto helped = step <= options.helper_steps;
    const auto settings = TrainingSettings{
        .learning_rate = options.learning_rate,
        .rule = helped ? Rule::HELPER : options.rule,
        .command_rule =
            helped ? Rule::HELPER : options.command_rule.value_or(options.rule),
        .calculator_scale = options.calculator_scale,
        .command_scale = options.command_scale,
        .helper_only_for = helped && options.helper_calculator != 0
                               ? std::optional{options.helper_calculator - 1}
                               : std::nullopt,
        .rule_beside_helper = options.rule,
    };
    forward_pass(network, task, example, calculator_input, pass);
    backward_pass(network, task, example, settings, rules, pass);

    if (step % report_every == 0 || step == options.steps) {
      evaluation = evaluate(network, task, true_operands, pass);
      print_measurement(step, evaluation);
    }
  }

  const auto seconds =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
          .count();
  if (is_linear) {
    print_end_of_linear(evaluation);
  } else {
    print_end_of_operators(task, has_calculator, commands, evaluation);
  }
  std::println("seconds\t{:.1f}", seconds);
  return 0;
}

static int self_test(const Options &options) {
  const auto calculator = Calculator{options.operand_bits};
  auto circuit = MultiplierCircuit(options.operand_bits);
  const auto inputs = calculator.input_bits();
  const auto outputs = calculator.output_bits();
  const auto combinations = Bits{1} << inputs;

  auto wrong_products = std::uint64_t{0};
  auto real_effects = std::uint64_t{0};
  auto real_effects_seen = std::uint64_t{0};
  auto real_effects_reversed = std::uint64_t{0};
  auto real_effects_missed = std::uint64_t{0};
  auto no_effects = std::uint64_t{0};
  auto no_effects_invented = std::uint64_t{0};

  auto one_output = std::vector<Scalar>(outputs);
  auto gate_slopes = std::vector<Scalar>(inputs);
  for (auto bits = Bits{0}; bits < combinations; ++bits) {
    const auto product = calculator.run(bits);
    if (circuit.run(bits) != product) {
      ++wrong_products;
    }
    for (auto output = 0uz; output < outputs; ++output) {
      std::ranges::fill(one_output, 0.0f);
      one_output[output] = 1.0f;
      circuit.slopes_of_inputs(one_output, gate_slopes);
      for (auto input = 0uz; input < inputs; ++input) {
        const auto flipped = bits ^ (Bits{1} << input);
        const auto flip_slope =
            (bit_as_scalar(calculator.run(flipped), output) -
             bit_as_scalar(product, output)) /
            (bit_as_scalar(flipped, input) - bit_as_scalar(bits, input));
        const auto gate_slope = gate_slopes[input];
        if (flip_slope == 0.0f) {
          ++no_effects;
          no_effects_invented += gate_slope != 0.0f;
        } else {
          ++real_effects;
          real_effects_seen += gate_slope * flip_slope > 0.0f;
          real_effects_reversed += gate_slope * flip_slope < 0.0f;
          real_effects_missed += gate_slope == 0.0f;
        }
      }
    }
  }

  const auto share = [](std::uint64_t part, std::uint64_t whole) {
    return 100.0 * static_cast<double>(part) / static_cast<double>(whole);
  };
  std::println("multiplier circuit: {} gates for {} x {} bits",
               circuit.gate_count(), options.operand_bits,
               options.operand_bits);
  std::println("wrong products: {} of {}", wrong_products, combinations);
  std::println("flips that change an output bit: {}", real_effects);
  std::println("  gates agree on the direction: {:.2f}%",
               share(real_effects_seen, real_effects));
  std::println("  gates say the opposite:       {:.2f}%",
               share(real_effects_reversed, real_effects));
  std::println("  gates say nothing happens:    {:.2f}%",
               share(real_effects_missed, real_effects));
  std::println("flips that leave an output bit alone: {}", no_effects);
  std::println("  gates invent an effect:       {:.2f}%",
               share(no_effects_invented, no_effects));
  return wrong_products == 0 ? 0 : 1;
}

int main(int argc, char **argv) {
  const auto options = Options::parse(argc, argv);
  if (!options) {
    std::print(stderr, "\n{}", Options::usage());
    return 2;
  }
  return options->self_test ? self_test(*options) : train(*options);
}
