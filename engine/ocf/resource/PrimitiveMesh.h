// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/Reference.h"
#include "ocf/core/compiler.h"
#include "ocf/core/Variant.h"
#include "ocf/math/vec2.h"
#include "ocf/math/vec3.h"
#include "ocf/math/vec4.h"
#include "ocf/resource/Mesh.h"

#include <array>
#include <cstdint>

namespace ocf {

/** The layout and (linear) colors of a grid made by PrimitiveMesh::createGrid(). */
struct GridMeshParams {
    float cellSize = 1.0f;
    uint32_t cellsX = 10;       ///< Cells on each side of the origin along X (at least 1)
    uint32_t cellsZ = 10;       ///< Cells on each side of the origin along Z (at least 1)
    uint32_t majorInterval = 5; ///< Every n-th line from the origin has majorColor. 0: none

    math::vec4 color = math::vec4(0.1f, 0.1f, 0.1f, 1.0f);
    math::vec4 majorColor = math::vec4(0.35f, 0.35f, 0.35f, 1.0f);
    math::vec4 axisColorX = math::vec4(0.8f, 0.05f, 0.05f, 1.0f); ///< The line on the X axis
    math::vec4 axisColorZ = math::vec4(0.05f, 0.15f, 0.8f, 1.0f); ///< The line on the Z axis
};

/*
 * Generates primitive shapes (plane, box, sphere, cylinder, torus) as Mesh resources.
 *
 * Every solid shape has positions, normals, tangents, texture coordinates and indices, so it can be
 * drawn with the same shaders as a glTF model (e.g. basic_pbr). Triangles are counter-clockwise
 * seen from outside, the same convention as glTF. Shapes are centered on the origin, and Y is up.
 *
 * A grid is made of lines instead of triangles. It only has positions, colors and indices, so draw
 * it with the unlit_color shaders.
 *
 * Like a mesh from ModelImporter, a created mesh has no GPU buffers yet: call
 * Mesh::createSubMeshBuffers() before drawing it and Mesh::terminate() when done.
 *
 * The generate*Arrays() functions return the raw arrays, which needs no Engine (handy in tests).
 */
class OCF_API PrimitiveMesh {
public:
    using Arrays = std::array<Variant, Mesh::ArrayType::ArrayMax>;

    /** A plane on the XZ plane facing +Y. size is (width along X, depth along Z). */
    static Arrays generatePlaneArrays(const math::vec2& size, uint32_t subdivisionsX = 1,
                                      uint32_t subdivisionsZ = 1);

    /** A box with one flat-shaded quad per face (24 vertices). Each face maps the whole UV square. */
    static Arrays generateBoxArrays(const math::vec3& size);

    /** A UV sphere. segments run around the Y axis (at least 3), rings from pole to pole (at least 2). */
    static Arrays generateSphereArrays(float radius, uint32_t segments = 32, uint32_t rings = 16);

    /**
     * A cylinder along the Y axis. radialSegments run around Y (at least 3), heightSegments split
     * the side from top to bottom. With caps, the top and bottom are closed by flat disks.
     */
    static Arrays generateCylinderArrays(float radius, float height, uint32_t radialSegments = 32,
                                         uint32_t heightSegments = 1, bool caps = true);

    /**
     * A torus lying on the XZ plane around the Y axis. majorRadius is from the center to the middle
     * of the tube and should be larger than minorRadius, the radius of the tube. ringSegments run
     * around Y and tubeSegments around the tube (each at least 3).
     */
    static Arrays generateTorusArrays(float majorRadius, float minorRadius,
                                      uint32_t ringSegments = 48, uint32_t tubeSegments = 24);

    /**
     * A grid of lines (PrimitiveType::Lines) on the XZ plane, centered on the origin. Lines are one
     * pixel wide at any distance.
     */
    static Arrays generateGridArrays(const GridMeshParams& params = {});

    static Ref<Mesh> createPlane(const math::vec2& size, uint32_t subdivisionsX = 1,
                                 uint32_t subdivisionsZ = 1,
                                 const Mesh::MaterialParams& materialParams = {});

    static Ref<Mesh> createBox(const math::vec3& size,
                               const Mesh::MaterialParams& materialParams = {});

    static Ref<Mesh> createSphere(float radius, uint32_t segments = 32, uint32_t rings = 16,
                                  const Mesh::MaterialParams& materialParams = {});

    static Ref<Mesh> createCylinder(float radius, float height, uint32_t radialSegments = 32,
                                    uint32_t heightSegments = 1, bool caps = true,
                                    const Mesh::MaterialParams& materialParams = {});

    static Ref<Mesh> createTorus(float majorRadius, float minorRadius, uint32_t ringSegments = 48,
                                 uint32_t tubeSegments = 24,
                                 const Mesh::MaterialParams& materialParams = {});

    /** baseColorFactor of materialParams tints the colors in params. */
    static Ref<Mesh> createGrid(const GridMeshParams& params = {},
                                const Mesh::MaterialParams& materialParams = {});

    /** Wraps arrays from a generate*Arrays() function in a Mesh with one submesh. */
    static Ref<Mesh> createFromArrays(
        const Arrays& arrays, const Mesh::MaterialParams& materialParams = {},
        Mesh::PrimitiveType primitive = Mesh::PrimitiveType::Triangles);
};

} // namespace ocf
