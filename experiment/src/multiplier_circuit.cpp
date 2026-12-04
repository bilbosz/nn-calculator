#include "multiplier_circuit.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace experiment {

MultiplierCircuit::MultiplierCircuit(std::size_t operand_bits)
    : _operand_bits(operand_bits) {
  _gates.resize(input_bits());
  auto sum = std::vector<Wire>(output_bits());

  for (auto second_bit = 0uz; second_bit < _operand_bits; ++second_bit) {
    auto carry = Wire{};
    for (auto position = second_bit; position < output_bits(); ++position) {
      auto row = Wire{};
      const auto first_bit = position - second_bit;
      if (first_bit < _operand_bits) {
        row = add_gate(GateKind::AND, first_bit, _operand_bits + second_bit);
      }
      sum[position] = add_wires(sum[position], row, carry, carry);
    }
  }

  _outputs = std::move(sum);
  _values.resize(_gates.size());
  _slopes.resize(_gates.size());
}

std::size_t MultiplierCircuit::add_gate(GateKind kind, std::size_t left,
                                        std::size_t right) {
  _gates.push_back({kind, left, right});
  return _gates.size() - 1;
}

MultiplierCircuit::Wire MultiplierCircuit::add_wires(Wire first, Wire second,
                                                     Wire third, Wire &carry) {
  auto wires = std::array<std::size_t, 3>{};
  auto count = 0uz;
  for (const auto wire : {first, second, third}) {
    if (wire) {
      wires[count++] = *wire;
    }
  }

  switch (count) {
  case 0:
    carry = std::nullopt;
    return std::nullopt;
  case 1:
    carry = std::nullopt;
    return wires[0];
  case 2:
    carry = add_gate(GateKind::AND, wires[0], wires[1]);
    return add_gate(GateKind::XOR, wires[0], wires[1]);
  default:
    const auto half_sum = add_gate(GateKind::XOR, wires[0], wires[1]);
    const auto half_carry = add_gate(GateKind::AND, wires[0], wires[1]);
    const auto passed_carry = add_gate(GateKind::AND, half_sum, wires[2]);
    carry = add_gate(GateKind::OR, half_carry, passed_carry);
    return add_gate(GateKind::XOR, half_sum, wires[2]);
  }
}

Bits MultiplierCircuit::run(Bits inputs) {
  for (auto index = 0uz; index < input_bits(); ++index) {
    _values[index] = bit_as_scalar(inputs, index);
  }
  for (auto index = input_bits(); index < _gates.size(); ++index) {
    const auto &gate = _gates[index];
    const auto left = _values[gate.left];
    const auto right = _values[gate.right];
    switch (gate.kind) {
    case GateKind::INPUT:
      break;
    case GateKind::AND:
      _values[index] = left * right;
      break;
    case GateKind::XOR:
      _values[index] = left + right - 2.0f * left * right;
      break;
    case GateKind::OR:
      _values[index] = left + right - left * right;
      break;
    }
  }

  auto product = Bits{0};
  for (auto index = 0uz; index < output_bits(); ++index) {
    if (_outputs[index] && _values[*_outputs[index]] >= 0.5f) {
      product |= Bits{1} << index;
    }
  }
  return product;
}

void MultiplierCircuit::slopes_of_inputs(std::span<const Scalar> output_slopes,
                                         std::span<Scalar> input_slopes) {
  std::ranges::fill(_slopes, 0.0f);
  for (auto index = 0uz; index < output_bits(); ++index) {
    if (_outputs[index]) {
      _slopes[*_outputs[index]] += output_slopes[index];
    }
  }

  for (auto index = _gates.size(); index-- > input_bits();) {
    const auto &gate = _gates[index];
    const auto slope = _slopes[index];
    const auto left = _values[gate.left];
    const auto right = _values[gate.right];
    switch (gate.kind) {
    case GateKind::INPUT:
      break;
    case GateKind::AND:
      _slopes[gate.left] += slope * right;
      _slopes[gate.right] += slope * left;
      break;
    case GateKind::XOR:
      _slopes[gate.left] += slope * (1.0f - 2.0f * right);
      _slopes[gate.right] += slope * (1.0f - 2.0f * left);
      break;
    case GateKind::OR:
      _slopes[gate.left] += slope * (1.0f - right);
      _slopes[gate.right] += slope * (1.0f - left);
      break;
    }
  }

  std::ranges::copy_n(_slopes.begin(),
                      static_cast<std::ptrdiff_t>(input_bits()),
                      input_slopes.begin());
}

} // namespace experiment
