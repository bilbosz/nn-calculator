#pragma once

#include "task.hpp"

#include <cstddef>

namespace experiment {

struct Calculator {
  std::size_t operand_bits = 8;

  constexpr std::size_t input_bits() const {
    return 2 * operand_bits;
  }
  constexpr std::size_t output_bits() const {
    return 2 * operand_bits;
  }
  constexpr Bits operand_mask() const {
    return (Bits{1} << operand_bits) - 1;
  }
  constexpr Bits pack(Bits first, Bits second) const {
    return first | (second << operand_bits);
  }
  constexpr Bits first(Bits inputs) const {
    return inputs & operand_mask();
  }
  constexpr Bits second(Bits inputs) const {
    return (inputs >> operand_bits) & operand_mask();
  }
  constexpr Bits run(Bits inputs) const {
    return first(inputs) * second(inputs);
  }
};

static_assert(Calculator{8}.run(Calculator{8}.pack(255, 255)) == 65025);
static_assert(Calculator{4}.run(Calculator{4}.pack(5, 3)) == 15);

} // namespace experiment
