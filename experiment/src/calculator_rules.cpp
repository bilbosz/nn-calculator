#include "calculator_rules.hpp"

#include <algorithm>
#include <bit>
#include <cstddef>
#include <span>

namespace experiment {

static Scalar loss_change(Bits output_before, Bits output_after,
                          std::span<const Scalar> output_slopes) {
  auto change = 0.0f;
  for (auto changed = output_before ^ output_after; changed != 0;
       changed &= changed - 1) {
    const auto index = static_cast<std::size_t>(std::countr_zero(changed));
    const auto bit_change = bit_as_scalar(output_after, index) -
                            bit_as_scalar(output_before, index);
    change += bit_change * output_slopes[index];
  }
  return change;
}

static Scalar direction_of(Scalar slope) {
  return static_cast<Scalar>(slope > 0.0f) - static_cast<Scalar>(slope < 0.0f);
}

CalculatorRules::CalculatorRules(Calculator calculator)
    : _calculator(calculator) {
  if (calculator.kind == CalculatorKind::MULTIPLIER) {
    _circuit.emplace(calculator.operand_bits);
    _low_half_cost.resize(std::size_t{1} << calculator.operand_bits);
    _high_half_cost.resize(std::size_t{1} << calculator.operand_bits);
  }
}

Scalar CalculatorRules::shown_output(const CalculatorStep &step, Bits inputs,
                                     std::size_t output_index) const {
  return _calculator.passes_neurons(inputs)
             ? step.input_neurons[output_index]
             : bit_as_scalar(_calculator.run(inputs), output_index);
}

Scalar
CalculatorRules::loss_change_when_flipped(const CalculatorStep &step,
                                          std::size_t input_index) const {
  const auto flipped = step.inputs ^ (Bits{1} << input_index);
  const auto passes_before = _calculator.passes_neurons(step.inputs);
  const auto passes_after = _calculator.passes_neurons(flipped);
  if (!passes_before && !passes_after) {
    return loss_change(_calculator.run(step.inputs), _calculator.run(flipped),
                       step.output_slopes);
  }
  if (passes_before && passes_after) {
    return 0.0f;
  }

  auto change = 0.0f;
  for (auto index = 0uz; index < _calculator.output_bits(); ++index) {
    change += (shown_output(step, flipped, index) -
               shown_output(step, step.inputs, index)) *
              step.output_slopes[index];
  }
  return change;
}

void CalculatorRules::aim_at(const CalculatorStep &step, Bits target_bits,
                             std::span<Scalar> input_slopes) const {
  for (auto index = 0uz; index < input_slopes.size(); ++index) {
    input_slopes[index] =
        step.input_neurons[index] - bit_as_scalar(target_bits, index);
  }
}

void CalculatorRules::slopes_from_loss_changes(
    const CalculatorStep &step, std::span<const Scalar> loss_changes,
    bool use_strength, std::span<Scalar> input_slopes) const {
  if (use_strength) {
    for (auto index = 0uz; index < input_slopes.size(); ++index) {
      const auto bit_change = 1.0f - 2.0f * bit_as_scalar(step.inputs, index);
      input_slopes[index] = loss_changes[index] / bit_change;
    }
    return;
  }

  auto target_bits = step.inputs;
  for (auto index = 0uz; index < input_slopes.size(); ++index) {
    if (loss_changes[index] < 0.0f) {
      target_bits ^= Bits{1} << index;
    }
  }
  aim_at(step, target_bits, input_slopes);
}

Bits CalculatorRules::best_combination(const CalculatorStep &step,
                                       bool use_strength) {
  const auto half_bits = _calculator.operand_bits;
  const auto half_values = Bits{1} << half_bits;
  const auto half_mask = half_values - 1;

  for (auto value = Bits{0}; value < half_values; ++value) {
    auto low = 0.0f;
    auto high = 0.0f;
    for (auto bit = 0uz; bit < half_bits; ++bit) {
      const auto low_slope = step.output_slopes[bit];
      const auto high_slope = step.output_slopes[half_bits + bit];
      low += bit_as_scalar(value, bit) *
             (use_strength ? low_slope : direction_of(low_slope));
      high += bit_as_scalar(value, bit) *
              (use_strength ? high_slope : direction_of(high_slope));
    }
    _low_half_cost[value] = low;
    _high_half_cost[value] = high;
  }

  const auto cost_of = [&](Bits product) {
    return _low_half_cost[product & half_mask] +
           _high_half_cost[product >> half_bits];
  };

  auto best = step.inputs;
  auto best_cost = cost_of(_calculator.run(best));
  auto best_distance = 0;
  for (auto second = Bits{0}; second < half_values; ++second) {
    for (auto first = Bits{0}; first < half_values; ++first) {
      const auto cost = cost_of(first * second);
      if (cost > best_cost) {
        continue;
      }
      const auto candidate = _calculator.pack(first, second);
      const auto distance = std::popcount(candidate ^ step.inputs);
      if (cost < best_cost || distance < best_distance) {
        best = candidate;
        best_cost = cost;
        best_distance = distance;
      }
    }
  }
  return best;
}

void CalculatorRules::slopes_of_inputs(Rule rule, const CalculatorStep &step,
                                       std::span<Scalar> input_slopes) {
  switch (rule) {
  case Rule::PLAIN:
  case Rule::FROZEN:
  case Rule::ORACLE:
    std::ranges::fill(input_slopes, 0.0f);
    break;

  case Rule::HELPER:
    aim_at(step, step.true_inputs, input_slopes);
    break;

  case Rule::FLIP_STRENGTH:
  case Rule::FLIP_DIRECTION:
    _estimated_loss_changes.resize(input_slopes.size());
    for (auto index = 0uz; index < input_slopes.size(); ++index) {
      _estimated_loss_changes[index] = loss_change_when_flipped(step, index);
    }
    slopes_from_loss_changes(step, _estimated_loss_changes,
                             rule == Rule::FLIP_STRENGTH, input_slopes);
    break;

  case Rule::TRIAL_STRENGTH:
  case Rule::TRIAL_DIRECTION:
    slopes_from_loss_changes(step, step.measured_loss_changes,
                             rule == Rule::TRIAL_STRENGTH, input_slopes);
    break;

  case Rule::BEST_STRENGTH:
    aim_at(step, best_combination(step, true), input_slopes);
    break;

  case Rule::BEST_DIRECTION:
    aim_at(step, best_combination(step, false), input_slopes);
    break;

  case Rule::GATES:
    _circuit->run(step.inputs);
    _circuit->slopes_of_inputs(step.output_slopes, input_slopes);
    break;
  }
}

} // namespace experiment
