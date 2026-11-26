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
#include <numeric>
#include <ranges>
#include <utility>

namespace nn {

using Scalar = float;
using SpanIndex = std::pair<std::size_t, std::size_t>;
inline constexpr std::array LAYER_SIZES{18uz, 64uz, 64uz, 16uz};
static_assert(LAYER_SIZES[0] == INPUT_BITS);

constexpr std::size_t get_neuron_count() {
  return std::ranges::fold_left(LAYER_SIZES, 0uz, std::plus{});
}
static_assert(get_neuron_count() == 162uz);
using Neurons = std::array<Scalar, get_neuron_count()>;

using NeuronSpanIndices = std::array<SpanIndex, LAYER_SIZES.size()>;
constexpr NeuronSpanIndices get_neuron_layer_offsets() {
  auto start_offsets = std::array<std::size_t, LAYER_SIZES.size()>{};
  auto end_offsets = std::array<std::size_t, LAYER_SIZES.size()>{};
  std::exclusive_scan(LAYER_SIZES.cbegin(), LAYER_SIZES.cend(),
                      start_offsets.begin(), 0uz);
  std::inclusive_scan(LAYER_SIZES.cbegin(), LAYER_SIZES.cend(),
                      end_offsets.begin());
  auto result = NeuronSpanIndices{};
  std::ranges::copy(std::views::zip(start_offsets, end_offsets),
                    result.begin());
  return result;
}
inline constexpr NeuronSpanIndices NEURON_LAYER_OFFSETS =
    get_neuron_layer_offsets();
static_assert(NEURON_LAYER_OFFSETS.front().first == 0uz);
static_assert(NEURON_LAYER_OFFSETS.back().second == get_neuron_count());
static_assert(std::ranges::equal(NEURON_LAYER_OFFSETS, LAYER_SIZES, {},
                                 [](SpanIndex layer) {
                                   return layer.second - layer.first;
                                 }));

constexpr std::size_t get_biases_count() {
  return std::ranges::fold_left(LAYER_SIZES | std::ranges::views::drop(1), 0uz,
                                std::plus{});
}
static_assert(get_biases_count() == 144uz);
using Biases = std::array<Scalar, get_biases_count()>;

constexpr std::size_t get_weights_count() {
  return std::ranges::fold_left(
      LAYER_SIZES | std::ranges::views::pairwise_transform(std::multiplies{}),
      0uz, std::plus{});
}
static_assert(get_weights_count() == 6'272uz);
using Weights = std::array<Scalar, get_weights_count()>;

class Network {
  Biases _biases;
  Weights _weights;
  Network() = default;

public:
  [[nodiscard]] static Network create(std::uint32_t seed);
  [[nodiscard]] static std::expected<Network, LoadError>
  load(const std::filesystem::path &path);
  [[nodiscard]] std::expected<void, SaveError>
  save(const std::filesystem::path &path) const;
  [[nodiscard]] Output infer(const Input &input) const;
};

} // namespace nn
