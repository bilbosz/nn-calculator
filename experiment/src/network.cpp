#include "network.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <utility>

namespace experiment {

constexpr Scalar WEIGHT_LOW = -0.5f;
constexpr Scalar WEIGHT_HIGH = 0.5f;
constexpr Scalar NEURON_THRESHOLD = 0.5f;

static Scalar sigmoid(Scalar sum) {
  return 1.0f / (1.0f + std::exp(-sum));
}

static Scalar steepness(Scalar neuron) {
  return neuron * (1.0f - neuron);
}

Network Network::create(std::span<const std::size_t> neuron_counts,
                        std::optional<CalculatorPlacement> calculator,
                        std::uint32_t seed) {
  auto network = Network{};
  network.calculator = calculator;

  auto rng = std::mt19937(seed);
  auto weight = std::uniform_real_distribution<Scalar>(WEIGHT_LOW, WEIGHT_HIGH);
  for (auto index = 0uz; index + 1 < neuron_counts.size(); ++index) {
    auto layer = DenseLayer{};
    layer.sender_count = neuron_counts[index];
    if (calculator && index == calculator->layer + 1) {
      layer.sender_count += calculator->calculator.output_bits();
      if (!calculator->inputs_visible) {
        layer.sender_count -= calculator->calculator.input_bits();
      }
    }
    layer.receiver_count = neuron_counts[index + 1];
    layer.weights.resize(layer.sender_count * layer.receiver_count);
    layer.biases.assign(layer.receiver_count, 0.0f);
    std::ranges::generate(layer.weights, [&] {
      return weight(rng);
    });
    network.layers.push_back(std::move(layer));
  }
  return network;
}

void Network::wire_calculator_to_answer(Scalar weight) {
  auto first_carrier = output_position_for_next_layer();
  for (auto index = calculator->layer + 1; index < layers.size(); ++index) {
    auto &layer = layers[index];
    for (auto bit = 0uz; bit < calculator->calculator.output_bits(); ++bit) {
      layer.weights[bit * layer.sender_count + first_carrier + bit] = weight;
      layer.biases[bit] = -0.5f * weight;
    }
    first_carrier = 0;
  }
}

void Network::start_at_command(Command command, Scalar bias) {
  auto &layer = layers[calculator->layer];
  const auto first_command_neuron = layer.receiver_count - COMMAND_BITS;
  for (auto bit = 0uz; bit < COMMAND_BITS; ++bit) {
    const auto is_one = ((std::to_underlying(command) >> bit) & 1u) != 0;
    layer.biases[first_command_neuron + bit] = is_one ? bias : -bias;
  }
}

Pass::Pass(const Network &network) {
  neurons.emplace_back(network.layers.front().sender_count);
  slopes.emplace_back(network.layers.front().sender_count);
  for (const auto &layer : network.layers) {
    neurons.emplace_back(layer.receiver_count);
    slopes.emplace_back(layer.receiver_count);
  }
  if (network.calculator) {
    const auto count =
        network.layers[network.calculator->layer + 1].sender_count;
    seen_by_next_layer.resize(count);
    slopes_from_next_layer.resize(count);
    trial_seen_by_next_layer.resize(count);
    trial_neurons = neurons;
    measured_loss_changes.resize(network.calculator->calculator.input_bits());
    command_rule_slopes.resize(network.calculator->calculator.input_bits());
  }
}

static void run_layer(const DenseLayer &layer, std::span<const Scalar> senders,
                      std::span<Scalar> receivers) {
  for (auto receiver = 0uz; receiver < layer.receiver_count; ++receiver) {
    const auto *weights = &layer.weights[receiver * layer.sender_count];
    auto sum = layer.biases[receiver];
    for (auto sender = 0uz; sender < layer.sender_count; ++sender) {
      sum += weights[sender] * senders[sender];
    }
    receivers[receiver] = sigmoid(sum);
  }
}

static Bits true_inputs(const Calculator &calculator, const Example &example) {
  if (!calculator.has_commands) {
    return calculator.pack(example.a, example.b);
  }
  switch (example.op) {
  case Operator::ADD:
    return calculator.pack(example.a, example.b, Command::ADD);
  case Operator::MULTIPLY:
    return calculator.pack(example.a, example.b, Command::MULTIPLY);
  case Operator::XOR:
    return calculator.pack(example.a, example.b, Command::OFF);
  case Operator::RETURN_A:
    return calculator.pack(example.a, 0, Command::ADD);
  }
  return 0;
}

static void show_calculator_output(const Calculator &calculator, Bits inputs,
                                   bool passes_neurons,
                                   std::span<const Scalar> input_neurons,
                                   std::span<Scalar> shown) {
  const auto output = calculator.run(inputs);
  for (auto index = 0uz; index < calculator.output_bits(); ++index) {
    shown[index] =
        passes_neurons ? input_neurons[index] : bit_as_scalar(output, index);
  }
}

static void run_calculator(const Network &network, const Example &example,
                           CalculatorInput calculator_input, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto ordinary_count = network.ordinary_count_beside_calculator();
  const auto neurons =
      std::span<const Scalar>(pass.neurons[network.calculator->layer + 1]);

  pass.calculator_inputs = 0;
  if (calculator_input.true_operands) {
    pass.calculator_inputs = true_inputs(calculator, example);
  } else {
    auto chance = std::uniform_real_distribution<Scalar>(0.0f, 1.0f);
    for (auto index = 0uz; index < calculator.input_bits(); ++index) {
      const auto threshold = calculator_input.sampling_rng
                                 ? chance(*calculator_input.sampling_rng)
                                 : NEURON_THRESHOLD;
      if (neurons[ordinary_count + index] >= threshold) {
        pass.calculator_inputs |= Bits{1} << index;
      }
    }
  }
  pass.calculator_output = calculator.run(pass.calculator_inputs);
  pass.neurons_passed = !calculator_input.true_operands &&
                        calculator.passes_neurons(pass.calculator_inputs);

  const auto output_position = network.output_position_for_next_layer();
  const auto seen = std::span<Scalar>(pass.seen_by_next_layer);
  std::ranges::copy(neurons.first(output_position), seen.begin());
  show_calculator_output(calculator, pass.calculator_inputs,
                         pass.neurons_passed, neurons.subspan(ordinary_count),
                         seen.subspan(output_position));
}

void forward_pass(const Network &network, const Task &task,
                  const Example &example, CalculatorInput calculator_input,
                  Pass &pass) {
  const auto input_bits = task.input_as_bits(example);
  for (auto index = 0uz; index < pass.neurons.front().size(); ++index) {
    pass.neurons.front()[index] = bit_as_scalar(input_bits, index);
  }

  for (auto index = 0uz; index < network.layers.size(); ++index) {
    const auto reads_calculator =
        index > 0 && network.has_calculator_after(index - 1);
    run_layer(network.layers[index],
              reads_calculator ? pass.seen_by_next_layer : pass.neurons[index],
              pass.neurons[index + 1]);
    if (network.has_calculator_after(index)) {
      run_calculator(network, example, calculator_input, pass);
    }
  }
}

static Scalar loss_of(std::span<const Scalar> answer_neurons, Bits target) {
  auto loss = 0.0f;
  for (auto index = 0uz; index < answer_neurons.size(); ++index) {
    const auto error = answer_neurons[index] - bit_as_scalar(target, index);
    loss += 0.5f * error * error;
  }
  return loss;
}

static Scalar loss_with_inputs(const Network &network, Bits inputs, Bits target,
                               Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto neurons =
      std::span<const Scalar>(pass.neurons[network.calculator->layer + 1]);
  show_calculator_output(
      calculator, inputs, calculator.passes_neurons(inputs),
      neurons.subspan(network.ordinary_count_beside_calculator()),
      std::span<Scalar>(pass.trial_seen_by_next_layer)
          .subspan(network.output_position_for_next_layer()));
  for (auto index = network.calculator->layer + 1;
       index < network.layers.size(); ++index) {
    const auto reads_calculator = index == network.calculator->layer + 1;
    run_layer(network.layers[index],
              reads_calculator ? pass.trial_seen_by_next_layer
                               : pass.trial_neurons[index],
              pass.trial_neurons[index + 1]);
  }
  return loss_of(pass.trial_neurons.back(), target);
}

static void measure_loss_changes(const Network &network, Bits target,
                                 std::size_t first_input, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto loss = loss_of(pass.neurons.back(), target);
  std::ranges::copy(pass.seen_by_next_layer,
                    pass.trial_seen_by_next_layer.begin());
  for (auto index = first_input; index < calculator.input_bits(); ++index) {
    const auto flipped = pass.calculator_inputs ^ (Bits{1} << index);
    const auto passes = calculator.passes_neurons(flipped);
    const auto shows_the_same =
        passes == pass.neurons_passed &&
        (passes || calculator.run(flipped) == pass.calculator_output);
    pass.measured_loss_changes[index] =
        shows_the_same
            ? 0.0f
            : loss_with_inputs(network, flipped, target, pass) - loss;
  }
}

static void learn_layer(DenseLayer &layer, std::span<const Scalar> senders,
                        std::span<const Scalar> receivers,
                        std::span<const Scalar> receiver_slopes,
                        std::span<Scalar> sender_slopes, Scalar learning_rate) {
  std::ranges::fill(sender_slopes, 0.0f);
  for (auto receiver = 0uz; receiver < layer.receiver_count; ++receiver) {
    const auto slope_per_sum =
        receiver_slopes[receiver] * steepness(receivers[receiver]);
    auto *weights = &layer.weights[receiver * layer.sender_count];
    if (!sender_slopes.empty()) {
      for (auto sender = 0uz; sender < layer.sender_count; ++sender) {
        sender_slopes[sender] += slope_per_sum * weights[sender];
      }
    }
    const auto step = slope_per_sum * learning_rate;
    for (auto sender = 0uz; sender < layer.sender_count; ++sender) {
      weights[sender] -= step * senders[sender];
    }
    layer.biases[receiver] -= step;
  }
}

static void pass_slopes_through_calculator(const Network &network,
                                           const Example &example,
                                           const TrainingSettings &settings,
                                           CalculatorRules &rules, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto ordinary_count = network.ordinary_count_beside_calculator();
  const auto layer = network.calculator->layer + 1;
  const auto neurons = std::span<const Scalar>(pass.neurons[layer]);
  const auto seen_slopes = std::span<const Scalar>(pass.slopes_from_next_layer);
  const auto slopes = std::span<Scalar>(pass.slopes[layer]);

  std::ranges::copy(seen_slopes.first(ordinary_count), slopes.begin());

  const auto input_slopes = slopes.subspan(ordinary_count);
  const auto output_slopes =
      seen_slopes.subspan(network.output_position_for_next_layer());
  const auto step = CalculatorStep{
      .input_neurons = neurons.subspan(ordinary_count),
      .inputs = pass.calculator_inputs,
      .true_inputs = true_inputs(calculator, example),
      .output_slopes = output_slopes,
      .measured_loss_changes = pass.measured_loss_changes,
  };
  rules.slopes_of_inputs(settings.rule, step, input_slopes);
  if (settings.command_rule != settings.rule) {
    rules.slopes_of_inputs(settings.command_rule, step,
                           pass.command_rule_slopes);
    for (auto index = calculator.output_bits(); index < input_slopes.size();
         ++index) {
      input_slopes[index] = pass.command_rule_slopes[index];
    }
  }
  for (auto index = 0uz; index < input_slopes.size(); ++index) {
    input_slopes[index] *= settings.calculator_scale;
    if (index >= calculator.output_bits()) {
      input_slopes[index] *= settings.command_scale;
    }
    if (network.calculator->inputs_visible &&
        network.calculator->visible_inputs_learn) {
      input_slopes[index] += seen_slopes[ordinary_count + index];
    }
  }
  if (pass.neurons_passed && settings.rule != Rule::FROZEN) {
    for (auto index = 0uz; index < calculator.output_bits(); ++index) {
      input_slopes[index] += output_slopes[index];
    }
  }
}

void backward_pass(Network &network, const Task &task, const Example &example,
                   const TrainingSettings &settings, CalculatorRules &rules,
                   Pass &pass) {
  const auto target = task.true_result(example);
  for (auto index = 0uz; index < pass.neurons.back().size(); ++index) {
    pass.slopes.back()[index] =
        pass.neurons.back()[index] - bit_as_scalar(target, index);
  }
  const auto is_trial = [](Rule rule) {
    return rule == Rule::TRIAL_STRENGTH || rule == Rule::TRIAL_DIRECTION;
  };
  if (network.calculator &&
      (is_trial(settings.rule) || is_trial(settings.command_rule))) {
    const auto first_input = is_trial(settings.rule)
                                 ? 0uz
                                 : network.calculator->calculator.output_bits();
    measure_loss_changes(network, target, first_input, pass);
  }

  for (auto index = network.layers.size(); index-- > 0;) {
    const auto reads_calculator =
        index > 0 && network.has_calculator_after(index - 1);
    auto sender_slopes = std::span<Scalar>{};
    if (reads_calculator) {
      sender_slopes = pass.slopes_from_next_layer;
    } else if (index > 0) {
      sender_slopes = pass.slopes[index];
    }
    learn_layer(network.layers[index],
                reads_calculator ? pass.seen_by_next_layer
                                 : pass.neurons[index],
                pass.neurons[index + 1], pass.slopes[index + 1], sender_slopes,
                settings.learning_rate);
    if (reads_calculator) {
      pass_slopes_through_calculator(network, example, settings, rules, pass);
    }
  }
}

} // namespace experiment
