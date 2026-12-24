// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include <ocf/math/geometric.h>
#include <ocf/resource/PrimitiveMesh.h>

using namespace ocf;
using namespace ocf::math;

namespace {

struct Arrays {
    const PackedVec3Array& positions;
    const PackedVec3Array& normals;
    const PackedVec4Array& tangents;
    const PackedVec2Array& texCoords;
    const PackedUint32Array& indices;
};

Arrays unpack(const PrimitiveMesh::Arrays& arrays)
{
    return Arrays{
        std::get<PackedVec3Array>(arrays[Mesh::ArrayType::ArrayVertex]),
        std::get<PackedVec3Array>(arrays[Mesh::ArrayType::ArrayNormal]),
        std::get<PackedVec4Array>(arrays[Mesh::ArrayType::ArrayTangent]),
        std::get<PackedVec2Array>(arrays[Mesh::ArrayType::ArrayTexCoord0]),
        std::get<PackedUint32Array>(arrays[Mesh::ArrayType::ArrayIndex]),
    };
}

// Every array has one entry per vertex, indices are in range, normals and tangents are unit
// length and perpendicular, and every triangle is counter-clockwise seen from outside
void expectWellFormed(const PrimitiveMesh::Arrays& packed)
{
    const Arrays a = unpack(packed);
    const size_t count = a.positions.size();
    ASSERT_GT(count, 0u);
    ASSERT_EQ(a.normals.size(), count);
    ASSERT_EQ(a.tangents.size(), count);
    ASSERT_EQ(a.texCoords.size(), count);
    ASSERT_EQ(a.indices.size() % 3, 0u);

    for (size_t i = 0; i < count; i++) {
        EXPECT_NEAR(length(a.normals[i]), 1.0f, 1e-4f);
        const vec3 t(a.tangents[i].x, a.tangents[i].y, a.tangents[i].z);
        EXPECT_NEAR(length(t), 1.0f, 1e-4f);
        EXPECT_NEAR(dot(t, a.normals[i]), 0.0f, 1e-4f);
        EXPECT_FLOAT_EQ(a.tangents[i].w, 1.0f);
        EXPECT_GE(a.texCoords[i].x, 0.0f);
        EXPECT_LE(a.texCoords[i].x, 1.0f);
        EXPECT_GE(a.texCoords[i].y, 0.0f);
        EXPECT_LE(a.texCoords[i].y, 1.0f);
    }

    for (size_t i = 0; i < a.indices.size(); i += 3) {
        const uint32_t i0 = a.indices[i];
        const uint32_t i1 = a.indices[i + 1];
        const uint32_t i2 = a.indices[i + 2];
        ASSERT_LT(i0, count);
        ASSERT_LT(i1, count);
        ASSERT_LT(i2, count);

        const vec3 faceNormal = cross(a.positions[i1] - a.positions[i0],
                                      a.positions[i2] - a.positions[i0]);
        EXPECT_GT(length(faceNormal), 0.0f) << "degenerate triangle at " << i / 3;
        const vec3 vertexNormal = a.normals[i0] + a.normals[i1] + a.normals[i2];
        EXPECT_GT(dot(faceNormal, vertexNormal), 0.0f) << "clockwise triangle at " << i / 3;
    }
}

} // namespace

TEST(PrimitiveMeshTest, PlaneIsWellFormed)
{
    expectWellFormed(PrimitiveMesh::generatePlaneArrays(vec2(4.0f, 2.0f), 3, 2));
}

TEST(PrimitiveMeshTest, PlaneCountsAndExtent)
{
    const auto packed = PrimitiveMesh::generatePlaneArrays(vec2(4.0f, 2.0f), 3, 2);
    const Arrays a = unpack(packed);
    EXPECT_EQ(a.positions.size(), 4u * 3u);
    EXPECT_EQ(a.indices.size(), 3u * 2u * 6u);

    for (size_t i = 0; i < a.positions.size(); i++) {
        EXPECT_FLOAT_EQ(a.positions[i].y, 0.0f);
        EXPECT_LE(std::abs(a.positions[i].x), 2.0f);
        EXPECT_LE(std::abs(a.positions[i].z), 1.0f);
        EXPECT_FLOAT_EQ(a.normals[i].y, 1.0f);
    }
}

TEST(PrimitiveMeshTest, PlaneClampsZeroSubdivisions)
{
    const auto packed = PrimitiveMesh::generatePlaneArrays(vec2(1.0f, 1.0f), 0, 0);
    const Arrays a = unpack(packed);
    EXPECT_EQ(a.positions.size(), 4u);
    EXPECT_EQ(a.indices.size(), 6u);
}

TEST(PrimitiveMeshTest, BoxIsWellFormed)
{
    expectWellFormed(PrimitiveMesh::generateBoxArrays(vec3(1.0f, 2.0f, 3.0f)));
}

