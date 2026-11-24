#pragma once

#include "network_error.hpp"
#include "task.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <ranges>

namespace nn {

using Scalar = float;
inline constexpr std::array LAYER_SIZES{18uz, 64uz, 64uz, 16uz};

constexpr std::size_t get_biases_count() {
  return std::ranges::fold_left(LAYER_SIZES | std::ranges::views::drop(1), 0uz,
                                std::plus{});
}
static_assert(get_biases_count() == 144uz);

constexpr std::size_t get_weights_count() {
  return std::ranges::fold_left(
      LAYER_SIZES | std::ranges::views::pairwise_transform(std::multiplies{}),
      0uz, std::plus{});
}
static_assert(get_weights_count() == 6'272uz);

class Network {
  std::array<Scalar, get_biases_count()> _biases;
  std::array<Scalar, get_weights_count()> _weights;
  Network() = default;

public:
  [[nodiscard]] static Network create(std::uint32_t seed);
  [[nodiscard]] static std::expected<Network, LoadError>
  load(const std::filesystem::path &path);
  [[nodiscard]] std::expected<void, SaveError>
  save(const std::filesystem::path &path) const;
  [[nodiscard]] Output infer(Input input) const;
};

} // namespace nn
