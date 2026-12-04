#pragma once

#include "calculator.hpp"
#include "calculator_rules.hpp"
#include "task.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <span>
#include <vector>

namespace experiment {

struct DenseLayer {
  std::size_t sender_count = 0;
  std::size_t receiver_count = 0;
  std::vector<Scalar> weights;
  std::vector<Scalar> biases;
};

struct CalculatorPlacement {
  std::size_t layer = 0;
  Calculator calculator;
  bool inputs_visible = false;
  bool visible_inputs_learn = true;
};

struct Network {
  std::vector<DenseLayer> layers;
  std::optional<CalculatorPlacement> calculator;

  static Network create(std::span<const std::size_t> neuron_counts,
                        std::optional<CalculatorPlacement> calculator,
                        std::uint32_t seed);

  bool has_calculator_after(std::size_t layer) const {
    return calculator && calculator->layer == layer;
  }
  void wire_calculator_to_answer(Scalar weight);
  void start_at_command(Command command, Scalar bias);
  std::size_t ordinary_count_beside_calculator() const {
    return layers[calculator->layer].receiver_count -
           calculator->calculator.input_bits();
  }
  std::size_t output_position_for_next_layer() const {
    return calculator->inputs_visible ? layers[calculator->layer].receiver_count
                                      : ordinary_count_beside_calculator();
  }
};

struct Pass {
  std::vector<std::vector<Scalar>> neurons;
  std::vector<std::vector<Scalar>> slopes;
  std::vector<Scalar> seen_by_next_layer;
  std::vector<Scalar> slopes_from_next_layer;
  std::vector<Scalar> trial_seen_by_next_layer;
  std::vector<std::vector<Scalar>> trial_neurons;
  std::vector<Scalar> measured_loss_changes;
  std::vector<Scalar> command_rule_slopes;
  Bits calculator_inputs = 0;
  Bits calculator_output = 0;
  bool neurons_passed = false;

  explicit Pass(const Network &network);
};

struct TrainingSettings {
  Scalar learning_rate = 0.1f;
  Rule rule = Rule::PLAIN;
  Rule command_rule = Rule::PLAIN;
  Scalar calculator_scale = 1.0f;
  Scalar command_scale = 1.0f;
};

struct CalculatorInput {
  bool true_operands = false;
  std::mt19937 *sampling_rng = nullptr;
};

void forward_pass(const Network &network, const Task &task,
                  const Example &example, CalculatorInput calculator_input,
                  Pass &pass);

void backward_pass(Network &network, const Task &task, const Example &example,
                   const TrainingSettings &settings, CalculatorRules &rules,
                   Pass &pass);

} // namespace experiment
