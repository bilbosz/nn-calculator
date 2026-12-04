#include "options.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <optional>
#include <print>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace experiment {

struct RuleName {
  Rule rule;
  std::string_view name;
  std::string_view meaning;
};

constexpr auto RULE_NAMES = std::array{
    RuleName{Rule::PLAIN, "plain", "no calculator, ordinary neurons only"},
    RuleName{Rule::FROZEN, "frozen",
             "calculator present, its input neurons get no slope"},
    RuleName{Rule::ORACLE, "oracle",
             "calculator is fed the true a and b, nothing to learn before it"},
    RuleName{Rule::HELPER, "helper",
             "input neurons are aimed at the true a and b (a helper loss)"},
    RuleName{Rule::FLIP_STRENGTH, "flip-strength",
             "flip each input bit; slope = loss change estimated from slopes"},
    RuleName{Rule::FLIP_DIRECTION, "flip-direction",
             "flip each input bit; aim at the flipped bit when the estimate "
             "drops"},
    RuleName{Rule::TRIAL_STRENGTH, "trial-strength",
             "flip each input bit, rerun the later layers; slope = real loss "
             "change"},
    RuleName{Rule::TRIAL_DIRECTION, "trial-direction",
             "flip each input bit, rerun the later layers; aim at the flipped "
             "bit when the real loss drops"},
    RuleName{Rule::BEST_STRENGTH, "best-strength",
             "aim at the combination with the lowest slope-weighted cost"},
    RuleName{
        Rule::BEST_DIRECTION, "best-direction",
        "aim at the combination closest to the result the slopes point at"},
    RuleName{Rule::GATES, "gates",
             "chain rule through the multiplier written as soft logic gates"},
};

struct OffModeName {
  OffMode mode;
  std::string_view name;
};

constexpr auto OFF_MODE_NAMES = std::array{
    OffModeName{OffMode::ZERO, "zero"},
    OffModeName{OffMode::BITS, "bits"},
    OffModeName{OffMode::NEURONS, "neurons"},
};

struct CalculatorKindName {
  CalculatorKind kind;
  std::string_view name;
};

constexpr auto CALCULATOR_KIND_NAMES = std::array{
    CalculatorKindName{CalculatorKind::MULTIPLIER, "multiplier"},
    CalculatorKindName{CalculatorKind::COMMANDS, "commands"},
    CalculatorKindName{CalculatorKind::ADDER, "adder"},
};

std::string_view to_string(Rule rule) {
  return std::ranges::find(RULE_NAMES, rule, &RuleName::rule)->name;
}

template <typename Number>
static std::optional<Number> parse_number(std::string_view text) {
  auto number = Number{};
  const auto *end = text.data() + text.size();
  const auto [parsed_end, error] = std::from_chars(text.data(), end, number);
  if (error != std::errc{} || parsed_end != end) {
    return std::nullopt;
  }
  return number;
}

static std::optional<std::vector<std::size_t>>
parse_sizes(std::string_view text) {
  auto sizes = std::vector<std::size_t>{};
  while (!text.empty()) {
    const auto comma = std::min(text.find(','), text.size());
    const auto size = parse_number<std::size_t>(text.substr(0, comma));
    if (!size || *size == 0) {
      return std::nullopt;
    }
    sizes.push_back(*size);
    text.remove_prefix(std::min(comma + 1, text.size()));
  }
  if (sizes.empty()) {
    return std::nullopt;
  }
  return sizes;
}

static std::optional<std::vector<Operator>>
parse_operators(std::string_view text) {
  auto operators = std::vector<Operator>{};
  for (const auto ch : text) {
    const auto it = std::ranges::find(OPERATOR_CHARS, ch);
    if (it == OPERATOR_CHARS.end()) {
      return std::nullopt;
    }
    operators.push_back(
        static_cast<Operator>(std::distance(OPERATOR_CHARS.begin(), it)));
  }
  if (operators.empty()) {
    return std::nullopt;
  }
  return operators;
}

static std::optional<std::vector<CalculatorKind>>
parse_calculator_kinds(std::string_view text) {
  auto kinds = std::vector<CalculatorKind>{};
  while (!text.empty()) {
    const auto comma = std::min(text.find(','), text.size());
    const auto it =
        std::ranges::find(CALCULATOR_KIND_NAMES, text.substr(0, comma),
                          &CalculatorKindName::name);
    if (it == CALCULATOR_KIND_NAMES.end()) {
      return std::nullopt;
    }
    kinds.push_back(it->kind);
    text.remove_prefix(std::min(comma + 1, text.size()));
  }
  if (kinds.empty()) {
    return std::nullopt;
  }
  return kinds;
}

template <typename Value>
static bool assign(Value &target, std::optional<Value> parsed) {
  if (!parsed) {
    return false;
  }
  target = std::move(*parsed);
  return true;
}

