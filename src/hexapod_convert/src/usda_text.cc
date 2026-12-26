/**
 * @file usda_text.cc
 * @brief The text form of a USD layer: numbers, strings, names and nested prims.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/usda_text.h"

#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <stdexcept>
#include <system_error>

namespace hexapod::convert::usda {

namespace {

constexpr std::string_view kStep{"    "};

/** @brief Below this a value is rounding noise of a rotation, and is written as zero. */
constexpr double kNoise{1e-12};

/** @brief Room for the longest shortest-round-trip `double`, sign and exponent included. */
constexpr std::size_t kDigits{32};

template <typename Number>
std::string Shortest(Number t_value) {
  if (std::abs(t_value) < static_cast<Number>(kNoise)) {
    return "0";
  }
  std::array<char, kDigits> buffer{};
  const auto [end, error] = std::to_chars(buffer.data(), buffer.data() + buffer.size(), t_value);
  if (error != std::errc{}) {
    throw std::logic_error("a number does not fit the buffer it is written in");
  }
  return {buffer.data(), end};
}

bool IsLetter(char t_byte) { return (t_byte >= 'a' && t_byte <= 'z') || (t_byte >= 'A' && t_byte <= 'Z'); }

bool IsDigit(char t_byte) { return t_byte >= '0' && t_byte <= '9'; }

}  // namespace

std::string Real(double t_value) { return Shortest(t_value); }

std::string Single(double t_value) { return Shortest(static_cast<float>(t_value)); }

std::string Triple(const Eigen::Vector3d& t_value) {
  return std::format("({}, {}, {})", Real(t_value.x()), Real(t_value.y()), Real(t_value.z()));
}

std::string SingleTriple(const Eigen::Vector3d& t_value) {
  return std::format("({}, {}, {})", Single(t_value.x()), Single(t_value.y()), Single(t_value.z()));
}

std::string Quaternion(const Eigen::Quaterniond& t_rotation) {
  Eigen::Quaterniond unit = t_rotation.normalized();
  if (unit.w() < 0.0) {
    unit.coeffs() = -unit.coeffs();
  }
  return std::format("({}, {}, {}, {})", Single(unit.w()), Single(unit.x()), Single(unit.y()), Single(unit.z()));
}

std::string Quoted(std::string_view t_text) {
  std::string quoted{"\""};
  for (const char byte : t_text) {
    switch (byte) {
      case '"':
        quoted += "\\\"";
        break;
      case '\\':
        quoted += "\\\\";
        break;
      case '\n':
        quoted += "\\n";
        break;
      case '\r':
        quoted += "\\r";
        break;
      case '\t':
        quoted += "\\t";
        break;
      default:
        quoted += byte;
    }
  }
  return quoted + "\"";
}

std::string PrimName(std::string_view t_name) {
  std::string name;
  for (const char byte : t_name) {
    name += IsLetter(byte) || IsDigit(byte) || byte == '_' ? byte : '_';
  }
  if (name.empty() || IsDigit(name.front())) {
    name.insert(name.begin(), '_');
  }
  return name;
}

std::string SiblingNames::Take(std::string_view t_wanted) {
  const std::string base = PrimName(t_wanted);
  std::string name = base;
  for (std::size_t suffix = 1; taken_.contains(name); ++suffix) {
    name = std::format("{}_{}", base, suffix);
  }
  taken_.insert(name);
  return name;
}

Layer::Layer(const std::vector<std::string>& t_metadata) : text_{"#usda 1.0\n(\n"} {
  for (const std::string& line : t_metadata) {
    text_.append(kStep).append(line).append("\n");
  }
  text_ += ")\n";
}

void Layer::Indent() {
  for (std::size_t level = 0; level < depth_; ++level) {
    text_ += kStep;
  }
}

void Layer::Open(std::string_view t_specifier, std::string_view t_type, std::string_view t_name,
                 const std::vector<std::string>& t_metadata) {
  // A blank line before every prim, as usdcat writes them.
  text_ += "\n";
  Indent();
  text_ += std::format("{} {} {}", t_specifier, t_type, Quoted(t_name));
  if (!t_metadata.empty()) {
    text_ += " (\n";
    ++depth_;
    for (const std::string& line : t_metadata) {
      Indent();
      text_.append(line).append("\n");
    }
    --depth_;
    Indent();
    text_ += ")";
  }
  text_ += "\n";
  Indent();
  text_ += "{\n";
  ++depth_;
}

void Layer::Line(std::string_view t_text) {
  Indent();
  text_.append(t_text).append("\n");
}

void Layer::Array(std::string_view t_declaration, const std::vector<std::string>& t_items, std::size_t t_per_line) {
  if (t_per_line == 0) {
    throw std::logic_error("an array needs at least one item to a line");
  }
  Indent();
  text_.append(t_declaration).append(" = [\n");
  ++depth_;
  for (std::size_t item = 0; item < t_items.size(); ++item) {
    if (item % t_per_line == 0) {
      Indent();
    }
    text_ += t_items[item];
    const bool last_of_line = (item + 1) % t_per_line == 0 || item + 1 == t_items.size();
    text_ += last_of_line ? ",\n" : ", ";
  }
  --depth_;
  Indent();
  text_ += "]\n";
}

void Layer::Close() {
  if (depth_ == 0) {
    throw std::logic_error("no prim is open");
  }
  --depth_;
  Indent();
  text_ += "}\n";
}

std::string Layer::Text() const {
  if (depth_ != 0) {
    throw std::logic_error("a prim of the layer is still open");
  }
  return text_;
}

}  // namespace hexapod::convert::usda
