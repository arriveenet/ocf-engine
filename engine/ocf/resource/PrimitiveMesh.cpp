// SPDX-License-Identifier: MIT
#include "ocf/resource/PrimitiveMesh.h"

#include "ocf/math/constants.h"
#include "ocf/math/geometric.h"

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <utility>

namespace ocf {

using namespace math;

namespace {

struct ArrayBuilder {
    PackedVec3Array positions;
    PackedVec3Array normals;
    PackedVec4Array tangents;
    PackedVec2Array texCoords;
    PackedUint32Array indices;

    uint32_t vertexCount() const { return static_cast<uint32_t>(positions.size()); }

    void addVertex(const vec3& position, const vec3& normal, const vec4& tangent,
                   const vec2& texCoord)
    {
        positions.push_back(position);
        normals.push_back(normal);
        tangents.push_back(tangent);
        texCoords.push_back(texCoord);
    }

    void addTriangle(uint32_t a, uint32_t b, uint32_t c)
    {
        indices.push_back(a);
        indices.push_back(b);
        indices.push_back(c);
    }

    /*
     * Adds a flat grid centered on center spanning the full vectors u and v, with normal
     * cross(v, u). Texture coordinate (0,0) is at center - (u + v) / 2, s follows u and t follows v,
     * so v should point "down" the face for the texture to look upright.
     */
    void addGrid(const vec3& center, const vec3& u, const vec3& v, uint32_t segmentsU,
                 uint32_t segmentsV)
    {
        const vec3 normal = normalize(cross(v, u));
        const vec3 tangentDir = normalize(u);
        const vec4 tangent(tangentDir.x, tangentDir.y, tangentDir.z, 1.0f);
        const vec3 origin = center - (u + v) * 0.5f;

        const uint32_t base = vertexCount();
        for (uint32_t j = 0; j <= segmentsV; j++) {
            const float t = static_cast<float>(j) / static_cast<float>(segmentsV);
            for (uint32_t i = 0; i <= segmentsU; i++) {
                const float s = static_cast<float>(i) / static_cast<float>(segmentsU);
                addVertex(origin + u * s + v * t, normal, tangent, vec2(s, t));
            }
        }

        addGridIndices(base, segmentsU, segmentsV);
    }

    /*
     * Adds the triangles of a grid of (segmentsU + 1) x (segmentsV + 1) vertices starting at base,
     * row by row along v. They are counter-clockwise around cross(dv, du), where du and dv are the
     * directions of increasing u and v. When the first (or last) row of vertices all sit on one
     * point, such as a sphere's pole, the triangle of each quad that collapses there is left out.
     */
    void addGridIndices(uint32_t base, uint32_t segmentsU, uint32_t segmentsV,
                        bool firstRowCollapsed = false, bool lastRowCollapsed = false)
    {
        const uint32_t rowLength = segmentsU + 1;
        for (uint32_t j = 0; j < segmentsV; j++) {
            for (uint32_t i = 0; i < segmentsU; i++) {
                const uint32_t i00 = base + j * rowLength + i;
                const uint32_t i10 = i00 + 1;         // one step along u
                const uint32_t i01 = i00 + rowLength; // one step along v
                const uint32_t i11 = i01 + 1;
                if (!(firstRowCollapsed && j == 0)) {
                    addTriangle(i00, i01, i10);
                }
                if (!(lastRowCollapsed && j == segmentsV - 1)) {
                    addTriangle(i10, i01, i11);
                }
            }
        }
    }