static bool assign_option(Options &options, std::string_view name,
                          std::string_view value) {
  if (name == "--rule") {
    const auto it = std::ranges::find(RULE_NAMES, value, &RuleName::name);
    if (it == RULE_NAMES.end()) {
      return false;
    }
    options.rule = it->rule;
    return true;
  }
  if (name == "--layers") {
    return assign(options.hidden_layers, parse_sizes(value));
  }
  if (name == "--calculator-layer") {
    return assign(options.calculator_layers, parse_sizes(value));
  }
  if (name == "--task") {
    options.task = value == "linear" ? TaskKind::LINEAR : TaskKind::OPERATORS;
    return value == "linear" || value == "operators";
  }
  if (name == "--linear-part") {
    if (value == "whole") {
      options.linear_part = LinearPart::WHOLE;
    } else if (value == "multiply") {
      options.linear_part = LinearPart::MULTIPLY_ONLY;
    } else if (value == "add") {
      options.linear_part = LinearPart::ADD_ONLY;
    } else {
      return false;
    }
    return true;
  }
  if (name == "--adder-starts-at-zero") {
    return assign(options.adder_starts_at_zero, parse_number<Scalar>(value));
  }
  if (name == "--calculator-to-calculator") {
    return assign(options.calculator_to_calculator,
                  parse_number<Scalar>(value));
  }
  if (name == "--operand-bits") {
    return assign(options.operand_bits, parse_number<std::size_t>(value));
  }
  if (name == "--calculator") {
    return assign(options.calculator_kinds, parse_calculator_kinds(value));
  }
  if (name == "--off") {
    const auto it =
        std::ranges::find(OFF_MODE_NAMES, value, &OffModeName::name);
    if (it == OFF_MODE_NAMES.end()) {
      return false;
    }
    options.off = it->mode;
    return true;
  }
  if (name == "--command-rule") {
    const auto it = std::ranges::find(RULE_NAMES, value, &RuleName::name);
    if (it == RULE_NAMES.end()) {
      return false;
    }
    options.command_rule = it->rule;
    return true;
  }
  if (name == "--command-scale") {
    return assign(options.command_scale, parse_number<Scalar>(value));
  }
  if (name == "--start-command") {
    const auto it = std::ranges::find(COMMAND_NAMES, value);
    if (it == COMMAND_NAMES.end()) {
      return false;
    }
    options.start_command =
        static_cast<Command>(std::distance(COMMAND_NAMES.begin(), it));
    return true;
  }
  if (name == "--start-command-bias") {
    return assign(options.start_command_bias, parse_number<Scalar>(value));
  }
  if (name == "--operators") {
    return assign(options.operators, parse_operators(value));
  }
  if (name == "--steps") {
    return assign(options.steps, parse_number<std::uint64_t>(value));
  }
  if (name == "--reports") {
    return assign(options.reports, parse_number<std::uint64_t>(value));
  }
  if (name == "--first-operators") {
    return assign(options.first_operators, parse_operators(value));
  }
  if (name == "--first-steps") {
    return assign(options.first_steps, parse_number<std::uint64_t>(value));
  }
  if (name == "--sample-inputs") {
    const auto flag = parse_number<int>(value);
    options.sample_inputs = flag && *flag != 0;
    return flag.has_value();
  }
  if (name == "--visible-inputs-learn") {
    const auto flag = parse_number<int>(value);
    options.visible_inputs_learn = flag && *flag != 0;
    return flag.has_value();
  }
  if (name == "--inputs-visible") {
    const auto flag = parse_number<int>(value);
    options.inputs_visible = flag && *flag != 0;
    return flag.has_value();
  }
  if (name == "--helper-calculator") {
    return assign(options.helper_calculator, parse_number<std::size_t>(value));
  }
  if (name == "--helper-steps") {
    return assign(options.helper_steps, parse_number<std::uint64_t>(value));
  }
  if (name == "--learning-rate") {
    return assign(options.learning_rate, parse_number<Scalar>(value));
  }
  if (name == "--calculator-scale") {
    return assign(options.calculator_scale, parse_number<Scalar>(value));
  }
  if (name == "--calculator-to-answer") {
    return assign(options.calculator_to_answer, parse_number<Scalar>(value));
  }
  if (name == "--seed") {
    return assign(options.seed, parse_number<std::uint32_t>(value));
  }
  return false;
}

