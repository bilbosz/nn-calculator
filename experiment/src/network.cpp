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
    if (calculator && calculator->inputs_visible &&
        index == calculator->layer + 1) {
      layer.sender_count += calculator->calculator.output_bits();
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
  auto first_carrier = product_position_for_next_layer();
  for (auto index = calculator->layer + 1; index < layers.size(); ++index) {
    auto &layer = layers[index];
    for (auto bit = 0uz; bit < calculator->calculator.output_bits(); ++bit) {
      layer.weights[bit * layer.sender_count + first_carrier + bit] = weight;
      layer.biases[bit] = -0.5f * weight;
    }
    first_carrier = 0;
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

static void run_calculator(const Network &network, const Example &example,
                           CalculatorInput calculator_input, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto ordinary_count = network.ordinary_count_beside_calculator();
  const auto &neurons = pass.neurons[network.calculator->layer + 1];

  pass.operand_bits = 0;
  if (calculator_input.true_operands) {
    pass.operand_bits = calculator.pack(example.a, example.b);
  } else {
    auto chance = std::uniform_real_distribution<Scalar>(0.0f, 1.0f);
    for (auto index = 0uz; index < calculator.input_bits(); ++index) {
      const auto threshold = calculator_input.sampling_rng
                                 ? chance(*calculator_input.sampling_rng)
                                 : NEURON_THRESHOLD;
      if (neurons[ordinary_count + index] >= threshold) {
        pass.operand_bits |= Bits{1} << index;
      }
    }
  }
  pass.product = calculator.run(pass.operand_bits);

  const auto product_position = network.product_position_for_next_layer();
  std::ranges::copy(neurons, pass.seen_by_next_layer.begin());
  for (auto index = 0uz; index < calculator.output_bits(); ++index) {
    pass.seen_by_next_layer[product_position + index] =
        bit_as_scalar(pass.product, index);
  }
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

static Scalar loss_with_product(const Network &network, Bits product,
                                Bits target, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto product_position = network.product_position_for_next_layer();
  for (auto index = 0uz; index < calculator.output_bits(); ++index) {
    pass.trial_seen_by_next_layer[product_position + index] =
        bit_as_scalar(product, index);
  }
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
                                 Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto loss = loss_of(pass.neurons.back(), target);
  std::ranges::copy(pass.seen_by_next_layer,
                    pass.trial_seen_by_next_layer.begin());
  for (auto index = 0uz; index < calculator.input_bits(); ++index) {
    const auto flipped = pass.operand_bits ^ (Bits{1} << index);
    const auto product = calculator.run(flipped);
    pass.measured_loss_changes[index] =
        product == pass.product
            ? 0.0f
            : loss_with_product(network, product, target, pass) - loss;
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
                                           OperandRules &rules, Pass &pass) {
  const auto &calculator = network.calculator->calculator;
  const auto ordinary_count = network.ordinary_count_beside_calculator();
  const auto layer = network.calculator->layer + 1;
  const auto neurons = std::span<const Scalar>(pass.neurons[layer]);
  const auto seen_slopes = std::span<const Scalar>(pass.slopes_from_next_layer);
  const auto slopes = std::span<Scalar>(pass.slopes[layer]);

  std::ranges::copy(seen_slopes.first(ordinary_count), slopes.begin());

  const auto operand_slopes = slopes.subspan(ordinary_count);
  rules.slopes_of_operands(
      settings.rule,
      {
          .operand_neurons = neurons.subspan(ordinary_count),
          .operand_bits = pass.operand_bits,
          .true_operand_bits = calculator.pack(example.a, example.b),
          .product_slopes =
              seen_slopes.subspan(network.product_position_for_next_layer()),
          .measured_loss_changes = pass.measured_loss_changes,
      },
      operand_slopes);
  for (auto index = 0uz; index < operand_slopes.size(); ++index) {
    operand_slopes[index] *= settings.calculator_scale;
    if (network.calculator->inputs_visible &&
        network.calculator->visible_inputs_learn) {
      operand_slopes[index] += seen_slopes[ordinary_count + index];
    }
  }
}

void backward_pass(Network &network, const Task &task, const Example &example,
                   const TrainingSettings &settings, OperandRules &rules,
                   Pass &pass) {
  const auto target = task.true_result(example);
  for (auto index = 0uz; index < pass.neurons.back().size(); ++index) {
    pass.slopes.back()[index] =
        pass.neurons.back()[index] - bit_as_scalar(target, index);
  }
  if (network.calculator && (settings.rule == Rule::TRIAL_STRENGTH ||
                             settings.rule == Rule::TRIAL_DIRECTION)) {
    measure_loss_changes(network, target, pass);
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
