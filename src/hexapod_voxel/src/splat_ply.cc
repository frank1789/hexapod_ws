/**
 * @file splat_ply.cc
 * @brief Implementation of the reader.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/splat_ply.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <limits>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace hexapod::voxel {

namespace {

// A header of a trainer takes 1.5 kB. The limit stops a file without line ends.
constexpr std::size_t kMaxHeaderBytes{1U << 20U};

// The file is read in blocks of about this size, so that a wrong count fails for
// want of data and not of memory.
constexpr std::size_t kBlockBytes{1U << 20U};

constexpr std::uint32_t kByteBits{8};

// How much of a line that is not understood is shown.
constexpr std::size_t kShownBytes{80};

// The properties that matter, in the order of the names below.
constexpr std::size_t kFieldCount{11};
constexpr std::size_t kCentre{0};
constexpr std::size_t kScale{3};
constexpr std::size_t kRotation{6};
constexpr std::size_t kOpacity{10};

constexpr std::array<std::string_view, kFieldCount> kFieldNames{
    "x", "y", "z", "scale_0", "scale_1", "scale_2", "rot_0", "rot_1", "rot_2", "rot_3", "opacity"};

struct Layout {
  std::uint64_t count{0};
  std::size_t stride{0};
  std::array<std::size_t, kFieldCount> offsets{};
};

[[noreturn]] void Refuse(const std::string& t_reason) {
  throw std::runtime_error("the splat cannot be read: " + t_reason);
}

std::size_t SizeOfType(std::string_view t_type) {
  constexpr std::array<std::pair<std::string_view, std::size_t>, 16> kTypes{{{"char", 1},
                                                                             {"uchar", 1},
                                                                             {"int8", 1},
                                                                             {"uint8", 1},
                                                                             {"short", 2},
                                                                             {"ushort", 2},
                                                                             {"int16", 2},
                                                                             {"uint16", 2},
                                                                             {"int", 4},
                                                                             {"uint", 4},
                                                                             {"int32", 4},
                                                                             {"uint32", 4},
                                                                             {"float", 4},
                                                                             {"float32", 4},
                                                                             {"double", 8},
                                                                             {"float64", 8}}};
  for (const auto& [name, size] : kTypes) {
    if (name == t_type) {
      return size;
    }
  }
  Refuse(std::format("a property has the unsupported type '{}'", t_type));
}

/** @brief Reads the lines of the header and remembers what the data looks like. */
class HeaderReader {
 public:
  explicit HeaderReader(std::istream& t_input) : input_{&t_input} {}

  Layout Read() {
    if (NextLine() != "ply") {
      Refuse("it does not begin with 'ply'");
    }
    is_first_line_ = false;
    for (std::string line = NextLine(); line != "end_header"; line = NextLine()) {
      Take(line);
    }
    if (!has_format_) {
      Refuse("the header names no format");
    }
    if (!has_vertices_) {
      Refuse("the header has no element 'vertex'");
    }
    for (std::size_t field = 0; field < kFieldCount; ++field) {
      const auto& offset = offsets_.at(field);
      if (!offset) {
        Refuse(std::format("the property '{}' is missing", kFieldNames.at(field)));
      }
      layout_.offsets.at(field) = *offset;
    }
    if (layout_.count == 0) {
      Refuse("it holds no Gaussian");
    }
    return layout_;
  }

 private:
  std::string NextLine() {
    std::string line;
    for (char letter = 0; input_->get(letter);) {
      if (++read_ > kMaxHeaderBytes) {
        break;
      }
      if (letter == '\n') {
        if (line.ends_with('\r')) {
          line.pop_back();
        }
        return line;
      }
      line.push_back(letter);
    }
    Refuse(is_first_line_ ? "it does not begin with 'ply'" : "the header does not end");
  }

  void Take(const std::string& t_line) {
    std::istringstream words{t_line};
    std::string keyword;
    std::string first;
    std::string second;
    words >> keyword >> first >> second;
    if (keyword == "comment" || keyword == "obj_info") {
      return;
    }
    if (keyword == "format") {
      if (first != "binary_little_endian") {
        Refuse(std::format("the format is '{}' and only binary_little_endian is supported", first));
      }
      has_format_ = true;
    } else if (keyword == "element") {
      TakeElement(first, second);
    } else if (keyword == "property") {
      if (!has_vertices_) {
        Refuse("a property comes before the element 'vertex'");
      }
      TakeProperty(first, second);
    } else {
      Refuse(std::format("the header line '{}' is not understood", t_line.substr(0, kShownBytes)));
    }
  }

  void TakeElement(const std::string& t_name, const std::string& t_count) {
    if (t_name != "vertex" || has_vertices_) {
      Refuse(std::format("it has an element '{}' and only one, 'vertex', is supported", t_name));
    }
    const char* const end = t_count.data() + t_count.size();
    const auto [stop, error] = std::from_chars(t_count.data(), end, layout_.count);
    if (error != std::errc{} || stop != end) {
      Refuse(std::format("'{}' is not a number of Gaussians", t_count));
    }
    has_vertices_ = true;
  }

