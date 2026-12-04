#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <variant>

namespace nn {

// One struct per kind of failure, each holding the values that describe it.

struct CannotOpenError {
  std::filesystem::path path;
};

struct CannotWriteError {
  std::filesystem::path path;
};

// The file ended before `what` could be read completely.
struct CannotReadError {
  std::filesystem::path path;
  std::string what;
};

struct ScalarSizeMismatchError {
  std::filesystem::path path;
  std::size_t expected;
  std::size_t got;
};

struct LayerCountMismatchError {
  std::filesystem::path path;
  std::size_t expected;
  std::size_t got;
};

struct LayerSizeMismatchError {
  std::filesystem::path path;
  std::size_t layer;
  std::size_t expected;
  std::size_t got;
};

// The file continues after the last weight.
struct TrailingDataError {
  std::filesystem::path path;
};

using SaveError = std::variant<CannotOpenError, CannotWriteError>;
using LoadError = std::variant<CannotOpenError, CannotReadError,
                               ScalarSizeMismatchError, LayerCountMismatchError,
                               LayerSizeMismatchError, TrailingDataError>;

std::string to_string(const CannotOpenError &error);
std::string to_string(const CannotWriteError &error);
std::string to_string(const CannotReadError &error);
std::string to_string(const ScalarSizeMismatchError &error);
std::string to_string(const LayerCountMismatchError &error);
std::string to_string(const LayerSizeMismatchError &error);
std::string to_string(const TrailingDataError &error);

// The message of whichever kind of failure the variant holds.
template <typename... Errors>
std::string to_string(const std::variant<Errors...> &error) {
  return std::visit(
      [](const auto &kind) {
        return to_string(kind);
      },
      error);
}

} // namespace nn
