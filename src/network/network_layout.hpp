#pragma once

#include "task/task.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdlib>
#include <functional>
#include <numeric>
#include <ranges>
#include <span>
#include <type_traits>
#include <utility>

namespace nn {

using Scalar = float;
using SpanIndex = std::pair<std::size_t, std::size_t>;

template <std::size_t N> struct Layout {
  static constexpr std::size_t SIZE = N;
  std::size_t count;
  std::array<std::size_t, N> layer_sizes;
  std::array<SpanIndex, N> layer_span_offsets;
};

template <std::size_t N>
constexpr Layout<N> make_layout(const std::array<std::size_t, N> &layer_sizes) {
  static_assert(N > 0uz);
  const auto count = std::ranges::fold_left(layer_sizes, 0uz, std::plus{});
  auto start_offsets = std::array<std::size_t, N>{};
  auto end_offsets = std::array<std::size_t, N>{};
  std::exclusive_scan(layer_sizes.cbegin(), layer_sizes.cend(),
                      start_offsets.begin(), 0uz);
  std::inclusive_scan(layer_sizes.cbegin(), layer_sizes.cend(),
                      end_offsets.begin());
  auto layer_span_offsets = std::array<SpanIndex, N>{};
  std::ranges::copy(std::views::zip(start_offsets, end_offsets),
                    layer_span_offsets.begin());
  if (layer_span_offsets.front().first != 0uz) {
    std::abort();
  }
  if (layer_span_offsets.back().second != count) {
    std::abort();
  }
  if (!std::ranges::equal(layer_span_offsets, layer_sizes, {},
                          [](SpanIndex layer) {
                            return layer.second - layer.first;
                          })) {
    std::abort();
  }
  return Layout<N>{
      .count = count,
      .layer_sizes = layer_sizes,
      .layer_span_offsets = layer_span_offsets,
  };
}

template <Layout LAYOUT> struct Layered;
template <typename T> inline constexpr bool IS_LAYERED = false;
template <Layout LAYOUT>
inline constexpr bool IS_LAYERED<Layered<LAYOUT>> = true;
template <typename T>
concept AnyLayered = IS_LAYERED<std::remove_cvref_t<T>>;
template <AnyLayered ANY_LAYERED>
using LayerSpan = std::span<
    std::conditional_t<std::is_const_v<std::remove_reference_t<ANY_LAYERED>>,
                       const Scalar, Scalar>>;
template <AnyLayered ANY_LAYERED>
using Layers = std::array<LayerSpan<ANY_LAYERED>,
                          std::remove_cvref_t<ANY_LAYERED>::LAYER_COUNT>;
template <Layout LAYOUT> struct Layered {
  static constexpr std::size_t LAYER_COUNT = LAYOUT.SIZE;

  std::array<Scalar, LAYOUT.count> values;

  template <typename Self> Layers<Self> create_layers(this Self &self) {
    auto layers = Layers<Self>{};
    std::ranges::copy(
        LAYOUT.layer_span_offsets |
            std::views::transform([&self](const SpanIndex indices) {
              return std::span{self.values.begin() + indices.first,
                               self.values.begin() + indices.second};
            }),
        layers.begin());
    return layers;
  }
};

inline constexpr std::array NEURON_LAYER_SIZES{18uz, 64uz, 64uz, 16uz};
static_assert(NEURON_LAYER_SIZES.front() == INPUT_BITS);
static_assert(NEURON_LAYER_SIZES.back() == OUTPUT_BITS);
inline constexpr Layout NEURONS_LAYOUT = make_layout(NEURON_LAYER_SIZES);
static_assert(NEURONS_LAYOUT.count == 162uz);
using Neurons = Layered<NEURONS_LAYOUT>;

using BiasSizes = std::array<std::size_t, NEURONS_LAYOUT.SIZE - 1uz>;
constexpr BiasSizes get_bias_sizes() {
  auto result = BiasSizes{};
  std::ranges::copy(NEURON_LAYER_SIZES | std::views::drop(1), result.begin());
  return result;
}
inline constexpr BiasSizes BIAS_SIZES = get_bias_sizes();
inline constexpr Layout BIASES_LAYOUT = make_layout(BIAS_SIZES);
static_assert(BIASES_LAYOUT.count == 144uz);
using Biases = Layered<BIASES_LAYOUT>;

using WeightSizes = std::array<std::size_t, NEURONS_LAYOUT.SIZE - 1uz>;
constexpr WeightSizes get_weight_sizes() {
  auto result = WeightSizes{};
  auto weight_sizes_view =
      NEURON_LAYER_SIZES |
      std::ranges::views::pairwise_transform(std::multiplies{});
  std::ranges::copy(weight_sizes_view, result.begin());
  return result;
}
inline constexpr WeightSizes WEIGHT_SIZES = get_weight_sizes();
inline constexpr Layout WEIGHTS_LAYOUT = make_layout(WEIGHT_SIZES);
static_assert(WEIGHTS_LAYOUT.count == 6'272uz);
using Weights = Layered<WEIGHTS_LAYOUT>;

using SlopeSizes = std::array<std::size_t, NEURONS_LAYOUT.SIZE - 1uz>;
constexpr SlopeSizes get_slope_sizes() {
  auto result = SlopeSizes{};
  std::ranges::copy(NEURON_LAYER_SIZES | std::views::drop(1), result.begin());
  return result;
}
inline constexpr SlopeSizes SLOPE_SIZES = get_slope_sizes();
inline constexpr Layout SLOPE_LAYOUT = make_layout(SLOPE_SIZES);
static_assert(SLOPE_LAYOUT.count == 144uz);
using Slopes = Layered<SLOPE_LAYOUT>;

} // namespace nn