    /*
     * Adds a disk of the given radius at height y facing +Y (top) or -Y. Texture coordinates map
     * the disk onto the UV square the same way as the box's top and bottom faces.
     */
    void addCap(float radius, float y, uint32_t segments, bool top)
    {
        const vec3 normal(0.0f, top ? 1.0f : -1.0f, 0.0f);
        const vec4 tangent(1.0f, 0.0f, 0.0f, 1.0f);
        const float vSign = top ? 1.0f : -1.0f;

        const uint32_t center = vertexCount();
        addVertex(vec3(0.0f, y, 0.0f), normal, tangent, vec2(0.5f, 0.5f));
        for (uint32_t s = 0; s < segments; s++) {
            const float phi = static_cast<float>(s) / static_cast<float>(segments) * two_pi<float>();
            const float x = std::sin(phi);
            const float z = std::cos(phi);
            addVertex(vec3(x * radius, y, z * radius), normal, tangent,
                      vec2(0.5f + 0.5f * x, 0.5f + 0.5f * vSign * z));
        }

        for (uint32_t s = 0; s < segments; s++) {
            const uint32_t a = center + 1 + s;
            const uint32_t b = center + 1 + (s + 1) % segments;
            // Going from +Z towards +X turns counter-clockwise seen from +Y
            if (top) {
                addTriangle(center, a, b);
            }
            else {
                addTriangle(center, b, a);
            }
        }
    }