  void TakeProperty(const std::string& t_type, const std::string& t_name) {
    if (t_type == "list") {
      Refuse("a property is a list, which a splat does not have");
    }
    const std::size_t size = SizeOfType(t_type);
    const auto field = static_cast<std::size_t>(std::ranges::find(kFieldNames, t_name) - kFieldNames.begin());
    if (field < kFieldNames.size()) {
      auto& offset = offsets_.at(field);
      if (offset) {
        Refuse(std::format("the property '{}' is there twice", t_name));
      }
      if (t_type != "float" && t_type != "float32") {
        Refuse(std::format("the property '{}' is a {} and has to be a float", t_name, t_type));
      }
      offset = layout_.stride;
    }
    layout_.stride += size;
  }

  std::istream* input_;
  std::size_t read_{0};
  bool is_first_line_{true};
  bool has_format_{false};
  bool has_vertices_{false};
  std::array<std::optional<std::size_t>, kFieldCount> offsets_{};
  Layout layout_;
};

float FloatAt(std::span<const char> t_bytes) {
  std::uint32_t bits = 0;
  for (std::size_t byte = 0; byte < sizeof(float); ++byte) {
    bits |= static_cast<std::uint32_t>(static_cast<unsigned char>(t_bytes[byte])) << (kByteBits * byte);
  }
  return std::bit_cast<float>(bits);
}

Gaussian Decode(std::span<const char> t_record, const Layout& t_layout, std::uint64_t t_number) {
  std::array<float, kFieldCount> raw{};
  for (std::size_t field = 0; field < kFieldCount; ++field) {
    raw.at(field) = FloatAt(t_record.subspan(t_layout.offsets.at(field), sizeof(float)));
    if (!std::isfinite(raw.at(field))) {
      Refuse(std::format("Gaussian {}, counted from 0: '{}' is not a finite number", t_number, kFieldNames.at(field)));
    }
  }

  Gaussian gaussian;
  for (std::size_t axis = 0; axis < gaussian.centre.size(); ++axis) {
    gaussian.centre.at(axis) = raw.at(kCentre + axis);
    const float scale = std::exp(raw.at(kScale + axis));
    if (!std::isfinite(scale) || scale < std::numeric_limits<float>::min()) {
      Refuse(std::format("Gaussian {}, counted from 0: its scale is {} once decoded", t_number, scale));
    }
    gaussian.scale.at(axis) = scale;
  }
  double squared = 0.0;
  for (std::size_t part = 0; part < gaussian.rotation.size(); ++part) {
    squared += std::pow(static_cast<double>(raw.at(kRotation + part)), 2);
  }
  const double length = std::sqrt(squared);
  if (length < std::numeric_limits<float>::min()) {
    Refuse(std::format("Gaussian {}, counted from 0: its rotation is zero", t_number));
  }
  for (std::size_t part = 0; part < gaussian.rotation.size(); ++part) {
    gaussian.rotation.at(part) = static_cast<float>(raw.at(kRotation + part) / length);
  }
  gaussian.opacity = 1.0F / (1.0F + std::exp(-raw[kOpacity]));
  return gaussian;
}

}  // namespace

std::vector<Gaussian> ReadSplat(std::istream& t_input) {
  const Layout layout = HeaderReader{t_input}.Read();

  std::vector<Gaussian> splat;
  const std::size_t records_in_block = std::max<std::size_t>(kBlockBytes / layout.stride, 1);
  std::vector<char> block(records_in_block * layout.stride);
  while (splat.size() < layout.count) {
    const std::uint64_t missing = layout.count - splat.size();
    const auto records = static_cast<std::size_t>(std::min<std::uint64_t>(missing, records_in_block));
    const std::size_t bytes = records * layout.stride;
    t_input.read(block.data(), static_cast<std::streamsize>(bytes));
    const auto got = static_cast<std::size_t>(t_input.gcount());
    if (got != bytes) {
      const std::size_t whole = got / layout.stride;
      Refuse(std::format("the header promises {} Gaussians and the data end after {}", layout.count,
                         splat.size() + whole));
    }
    for (std::size_t record = 0; record < records; ++record) {
      const std::span<const char> all{block};
      splat.push_back(Decode(all.subspan(record * layout.stride, layout.stride), layout, splat.size()));
    }
  }
  if (t_input.peek() != std::istream::traits_type::eof()) {
    Refuse(std::format("there are more data than the {} Gaussians the header promises", layout.count));
  }
  return splat;
}

std::vector<Gaussian> ReadSplat(const std::filesystem::path& t_path) {
  std::ifstream file{t_path, std::ios::binary};
  if (!file) {
    throw std::runtime_error(std::format("{} cannot be opened", t_path.string()));
  }
  return ReadSplat(file);
}

}  // namespace hexapod::voxel