TEST(PrimitiveMeshTest, BoxCountsAndExtent)
{
    const auto packed = PrimitiveMesh::generateBoxArrays(vec3(1.0f, 2.0f, 3.0f));
    const Arrays a = unpack(packed);
    EXPECT_EQ(a.positions.size(), 24u);
    EXPECT_EQ(a.indices.size(), 36u);

    for (size_t i = 0; i < a.positions.size(); i++) {
        EXPECT_NEAR(std::abs(a.positions[i].x), 0.5f, 1e-5f);
        EXPECT_NEAR(std::abs(a.positions[i].y), 1.0f, 1e-5f);
        EXPECT_NEAR(std::abs(a.positions[i].z), 1.5f, 1e-5f);
        // The normal points out of the face the vertex is on
        EXPECT_GT(dot(a.normals[i], a.positions[i]), 0.0f);
    }
}

TEST(PrimitiveMeshTest, SphereIsWellFormed)
{
    expectWellFormed(PrimitiveMesh::generateSphereArrays(2.0f, 16, 8));
}

TEST(PrimitiveMeshTest, SphereCountsAndRadius)
{
    const uint32_t segments = 16;
    const uint32_t rings = 8;
    const auto packed = PrimitiveMesh::generateSphereArrays(2.0f, segments, rings);
    const Arrays a = unpack(packed);
    EXPECT_EQ(a.positions.size(), (segments + 1u) * (rings + 1u));
    // Two triangles per quad, minus one per quad in the pole rings
    EXPECT_EQ(a.indices.size(), (segments * rings * 2u - segments * 2u) * 3u);

    for (size_t i = 0; i < a.positions.size(); i++) {
        EXPECT_NEAR(length(a.positions[i]), 2.0f, 1e-4f);
        EXPECT_NEAR(dot(a.normals[i], a.positions[i] * 0.5f), 1.0f, 1e-4f);
    }
}

TEST(PrimitiveMeshTest, SphereClampsTooFewSegments)
{
    expectWellFormed(PrimitiveMesh::generateSphereArrays(1.0f, 0, 0));
    const auto packed = PrimitiveMesh::generateSphereArrays(1.0f, 0, 0);
    EXPECT_EQ(unpack(packed).positions.size(), 4u * 3u);
}

TEST(PrimitiveMeshTest, CreateBoxMakesOneSubMeshLoad)
{
    // No GPU buffers are made until createSubMeshBuffers(), so this needs no Engine
    Ref<Mesh> mesh = PrimitiveMesh::createBox(vec3(1.0f));
    ASSERT_NE(mesh.ptr(), nullptr);
    EXPECT_EQ(mesh->getSubMeshCount(), 0);
}

TEST(PrimitiveMeshTest, CylinderIsWellFormed)
{
    expectWellFormed(PrimitiveMesh::generateCylinderArrays(0.5f, 2.0f, 16, 3, true));
    expectWellFormed(PrimitiveMesh::generateCylinderArrays(0.5f, 2.0f, 16, 3, false));
}

TEST(PrimitiveMeshTest, CylinderCountsAndExtent)
{
    const uint32_t segments = 16;
    const uint32_t heightSegments = 3;

    {
        const auto packed =
            PrimitiveMesh::generateCylinderArrays(0.5f, 2.0f, segments, heightSegments, false);
        const Arrays a = unpack(packed);
        EXPECT_EQ(a.positions.size(), (segments + 1u) * (heightSegments + 1u));
        EXPECT_EQ(a.indices.size(), segments * heightSegments * 6u);
    }

    const auto packed =
        PrimitiveMesh::generateCylinderArrays(0.5f, 2.0f, segments, heightSegments, true);
    const Arrays a = unpack(packed);
    // Each cap adds a center and a ring of vertices, and one triangle per segment
    EXPECT_EQ(a.positions.size(), (segments + 1u) * (heightSegments + 1u) + 2u * (segments + 1u));
    EXPECT_EQ(a.indices.size(), segments * heightSegments * 6u + 2u * segments * 3u);

    for (size_t i = 0; i < a.positions.size(); i++) {
        const vec3& p = a.positions[i];
        EXPECT_LE(std::abs(p.y), 1.0f + 1e-5f);
        EXPECT_LE(std::sqrt(p.x * p.x + p.z * p.z), 0.5f + 1e-5f);
        if (a.normals[i].y == 0.0f) {
            // Side vertices are on the surface
            EXPECT_NEAR(std::sqrt(p.x * p.x + p.z * p.z), 0.5f, 1e-5f);
        }
        else {
            // Cap vertices are on the cap facing their normal
            EXPECT_FLOAT_EQ(p.y, a.normals[i].y);
        }
    }
}

TEST(PrimitiveMeshTest, CylinderClampsTooFewSegments)
{
    const auto packed = PrimitiveMesh::generateCylinderArrays(1.0f, 1.0f, 0, 0, true);
    expectWellFormed(packed);
    EXPECT_EQ(unpack(packed).positions.size(), 4u * 2u + 2u * 4u);
}

TEST(PrimitiveMeshTest, TorusIsWellFormed)
{
    expectWellFormed(PrimitiveMesh::generateTorusArrays(1.0f, 0.25f, 24, 12));
}

