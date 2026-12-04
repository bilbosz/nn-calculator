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
  std::vector<CalculatorPlacement> calculators;

  static Network create(std::span<const std::size_t> neuron_counts,
                        std::vector<CalculatorPlacement> calculators,
                        std::uint32_t seed);

  std::optional<std::size_t> calculator_after(std::size_t layer) const {
    for (auto which = 0uz; which < calculators.size(); ++which) {
      if (calculators[which].layer == layer) {
        return which;
      }
    }
    return std::nullopt;
  }
  std::optional<std::size_t> calculator_read_by(std::size_t layer) const {
    return layer == 0 ? std::nullopt : calculator_after(layer - 1);
  }
  std::size_t ordinary_count_beside_calculator(std::size_t which) const {
    const auto &placement = calculators[which];
    return layers[placement.layer].receiver_count -
           placement.calculator.input_bits();
  }
  std::size_t output_position_for_next_layer(std::size_t which) const {
    const auto &placement = calculators[which];
    return placement.inputs_visible ? layers[placement.layer].receiver_count
                                    : ordinary_count_beside_calculator(which);
  }

  void wire_calculator_to_answer(Scalar weight);
  void wire_calculators_together(Scalar weight);
  void start_at_command(Command command, Scalar bias);
  void start_adders_at_zero(Scalar bias);
};

struct CalculatorState {
  std::vector<Scalar> seen_by_next_layer;
  std::vector<Scalar> slopes_from_next_layer;
  std::vector<Scalar> trial_seen_by_next_layer;
  std::vector<Scalar> measured_loss_changes;
  std::vector<Scalar> command_rule_slopes;
  Bits inputs = 0;
  Bits output = 0;
  bool neurons_passed = false;
};

struct Pass {
  std::vector<std::vector<Scalar>> neurons;
  std::vector<std::vector<Scalar>> slopes;
  std::vector<std::vector<Scalar>> trial_neurons;
  std::vector<CalculatorState> calculators;

  explicit Pass(const Network &network);
};

struct TrainingSettings {
  Scalar learning_rate = 0.1f;
  Rule rule = Rule::PLAIN;
  Rule command_rule = Rule::PLAIN;
  Scalar calculator_scale = 1.0f;
  Scalar command_scale = 1.0f;
  std::optional<std::size_t> helper_only_for;
  Rule rule_beside_helper = Rule::PLAIN;
};

struct CalculatorInput {
  bool true_operands = false;
  std::mt19937 *sampling_rng = nullptr;
};

Bits true_inputs(const Task &task, const Calculator &calculator,
                 const Example &example);

void forward_pass(const Network &network, const Task &task,
                  const Example &example, CalculatorInput calculator_input,
                  Pass &pass);

void backward_pass(Network &network, const Task &task, const Example &example,
                   const TrainingSettings &settings,
                   std::span<CalculatorRules> rules, Pass &pass);

} // namespace experiment
