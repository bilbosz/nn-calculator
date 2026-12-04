#pragma once

#include "task.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace experiment {

enum class GateKind : std::uint8_t {
  INPUT,
  AND,
  XOR,
  OR,
};

struct Gate {
  GateKind kind = GateKind::INPUT;
  std::size_t left = 0;
  std::size_t right = 0;
};

class MultiplierCircuit {
public:
  explicit MultiplierCircuit(std::size_t operand_bits);

  std::size_t input_bits() const {
    return 2 * _operand_bits;
  }
  std::size_t output_bits() const {
    return 2 * _operand_bits;
  }
  std::size_t gate_count() const {
    return _gates.size() - input_bits();
  }

  Bits run(Bits inputs);
  void slopes_of_inputs(std::span<const Scalar> output_slopes,
                        std::span<Scalar> input_slopes);

private:
  using Wire = std::optional<std::size_t>;

  std::size_t add_gate(GateKind kind, std::size_t left, std::size_t right);
  Wire add_wires(Wire first, Wire second, Wire third, Wire &carry);

  std::size_t _operand_bits;
  std::vector<Gate> _gates;
  std::vector<Wire> _outputs;
  std::vector<Scalar> _values;
  std::vector<Scalar> _slopes;
};

} // namespace experiment
