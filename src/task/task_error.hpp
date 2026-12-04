#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <variant>

namespace nn {

struct EmptyLineError {};

struct InvalidOperandError {
  std::size_t column;
  std::string text;
};

struct UnexpectedEndError {
  std::size_t column;
  std::string what;
};

struct MissingSpaceError {
  std::size_t column;
  char found;
};

struct UnknownOperatorError {
  std::size_t column;
  char found;
};

struct TrailingTextError {
  std::size_t column;
  std::string text;
};

using InputParsingError =
    std::variant<EmptyLineError, InvalidOperandError, UnexpectedEndError,
                 MissingSpaceError, UnknownOperatorError, TrailingTextError>;

std::string to_string(const EmptyLineError &error);
std::string to_string(const InvalidOperandError &error);
std::string to_string(const UnexpectedEndError &error);
std::string to_string(const MissingSpaceError &error);
std::string to_string(const UnknownOperatorError &error);
std::string to_string(const TrailingTextError &error);

std::optional<std::size_t> get_column(const InputParsingError &error);

} // namespace nn
