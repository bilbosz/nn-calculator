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
    return assign(options.calculator_layer, parse_number<std::size_t>(value));
  }
  if (name == "--operand-bits") {
    return assign(options.operand_bits, parse_number<std::size_t>(value));
  }
  if (name == "--calculator") {
    options.commands = value == "commands";
    return options.commands || value == "multiplier";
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
  const auto multiplier_only =
      options.self_test || options.rule == Rule::BEST_STRENGTH ||
      options.rule == Rule::BEST_DIRECTION || options.rule == Rule::GATES;
  if (options.commands && multiplier_only) {
    return false;
  }
  if ((options.start_command || options.command_rule) && !options.commands) {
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
  const auto calculator = options.calculator();
  for (auto layer = options.calculator_layer;
       options.calculator_to_answer != 0.0f &&
       layer < options.hidden_layers.size();
       ++layer) {
    if (options.hidden_layers[layer] < calculator.output_bits()) {
      return false;
    }
  }
  return options.calculator_layer >= 1 &&
         options.calculator_layer <= options.hidden_layers.size() &&
         options.hidden_layers[options.calculator_layer - 1] >=
             calculator.input_bits();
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
      "  --operand-bits N        bits of a and of b, 2 to 8 (8)\n"
      "  --calculator KIND       multiplier: two operands in, a * b out\n"
      "                          commands: three more inputs pick one of\n"
      "                          + - * / and or not off (multiplier)\n"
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
      "  --first-operators CHARS operators of the first --first-steps steps\n"
      "  --first-steps N         length of that first phase (0)\n"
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
  return std::format(
      "rule={} layers={} calculator-layer={} operand-bits={} operators={} "
      "steps={} helper-steps={} first-operators={} first-steps={} "
      "sample-inputs={} inputs-visible={} visible-inputs-learn={} "
      "learning-rate={} "
      "calculator-scale={} calculator-to-answer={} seed={} calculator={} "
      "off={} command-scale={} start-command={} start-command-bias={} "
      "command-rule={}",
      to_string(rule), layers, calculator_layer, operand_bits, operator_chars,
      steps, helper_steps, first_operator_chars, first_steps,
      sample_inputs ? 1 : 0, inputs_visible ? 1 : 0,
      visible_inputs_learn ? 1 : 0, learning_rate, calculator_scale,
      calculator_to_answer, seed, commands ? "commands" : "multiplier",
      std::ranges::find(OFF_MODE_NAMES, off, &OffModeName::mode)->name,
      command_scale,
      start_command ? COMMAND_NAMES[std::to_underlying(*start_command)] : "-",
      start_command_bias, to_string(command_rule.value_or(rule)));
}

} // namespace experiment