TEST(PrimitiveMeshTest, TorusCountsAndShape)
{
    const uint32_t ringSegments = 24;
    const uint32_t tubeSegments = 12;
    const float majorRadius = 1.0f;
    const float minorRadius = 0.25f;
    const auto packed =
        PrimitiveMesh::generateTorusArrays(majorRadius, minorRadius, ringSegments, tubeSegments);
    const Arrays a = unpack(packed);
    EXPECT_EQ(a.positions.size(), (ringSegments + 1u) * (tubeSegments + 1u));
    EXPECT_EQ(a.indices.size(), ringSegments * tubeSegments * 6u);

    for (size_t i = 0; i < a.positions.size(); i++) {
        const vec3& p = a.positions[i];
        // Every vertex is minorRadius from the circle through the middle of the tube, and its
        // normal points away from that circle
        const vec3 tubeCenter = normalize(vec3(p.x, 0.0f, p.z)) * majorRadius;
        EXPECT_NEAR(length(p - tubeCenter), minorRadius, 1e-5f);
        EXPECT_NEAR(dot(a.normals[i], (p - tubeCenter) * (1.0f / minorRadius)), 1.0f, 1e-4f);
    }
}

TEST(PrimitiveMeshTest, TorusClampsTooFewSegments)
{
    const auto packed = PrimitiveMesh::generateTorusArrays(1.0f, 0.25f, 0, 0);
    expectWellFormed(packed);
    EXPECT_EQ(unpack(packed).positions.size(), 4u * 4u);
}

TEST(PrimitiveMeshTest, GridCountsAndExtent)
{
    GridMeshParams params;
    params.cellSize = 0.5f;
    params.cellsX = 4;
    params.cellsZ = 2;
    const auto packed = PrimitiveMesh::generateGridArrays(params);
    const auto& positions = std::get<PackedVec3Array>(packed[Mesh::ArrayType::ArrayVertex]);
    const auto& colors = std::get<PackedVec4Array>(packed[Mesh::ArrayType::ArrayColor]);
    const auto& indices = std::get<PackedUint32Array>(packed[Mesh::ArrayType::ArrayIndex]);

    // 2 * cells + 1 lines in each direction, with two vertices each
    const size_t lineCount = (2u * 4u + 1u) + (2u * 2u + 1u);
    ASSERT_EQ(positions.size(), lineCount * 2u);
    ASSERT_EQ(colors.size(), positions.size());
    ASSERT_EQ(indices.size(), positions.size());

    for (size_t i = 0; i < indices.size(); i += 2) {
        ASSERT_LT(indices[i], positions.size());
        ASSERT_LT(indices[i + 1], positions.size());
        const vec3& from = positions[indices[i]];
        const vec3& to = positions[indices[i + 1]];
        EXPECT_FLOAT_EQ(from.y, 0.0f);
        EXPECT_FLOAT_EQ(to.y, 0.0f);

        // Every line spans the whole grid along X or along Z
        const vec3 span = to - from;
        if (span.z == 0.0f) {
            EXPECT_FLOAT_EQ(span.x, 4.0f);
            EXPECT_LE(std::abs(from.z), 1.0f);
        }
        else {
            EXPECT_FLOAT_EQ(span.x, 0.0f);
            EXPECT_FLOAT_EQ(span.z, 2.0f);
            EXPECT_LE(std::abs(from.x), 2.0f);
        }
    }
}

TEST(PrimitiveMeshTest, GridLineColors)
{
    // The red channel tells the kinds of line apart
    GridMeshParams params;
    params.cellsX = 4;
    params.cellsZ = 4;
    params.majorInterval = 2;
    params.color = vec4(0.1f, 0.0f, 0.0f, 1.0f);
    params.majorColor = vec4(0.2f, 0.0f, 0.0f, 1.0f);
    params.axisColorX = vec4(0.3f, 0.0f, 0.0f, 1.0f);
    params.axisColorZ = vec4(0.4f, 0.0f, 0.0f, 1.0f);

    const auto countLines = [&params](float red) {
        const auto packed = PrimitiveMesh::generateGridArrays(params);
        const auto& colors = std::get<PackedVec4Array>(packed[Mesh::ArrayType::ArrayColor]);
        size_t count = 0;
        for (const vec4& color : colors) {
            count += (color.x == red) ? 1 : 0;
        }
        return count / 2;
    };

    EXPECT_EQ(countLines(0.3f), 1u);
    EXPECT_EQ(countLines(0.4f), 1u);
    EXPECT_EQ(countLines(0.2f), 8u); // +-2 and +-4 in both directions
    EXPECT_EQ(countLines(0.1f), 8u); // +-1 and +-3 in both directions

    params.majorInterval = 0;
    EXPECT_EQ(countLines(0.2f), 0u);
    EXPECT_EQ(countLines(0.1f), 16u);
}

TEST(PrimitiveMeshTest, GridClampsZeroCells)
{
    GridMeshParams params;
    params.cellsX = 0;
    params.cellsZ = 0;
    const auto packed = PrimitiveMesh::generateGridArrays(params);
    EXPECT_EQ(std::get<PackedVec3Array>(packed[Mesh::ArrayType::ArrayVertex]).size(), 6u * 2u);
}
