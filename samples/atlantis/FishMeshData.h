// SPDX-License-Identifier: MIT
#pragma once

#include <ocf/math/vec3.h>
#include <ocf/math/vec4.h>

#include <cstdint>
#include <span>

struct FishVertex {
    ocf::math::vec3 position; ///< Rest position
    ocf::math::vec3 normal;
    /// Channel and weight of the offset along x (xy) and along y (zw). See FishPose::channels
    ocf::math::vec4 deform;
};
static_assert(sizeof(FishVertex) == sizeof(float) * 10, "FishVertex must be tightly packed");

struct FishMeshData {
    std::span<const FishVertex> vertices;
    std::span<const uint32_t> indices;
};

// Defined in FishMeshData.cpp, which convert_models.py generates
FishMeshData getSharkMeshData();
FishMeshData getDolphinMeshData();
FishMeshData getWhaleMeshData();
