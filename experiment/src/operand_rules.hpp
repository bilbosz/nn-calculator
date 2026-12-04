#pragma once

#include "calculator.hpp"
#include "multiplier_circuit.hpp"
#include "task.hpp"

#include <cstdint>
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
  std::span<const Scalar> operand_neurons;
  Bits operand_bits = 0;
  Bits true_operand_bits = 0;
  std::span<const Scalar> product_slopes;
  std::span<const Scalar> measured_loss_changes;
};

class OperandRules {
public:
  explicit OperandRules(Calculator calculator);

  void slopes_of_operands(Rule rule, const CalculatorStep &step,
                          std::span<Scalar> operand_slopes);

  Scalar loss_change_when_flipped(const CalculatorStep &step,
                                  std::size_t operand_index) const;
  Bits best_combination(const CalculatorStep &step, bool use_strength);

private:
  void aim_at(const CalculatorStep &step, Bits target_bits,
              std::span<Scalar> operand_slopes) const;
  void slopes_from_loss_changes(const CalculatorStep &step,
                                std::span<const Scalar> loss_changes,
                                bool use_strength,
                                std::span<Scalar> operand_slopes) const;

  Calculator _calculator;
  MultiplierCircuit _circuit;
  std::vector<Scalar> _low_half_cost;
  std::vector<Scalar> _high_half_cost;
  std::vector<Scalar> _estimated_loss_changes;
};

} // namespace experiment