static bool is_consistent(const Options &options) {
  if (options.operand_bits < 2 || options.operand_bits > 8 ||
      options.reports == 0) {
    return false;
  }
  if (options.rule == Rule::PLAIN) {
    return true;
  }
  const auto &kinds = options.calculator_kinds;
  const auto &layers = options.calculator_layers;
  const auto &hidden = options.hidden_layers;
  const auto count = kinds.size();
  if (count != layers.size()) {
    return false;
  }
  const auto is_trial = [](Rule rule) {
    return rule == Rule::TRIAL_STRENGTH || rule == Rule::TRIAL_DIRECTION;
  };
  const auto one_multiplier =
      count == 1 && kinds.front() == CalculatorKind::MULTIPLIER;
  const auto multiplier_only =
      options.self_test || options.rule == Rule::BEST_STRENGTH ||
      options.rule == Rule::BEST_DIRECTION || options.rule == Rule::GATES;
  if (multiplier_only && !one_multiplier) {
    return false;
  }
  if ((options.start_command || options.command_rule) &&
      !options.has_commands()) {
    return false;
  }
  const auto fits_commands = [](Rule rule) {
    return rule == Rule::FROZEN || rule == Rule::HELPER ||
           rule == Rule::FLIP_STRENGTH || rule == Rule::FLIP_DIRECTION ||
           rule == Rule::TRIAL_STRENGTH || rule == Rule::TRIAL_DIRECTION;
  };
  if (options.command_rule && !fits_commands(*options.command_rule)) {
    return false;
  }
  if (count > 1 && (options.has_commands() || is_trial(options.rule))) {
    return false;
  }
  if (count < 2 && options.calculator_to_calculator != 0.0f) {
    return false;
  }
  if (options.helper_calculator > count) {
    return false;
  }

  for (auto which = 0uz; which < count; ++which) {
    const auto calculator = options.calculator(which);
    const auto layer = layers[which];
    if (layer < 1 || layer > hidden.size() ||
        hidden[layer - 1] < calculator.input_bits()) {
      return false;
    }
    const auto is_last = which + 1 == count;
    const auto wired = is_last ? options.calculator_to_answer != 0.0f
                               : options.calculator_to_calculator != 0.0f;
    const auto wired_until = is_last ? hidden.size() : layers[which + 1] - 1;
    if (!is_last && (layers[which + 1] <= layer ||
                     (wired && options.calculator(which + 1).operand_bits <
                                   calculator.output_bits()))) {
      return false;
    }
    for (auto later = layer; wired && later < wired_until; ++later) {
      if (hidden[later] < calculator.output_bits()) {
        return false;
      }
    }
  }
  return true;
}

std::optional<Options> Options::parse(int argc, char **argv) {
  auto options = Options{};
  auto index = 1;
  if (index < argc && std::string_view(argv[index]) == "self-test") {
    options.self_test = true;
    ++index;
  }
  for (; index < argc; index += 2) {
    if (index + 1 >= argc) {
      std::println(stderr, "error: {} needs a value", argv[index]);
      return std::nullopt;
    }
    if (!assign_option(options, argv[index], argv[index + 1])) {
      std::println(stderr, "error: cannot use {} {}", argv[index],
                   argv[index + 1]);
      return std::nullopt;
    }
  }
  if (!is_consistent(options)) {
    std::println(stderr, "error: the options do not fit together");
    return std::nullopt;
  }
  return options;
}

