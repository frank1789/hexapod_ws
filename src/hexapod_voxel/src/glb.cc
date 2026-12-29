/**
 * @file glb.cc
 * @brief Implementation of the writer.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/glb.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <format>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string_view>

namespace hexapod::voxel {

namespace {

// Numbers of the glTF 2.0 specification, sections 3.6 and 4.4.
constexpr std::string_view kMagic{"glTF"};
constexpr std::uint32_t kVersion{2};
constexpr std::uint32_t kJsonChunk{0x4E4F534A};
constexpr std::uint32_t kBinaryChunk{0x004E4942};
constexpr std::size_t kHeaderBytes{12};
constexpr std::size_t kChunkHeaderBytes{8};
constexpr int kFloat{5126};
constexpr int kUnsignedInt{5125};
constexpr int kArrayBuffer{34962};
constexpr int kElementArrayBuffer{34963};

constexpr std::uint32_t kByteBits{8};
constexpr std::uint32_t kByteMask{0xFF};

using Point = std::array<float, 3>;

void Append(std::string& t_bytes, std::uint32_t t_word) {
  for (std::size_t byte = 0; byte < sizeof(t_word); ++byte) {
    t_bytes.push_back(static_cast<char>((t_word >> (kByteBits * byte)) & kByteMask));
  }
}

/** @brief The same point with y up, by turning about x. */
Point Upright(const Point& t_point, UpAxis t_up) {
  switch (t_up) {
    case UpAxis::kPlusZ:
      return {t_point[0], t_point[2], -t_point[1]};
    case UpAxis::kMinusY:
      return {t_point[0], -t_point[1], -t_point[2]};
    case UpAxis::kPlusY:
      break;
  }
  return t_point;
}

/** @brief Collects the lists of a glTF document and the data they point into. */
class Document {
 public:
  void Add(std::string_view t_name, const TriangleMesh& t_mesh, UpAxis t_up) {
    if (t_mesh.indices.empty()) {
      return;
    }
    constexpr float kFar{std::numeric_limits<float>::infinity()};
    Point low{kFar, kFar, kFar};
    Point high{-kFar, -kFar, -kFar};
    const std::size_t positions = binary_.size();
    for (const Point& vertex : t_mesh.vertices) {
      const Point point = Upright(vertex, t_up);
      for (std::size_t axis = 0; axis < point.size(); ++axis) {
        low.at(axis) = std::min(low.at(axis), point.at(axis));
        high.at(axis) = std::max(high.at(axis), point.at(axis));
        Append(binary_, std::bit_cast<std::uint32_t>(point.at(axis)));
      }
    }
    const std::size_t indices = binary_.size();
    for (const std::uint32_t index : t_mesh.indices) {
      Append(binary_, index);
    }

    const std::string_view comma = parts_ == 0 ? "" : ",";
    scene_ += std::format("{}{}", comma, parts_);
    nodes_ += std::format(R"({}{{"name":"{}","mesh":{}}})", comma, t_name, parts_);
    meshes_ +=
        std::format(R"({}{{"name":"{}","primitives":[{{"attributes":{{"POSITION":{}}},"indices":{},"mode":4}}]}})",
                    comma, t_name, 2 * parts_, (2 * parts_) + 1);
    views_ += std::format(R"({}{{"buffer":0,"byteOffset":{},"byteLength":{},"target":{}}},)", comma, positions,
                          indices - positions, kArrayBuffer);
    views_ += std::format(R"({{"buffer":0,"byteOffset":{},"byteLength":{},"target":{}}})", indices,
                          binary_.size() - indices, kElementArrayBuffer);
    accessors_ += std::format(
        R"({}{{"bufferView":{},"componentType":{},"count":{},"type":"VEC3","min":[{},{},{}],"max":[{},{},{}]}},)",
        comma, 2 * parts_, kFloat, t_mesh.vertices.size(), low[0], low[1], low[2], high[0], high[1], high[2]);
    accessors_ += std::format(R"({{"bufferView":{},"componentType":{},"count":{},"type":"SCALAR"}})", (2 * parts_) + 1,
                              kUnsignedInt, t_mesh.indices.size());
    ++parts_;
  }

  [[nodiscard]] std::string Encode() const {
    if (parts_ == 0) {
      throw std::invalid_argument("there is no triangle to write");
    }
    std::string json = std::format(
        R"({{"asset":{{"version":"2.0","generator":"hexapod_voxelise"}},"scene":0,"scenes":[{{"nodes":[{}]}}],)"
        R"("nodes":[{}],"meshes":[{}],"accessors":[{}],"bufferViews":[{}],"buffers":[{{"byteLength":{}}}]}})",
        scene_, nodes_, meshes_, accessors_, views_, binary_.size());
    // Chunks are whole words, and JSON is padded with spaces. The data are words.
    json.resize((json.size() + 3) / 4 * 4, ' ');

    const std::size_t total = kHeaderBytes + (2 * kChunkHeaderBytes) + json.size() + binary_.size();
    if (total > std::numeric_limits<std::uint32_t>::max()) {
      throw std::length_error("the mesh does not fit into a .glb, which ends at 4 GiB");
    }
    std::string bytes{kMagic};
    bytes.reserve(total);
    Append(bytes, kVersion);
    Append(bytes, static_cast<std::uint32_t>(total));
    Append(bytes, static_cast<std::uint32_t>(json.size()));
    Append(bytes, kJsonChunk);
    bytes += json;
    Append(bytes, static_cast<std::uint32_t>(binary_.size()));
    Append(bytes, kBinaryChunk);
    bytes += binary_;
    return bytes;
  }

 private:
  std::size_t parts_{0};
  std::string scene_;
  std::string nodes_;
  std::string meshes_;
  std::string accessors_;
  std::string views_;
  std::string binary_;
};

}  // namespace

std::string EncodeGlb(const CollisionMesh& t_mesh, UpAxis t_up) {
  Document document;
  document.Add("seen", t_mesh.seen, t_up);
  document.Add("invented", t_mesh.invented, t_up);
  return document.Encode();
}

void WriteGlb(const std::filesystem::path& t_path, const CollisionMesh& t_mesh, UpAxis t_up) {
  const std::string bytes = EncodeGlb(t_mesh, t_up);
  std::ofstream file{t_path, std::ios::binary | std::ios::trunc};
  if (!file) {
    throw std::runtime_error(std::format("{} cannot be opened for writing", t_path.string()));
  }
  file.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  file.close();
  if (!file) {
    throw std::runtime_error(std::format("{} could not be written to the end and is not usable", t_path.string()));
  }
}

}  // namespace hexapod::voxel
