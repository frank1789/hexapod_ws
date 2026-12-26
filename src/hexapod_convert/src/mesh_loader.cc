/**
 * @file mesh_loader.cc
 * @brief Reads a mesh file into triangles, through assimp.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/mesh_loader.h"

#include <assimp/config.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <assimp/Importer.hpp>
#include <cstdint>
#include <format>
#include <span>
#include <stdexcept>
#include <utility>

namespace hexapod::convert {

TriangleMesh LoadMesh(const std::filesystem::path& t_file, const Eigen::Vector3d& t_scale) {
  Assimp::Importer importer;
  importer.SetPropertyBool(AI_CONFIG_IMPORT_COLLADA_IGNORE_UP_DIRECTION, true);
  const aiScene* scene = importer.ReadFile(t_file.string(), aiProcess_Triangulate | aiProcess_PreTransformVertices);
  if (scene == nullptr) {
    throw std::runtime_error(std::format("cannot read mesh {}: {}", t_file.string(), importer.GetErrorString()));
  }

  // A mirroring scale turns every triangle inside out; swapping two corners undoes it.
  const bool mirrored = t_scale.prod() < 0.0;
  TriangleMesh mesh;
  for (const aiMesh* part : std::span{scene->mMeshes, scene->mNumMeshes}) {
    const auto offset = static_cast<std::uint32_t>(mesh.points.size());
    for (const aiVector3D& vertex : std::span{part->mVertices, part->mNumVertices}) {
      mesh.points.emplace_back(static_cast<double>(vertex.x) * t_scale.x(), static_cast<double>(vertex.y) * t_scale.y(),
                               static_cast<double>(vertex.z) * t_scale.z());
    }
    for (const aiFace& face : std::span{part->mFaces, part->mNumFaces}) {
      if (face.mNumIndices != 3) {
        continue;
      }
      const std::span corners{face.mIndices, face.mNumIndices};
      std::array<std::uint32_t, 3> triangle{offset + corners[0], offset + corners[1], offset + corners[2]};
      if (mirrored) {
        std::swap(triangle[1], triangle[2]);
      }
      mesh.triangles.push_back(triangle);
    }
  }
  if (mesh.triangles.empty()) {
    throw std::runtime_error(std::format("mesh {} holds no triangle", t_file.string()));
  }
  return mesh;
}

}  // namespace hexapod::convert