std::string Options::usage() {
  auto text = std::string{
      "usage: calculator-experiment [self-test] [--option value]...\n"
      "\n"
      "  --rule NAME             how slopes pass the calculator (see below)\n"
      "  --layers N,N,...        neurons in each in-between layer (64,64)\n"
      "  --calculator-layer K    in-between layer holding the calculator (2)\n"
      "  --task NAME             operators: a, b and an operator in, the\n"
      "                          result out. linear: a, x and b in,\n"
      "                          a * x + b out (operators)\n"
      "  --operand-bits N        bits of each input number, 2 to 8 (8)\n"
      "  --calculator KIND       multiplier: two operands in, a * b out\n"
      "                          commands: three more inputs pick one of\n"
      "                          + - * / and or not off\n"
      "                          adder: two numbers as wide as the answer in,\n"
      "                          their sum out (multiplier)\n"
      "                          For several calculators give both lists with\n"
      "                          commas: --calculator multiplier,adder\n"
      "                          --calculator-layer 1,2\n"
      "  --off MODE              what the next layer sees when the command\n"
      "                          is off. zero: 0. bits: the two operands as\n"
      "                          bits. neurons: the operand neurons as they\n"
      "                          are, with the ordinary slope (zero)\n"
      "  --command-rule NAME     rule for the three command neurons, when it\n"
      "                          differs from --rule (same as --rule)\n"
      "  --command-scale X       multiplies the slopes of the three command\n"
      "                          neurons (1)\n"
      "  --start-command NAME    starting bias of the command neurons that\n"
      "                          makes them pick this command (none)\n"
      "  --start-command-bias W  size of that bias (4)\n"
      "  --operators CHARS       operators to train on, from + * ^ = (+*^=)\n"
      "  --steps N               training steps (2000000)\n"
      "  --reports N             measurements during training (20)\n"
      "  --helper-steps N        first N steps use the helper rule (0)\n"
      "  --helper-calculator K   the helper phase teaches only the K-th\n"
      "                          calculator; the others keep --rule\n"
      "                          (0 = all of them)\n"
      "  --first-operators CHARS operators of the first --first-steps steps\n"
      "  --first-steps N         length of that first phase (0)\n"
      "                          With --task linear, --first-operators '*'\n"
      "                          keeps b at 0 in that phase (a * x alone), "
      "and\n"
      "                          '+' keeps x at 1 (a + b alone)\n"
      "  --sample-inputs 0|1     in training, a calculator input bit is 1\n"
      "                          with a chance equal to its neuron value (0)\n"
      "  --inputs-visible 0|1    the next layer also sees the calculator's\n"
      "                          input neurons, beside its output bits (0)\n"
      "  --visible-inputs-learn 0|1  the visible input neurons also take\n"
      "                          the ordinary slope from the next layer (1)\n"
      "  --learning-rate X       (0.1)\n"
      "  --calculator-scale X    multiplies the calculator input slopes (1)\n"
      "  --calculator-to-answer W  starting weight that carries calculator\n"
      "                          output bit j to answer bit j, through neuron\n"
      "                          j of each layer in between (0 = random)\n"
      "  --calculator-to-calculator W  starting weight that carries output\n"
      "                          bit j of a calculator to bit j of the first\n"
      "                          operand of the next calculator (0 = random)\n"
      "  --linear-part NAME      with --task linear: whole (default), or one\n"
      "                          part of it for training and measuring alike:\n"
      "                          multiply (b is always 0) or add (x is 1)\n"
      "  --adder-starts-at-zero W  an adder's second operand starts at 0 for\n"
      "                          every input: the weights into its neurons\n"
      "                          are 0 and their bias is -W, so the adder\n"
      "                          starts out passing its first operand through\n"
      "                          (0 = off)\n"
      "  --seed N                (1)\n"
      "\n"
      "rules:\n"};
  for (const auto &rule : RULE_NAMES) {
    text += std::format("  {:<15} {}\n", rule.name, rule.meaning);
  }
  return text;
}

std::string Options::summary() const {
  auto layers = std::string{};
  for (const auto size : hidden_layers) {
    layers += std::format("{}{}", layers.empty() ? "" : ",", size);
  }
  auto operator_chars = std::string{};
  for (const auto op : operators) {
    operator_chars += OPERATOR_CHARS[std::to_underlying(op)];
  }
  auto first_operator_chars = std::string{"-"};
  for (const auto op : first_operators) {
    first_operator_chars += OPERATOR_CHARS[std::to_underlying(op)];
  }
  auto calculator_layer_list = std::string{};
  for (const auto layer : calculator_layers) {
    calculator_layer_list +=
        std::format("{}{}", calculator_layer_list.empty() ? "" : ",", layer);
  }
  auto calculator_list = std::string{};
  for (const auto kind : calculator_kinds) {
    calculator_list +=
        std::format("{}{}", calculator_list.empty() ? "" : ",",
                    std::ranges::find(CALCULATOR_KIND_NAMES, kind,
                                      &CalculatorKindName::kind)
                        ->name);
  }
  return std::format(
      "rule={} layers={} calculator-layer={} operand-bits={} operators={} "
      "steps={} helper-steps={} first-operators={} first-steps={} "
      "sample-inputs={} inputs-visible={} visible-inputs-learn={} "
      "learning-rate={} "
      "calculator-scale={} calculator-to-answer={} seed={} calculator={} "
      "off={} command-scale={} start-command={} start-command-bias={} "
      "command-rule={} task={} calculator-to-calculator={} "
      "adder-starts-at-zero={} linear-part={} helper-calculator={}",
      to_string(rule), layers, calculator_layer_list, operand_bits,
      operator_chars, steps, helper_steps, first_operator_chars, first_steps,
      sample_inputs ? 1 : 0, inputs_visible ? 1 : 0,
      visible_inputs_learn ? 1 : 0, learning_rate, calculator_scale,
      calculator_to_answer, seed, calculator_list,
      std::ranges::find(OFF_MODE_NAMES, off, &OffModeName::mode)->name,
      command_scale,
      start_command ? COMMAND_NAMES[std::to_underlying(*start_command)] : "-",
      start_command_bias, to_string(command_rule.value_or(rule)),
      task == TaskKind::LINEAR ? "linear" : "operators",
      calculator_to_calculator, adder_starts_at_zero,
      linear_part == LinearPart::WHOLE           ? "whole"
      : linear_part == LinearPart::MULTIPLY_ONLY ? "multiply"
                                                 : "add",
      helper_calculator);
}

} // namespace experiment
