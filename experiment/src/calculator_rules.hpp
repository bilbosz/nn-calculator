#pragma once

#include "calculator.hpp"
#include "multiplier_circuit.hpp"
#include "task.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace experiment {

enum class Rule : std::uint8_t {
  PLAIN,
  FROZEN,
  ORACLE,
  HELPER,
  FLIP_STRENGTH,
  FLIP_DIRECTION,
  TRIAL_STRENGTH,
  TRIAL_DIRECTION,
  BEST_STRENGTH,
  BEST_DIRECTION,
  GATES,
};

struct CalculatorStep {
  std::span<const Scalar> input_neurons;
  Bits inputs = 0;
  Bits true_inputs = 0;
  std::span<const Scalar> output_slopes;
  std::span<const Scalar> measured_loss_changes;
};

class CalculatorRules {
public:
  explicit CalculatorRules(Calculator calculator);

  void slopes_of_inputs(Rule rule, const CalculatorStep &step,
                        std::span<Scalar> input_slopes);

  Scalar loss_change_when_flipped(const CalculatorStep &step,
                                  std::size_t input_index) const;
  Bits best_combination(const CalculatorStep &step, bool use_strength);

private:
  Scalar shown_output(const CalculatorStep &step, Bits inputs,
                      std::size_t output_index) const;
  void aim_at(const CalculatorStep &step, Bits target_bits,
              std::span<Scalar> input_slopes) const;
  void slopes_from_loss_changes(const CalculatorStep &step,
                                std::span<const Scalar> loss_changes,
                                bool use_strength,
                                std::span<Scalar> input_slopes) const;

  Calculator _calculator;
  std::optional<MultiplierCircuit> _circuit;
  std::vector<Scalar> _low_half_cost;
  std::vector<Scalar> _high_half_cost;
  std::vector<Scalar> _estimated_loss_changes;
};

} // namespace experiment