    PrimitiveMesh::Arrays build()
    {
        PrimitiveMesh::Arrays arrays;
        arrays[Mesh::ArrayType::ArrayVertex] = std::move(positions);
        arrays[Mesh::ArrayType::ArrayNormal] = std::move(normals);
        arrays[Mesh::ArrayType::ArrayTangent] = std::move(tangents);
        arrays[Mesh::ArrayType::ArrayTexCoord0] = std::move(texCoords);
        arrays[Mesh::ArrayType::ArrayIndex] = std::move(indices);
        return arrays;
    }
};

} // namespace

PrimitiveMesh::Arrays PrimitiveMesh::generatePlaneArrays(const vec2& size, uint32_t subdivisionsX,
                                                         uint32_t subdivisionsZ)
{
    ArrayBuilder builder;
    builder.addGrid(vec3(0.0f), vec3(size.x, 0.0f, 0.0f), vec3(0.0f, 0.0f, size.y),
                    std::max(subdivisionsX, 1u), std::max(subdivisionsZ, 1u));
    return builder.build();
}

PrimitiveMesh::Arrays PrimitiveMesh::generateBoxArrays(const vec3& size)
{
    const vec3 half = size * 0.5f;
    const vec3 down(0.0f, -size.y, 0.0f);

    ArrayBuilder builder;
    // Side faces: u points right and v points down, seen from outside the face
    builder.addGrid(vec3(0.0f, 0.0f, half.z), vec3(size.x, 0.0f, 0.0f), down, 1, 1);   // +Z
    builder.addGrid(vec3(half.x, 0.0f, 0.0f), vec3(0.0f, 0.0f, -size.z), down, 1, 1);  // +X
    builder.addGrid(vec3(0.0f, 0.0f, -half.z), vec3(-size.x, 0.0f, 0.0f), down, 1, 1); // -Z
    builder.addGrid(vec3(-half.x, 0.0f, 0.0f), vec3(0.0f, 0.0f, size.z), down, 1, 1);  // -X
    // Top and bottom: the edge next to the +Z face is at the bottom of the texture on top
    builder.addGrid(vec3(0.0f, half.y, 0.0f), vec3(size.x, 0.0f, 0.0f),
                    vec3(0.0f, 0.0f, size.z), 1, 1); // +Y
    builder.addGrid(vec3(0.0f, -half.y, 0.0f), vec3(size.x, 0.0f, 0.0f),
                    vec3(0.0f, 0.0f, -size.z), 1, 1); // -Y
    return builder.build();
}

PrimitiveMesh::Arrays PrimitiveMesh::generateSphereArrays(float radius, uint32_t segments,
                                                          uint32_t rings)
{
    segments = std::max(segments, 3u);
    rings = std::max(rings, 2u);

    ArrayBuilder builder;

    // theta goes from the north pole (+Y) to the south pole, phi around Y starting at +Z.
    // The seam column (phi = 0 and 2pi) is duplicated so u can run from 0 to 1.
    for (uint32_t r = 0; r <= rings; r++) {
        const float v = static_cast<float>(r) / static_cast<float>(rings);
        const float theta = v * pi<float>();
        const float sinTheta = std::sin(theta);
        const float cosTheta = std::cos(theta);

        for (uint32_t s = 0; s <= segments; s++) {
            const float u = static_cast<float>(s) / static_cast<float>(segments);
            const float phi = u * two_pi<float>();
            const float sinPhi = std::sin(phi);
            const float cosPhi = std::cos(phi);

            const vec3 normal(sinTheta * sinPhi, cosTheta, sinTheta * cosPhi);
            // Direction of increasing phi, which is also defined at the poles
            const vec4 tangent(cosPhi, 0.0f, -sinPhi, 1.0f);
            builder.addVertex(normal * radius, normal, tangent, vec2(u, v));
        }
    }

    // v runs down from the north pole, so the triangles face outwards. The rings at the poles are
    // single points.
    builder.addGridIndices(0, segments, rings, true, true);

    return builder.build();
}

PrimitiveMesh::Arrays PrimitiveMesh::generateCylinderArrays(float radius, float height,
                                                            uint32_t radialSegments,
                                                            uint32_t heightSegments, bool caps)
{
    radialSegments = std::max(radialSegments, 3u);
    heightSegments = std::max(heightSegments, 1u);
    const float halfHeight = height * 0.5f;

    ArrayBuilder builder;

    // The side, parameterized like the sphere: phi around Y from +Z, v down from the top
    for (uint32_t j = 0; j <= heightSegments; j++) {
        const float v = static_cast<float>(j) / static_cast<float>(heightSegments);
        const float y = halfHeight - v * height;
        for (uint32_t s = 0; s <= radialSegments; s++) {
            const float u = static_cast<float>(s) / static_cast<float>(radialSegments);
            const float phi = u * two_pi<float>();
            const float sinPhi = std::sin(phi);
            const float cosPhi = std::cos(phi);

            const vec3 normal(sinPhi, 0.0f, cosPhi);
            const vec4 tangent(cosPhi, 0.0f, -sinPhi, 1.0f);
            builder.addVertex(vec3(sinPhi * radius, y, cosPhi * radius), normal, tangent,
                              vec2(u, v));
        }
    }
    builder.addGridIndices(0, radialSegments, heightSegments);

    // The caps have their own vertices, so their edges stay sharp
    if (caps) {
        builder.addCap(radius, halfHeight, radialSegments, true);
        builder.addCap(radius, -halfHeight, radialSegments, false);
    }

    return builder.build();
}

PrimitiveMesh::Arrays PrimitiveMesh::generateTorusArrays(float majorRadius, float minorRadius,
                                                         uint32_t ringSegments,
                                                         uint32_t tubeSegments)
{
    ringSegments = std::max(ringSegments, 3u);
    tubeSegments = std::max(tubeSegments, 3u);

    ArrayBuilder builder;

    // phi goes around Y from +Z (u), theta around the tube (v) starting at the top of the tube and
    // going over the outside first, so v runs "down" the outer side as on the sphere
    for (uint32_t t = 0; t <= tubeSegments; t++) {
        const float v = static_cast<float>(t) / static_cast<float>(tubeSegments);
        const float theta = v * two_pi<float>();
        const float sinTheta = std::sin(theta);
        const float cosTheta = std::cos(theta);

        for (uint32_t s = 0; s <= ringSegments; s++) {
            const float u = static_cast<float>(s) / static_cast<float>(ringSegments);
            const float phi = u * two_pi<float>();
            const float sinPhi = std::sin(phi);
            const float cosPhi = std::cos(phi);

            const vec3 outward(sinPhi, 0.0f, cosPhi); // from the Y axis to the tube's center
            const vec3 normal = outward * sinTheta + vec3(0.0f, cosTheta, 0.0f);
            const vec3 position = outward * majorRadius + normal * minorRadius;
            const vec4 tangent(cosPhi, 0.0f, -sinPhi, 1.0f);
            builder.addVertex(position, normal, tangent, vec2(u, v));
        }
    }
    builder.addGridIndices(0, ringSegments, tubeSegments);

    return builder.build();
}

PrimitiveMesh::Arrays PrimitiveMesh::generateGridArrays(const GridMeshParams& params)
{
    const uint32_t cellsX = std::max(params.cellsX, 1u);
    const uint32_t cellsZ = std::max(params.cellsZ, 1u);
    const float halfX = static_cast<float>(cellsX) * params.cellSize;
    const float halfZ = static_cast<float>(cellsZ) * params.cellSize;

    PackedVec3Array positions;
    PackedVec4Array colors;
    PackedUint32Array indices;

    const auto addLine = [&](const vec3& from, const vec3& to, const vec4& color) {
        for (const vec3& position : {from, to}) {
            indices.push_back(static_cast<uint32_t>(positions.size()));
            positions.push_back(position);
            colors.push_back(color);
        }
    };

    // With DepthFunc::Less the first line drawn wins where lines cross, so the most important lines
    // come first: the axes, then the major lines, then the rest
    addLine(vec3(-halfX, 0.0f, 0.0f), vec3(halfX, 0.0f, 0.0f), params.axisColorX);
    addLine(vec3(0.0f, 0.0f, -halfZ), vec3(0.0f, 0.0f, halfZ), params.axisColorZ);

    for (const bool major : {true, false}) {
        const vec4& color = major ? params.majorColor : params.color;
        const auto isInPass = [&](uint32_t i) {
            return (params.majorInterval != 0 && i % params.majorInterval == 0) == major;
        };

        for (uint32_t i = 1; i <= cellsZ; i++) {
            if (isInPass(i)) {
                const float z = static_cast<float>(i) * params.cellSize;
                addLine(vec3(-halfX, 0.0f, z), vec3(halfX, 0.0f, z), color);
                addLine(vec3(-halfX, 0.0f, -z), vec3(halfX, 0.0f, -z), color);
            }
        }
        for (uint32_t i = 1; i <= cellsX; i++) {
            if (isInPass(i)) {
                const float x = static_cast<float>(i) * params.cellSize;
                addLine(vec3(x, 0.0f, -halfZ), vec3(x, 0.0f, halfZ), color);
                addLine(vec3(-x, 0.0f, -halfZ), vec3(-x, 0.0f, halfZ), color);
            }
        }
    }

    Arrays arrays;
    arrays[Mesh::ArrayType::ArrayVertex] = std::move(positions);
    arrays[Mesh::ArrayType::ArrayColor] = std::move(colors);
    arrays[Mesh::ArrayType::ArrayIndex] = std::move(indices);
    return arrays;
}

Ref<Mesh> PrimitiveMesh::createPlane(const vec2& size, uint32_t subdivisionsX,
                                     uint32_t subdivisionsZ,
                                     const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(generatePlaneArrays(size, subdivisionsX, subdivisionsZ),
                            materialParams);
}

Ref<Mesh> PrimitiveMesh::createBox(const vec3& size, const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(generateBoxArrays(size), materialParams);
}

Ref<Mesh> PrimitiveMesh::createSphere(float radius, uint32_t segments, uint32_t rings,
                                      const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(generateSphereArrays(radius, segments, rings), materialParams);
}

Ref<Mesh> PrimitiveMesh::createCylinder(float radius, float height, uint32_t radialSegments,
                                        uint32_t heightSegments, bool caps,
                                        const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(
        generateCylinderArrays(radius, height, radialSegments, heightSegments, caps),
        materialParams);
}

Ref<Mesh> PrimitiveMesh::createTorus(float majorRadius, float minorRadius, uint32_t ringSegments,
                                     uint32_t tubeSegments,
                                     const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(
        generateTorusArrays(majorRadius, minorRadius, ringSegments, tubeSegments), materialParams);
}

Ref<Mesh> PrimitiveMesh::createGrid(const GridMeshParams& params,
                                    const Mesh::MaterialParams& materialParams)
{
    return createFromArrays(generateGridArrays(params), materialParams,
                            Mesh::PrimitiveType::Lines);
}

Ref<Mesh> PrimitiveMesh::createFromArrays(const Arrays& arrays,
                                          const Mesh::MaterialParams& materialParams,
                                          Mesh::PrimitiveType primitive)
{
    Ref<Mesh> mesh(new Mesh());
    const std::unordered_map<std::string, Mesh::TextureData> textures;
    mesh->addSubMeshFromArrays(primitive, arrays, materialParams, textures);
    return mesh;
}

} // namespace ocf
