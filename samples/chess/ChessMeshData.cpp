// SPDX-License-Identifier: MIT
// Ported from the GLUT chess demo (chess.c).

/*
 * chess.c - part of the chess demo in the glut distribution.
 *
 * (C) Henk Kok (kok@wins.uva.nl)
 *
 * This file can be freely copied, changed, redistributed, etc. as long as
 * this copyright notice stays intact.
 */
#include "ChessMeshData.h"

#include <ocf/math/geometric.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <span>
#include <utility>

using namespace ocf;
using math::vec2;
using math::vec3;

namespace {

constexpr float PI = 3.14159265f;

// The profiles are (radius or depth, height) in this unit
constexpr float UNIT = 1.0f / 4.2f;

// Segments around the axis, a multiple of 8 for the battlements of the rook. The demo has 8.
constexpr int SEGMENTS = 32;

// The first point of a profile only gives the height that the deformation refers to, and the last
// one repeats its predecessor. A repeated point is a hard edge.
constexpr vec2 PAWN[] = {
    {-0.04f, 3.0f}, {0.0f, 0.0f},   {0.0f, 0.0f},   {0.0f, 0.0f},   {0.0f, 0.0f},   {0.0f, 0.0f},
    {0.0f, 0.0f},   {0.0f, 0.0f},   {0.2f, 2.0f},   {0.56f, 1.9f},  {0.56f, 1.8f},  {0.3f, 1.8f},
    {0.3f, 1.8f},   {0.52f, 1.03f}, {0.52f, 1.03f}, {0.55f, 1.03f}, {0.55f, 1.03f}, {0.67f, 0.67f},
    {0.94f, 0.45f}, {0.94f, 0.3f},  {0.84f, 0.3f},  {0.84f, 0.15f}, {0.94f, 0.15f}, {0.94f, 0.0f},
    {0.94f, 0.0f},  {0.0f, 0.0f},   {0.0f, 0.0f},
};
constexpr vec2 ROOK[] = {
    {-0.04f, 3.0f}, {0.0f, 3.0f},  {0.6f, 3.0f},  {0.6f, 3.0f},   {0.6f, 3.2f},   {0.6f, 3.2f},
    {0.8f, 3.2f},   {0.8f, 3.2f},  {0.8f, 3.2f},  {0.6f, 2.7f},   {0.6f, 2.7f},   {0.55f, 2.7f},
    {0.55f, 2.7f},  {0.7f, 1.2f},  {0.7f, 1.2f},  {0.73f, 1.2f},  {0.73f, 1.2f},  {0.85f, 0.85f},
    {1.05f, 0.5f},  {1.05f, 0.5f}, {1.05f, 0.3f}, {0.95f, 0.35f}, {0.95f, 0.15f}, {1.05f, 0.15f},
    {1.05f, 0.0f},  {1.05f, 0.0f}, {0.0f, 0.0f},  {0.0f, 0.0f},
};
constexpr vec2 KNIGHT[] = {
    {-0.04f, 1.95f}, {0.2f, 1.95f},  {0.2f, 1.95f}, {0.2f, 1.55f},  {0.2f, 1.55f},
    {0.65f, 1.55f},  {0.65f, 1.55f}, {0.7f, 1.4f},  {0.7f, 1.1f},   {0.85f, 0.85f},
    {1.05f, 0.5f},   {1.05f, 0.5f},  {1.05f, 0.3f}, {0.95f, 0.35f}, {0.95f, 0.15f},
    {1.05f, 0.15f},  {1.05f, 0.0f},  {1.05f, 0.0f}, {0.0f, 0.0f},   {0.0f, 0.0f},
};
constexpr vec2 KNIGHT_HEAD[] = {
    {0.0f, 1.6f},   {0.5f, 1.6f},   {0.5f, 1.6f},   {0.8f, 2.8f},   {0.87f, 3.0f},  {0.55f, 3.5f},
    {0.0f, 4.0f},   {-0.3f, 4.3f},  {-0.3f, 4.3f},  {-0.5f, 3.85f}, {-0.5f, 3.85f}, {-0.85f, 3.5f},
    {-0.85f, 3.5f}, {-0.85f, 3.2f}, {-0.85f, 3.2f}, {-0.2f, 3.0f},  {-0.2f, 3.0f},  {-0.45f, 2.5f},
    {-0.8f, 2.35f}, {-0.8f, 2.35f}, {-0.65f, 1.6f}, {0.0f, 1.6f},
};
constexpr vec2 BISHOP[] = {
    {-0.2f, 4.7f},  {0.0f, 4.6f},   {0.25f, 4.45f}, {0.15f, 4.35f}, {0.15f, 4.35f}, {0.5f, 3.9f},
    {0.64f, 3.5f},  {0.45f, 3.1f},  {0.45f, 3.1f},  {0.58f, 3.05f}, {0.45f, 3.0f},  {0.45f, 3.0f},
    {0.45f, 2.7f},  {0.45f, 2.7f},  {0.56f, 2.65f}, {0.52f, 2.6f},  {0.52f, 2.6f},  {0.7f, 2.5f},
    {0.74f, 2.45f}, {0.7f, 2.4f},   {0.3f, 2.3f},   {0.3f, 2.3f},   {0.5f, 1.15f},  {0.5f, 1.15f},
    {0.55f, 1.15f}, {0.55f, 1.15f}, {0.85f, 0.85f}, {1.05f, 0.5f},  {1.05f, 0.5f},  {1.05f, 0.3f},
    {0.95f, 0.35f}, {0.95f, 0.15f}, {1.05f, 0.15f}, {1.05f, 0.0f},  {1.05f, 0.0f},  {0.0f, 0.0f},
    {0.0f, 0.0f},
};
constexpr vec2 KING[] = {
    {-0.2f, 5.6f},   {0.0f, 5.6f},    {0.3f, 5.6f},   {0.55f, 5.4f},   {0.85f, 5.4f},
    {0.554f, 4.35f}, {0.554f, 4.35f}, {0.65f, 4.25f}, {0.55f, 4.15f},  {0.55f, 4.15f},
    {0.55f, 3.9f},   {0.551f, 3.9f},  {0.75f, 3.65f}, {0.75f, 3.651f}, {0.751f, 3.651f},
    {0.92f, 3.55f},  {0.5f, 3.45f},   {0.5f, 3.45f},  {0.5f, 3.4f},    {0.65f, 1.6f},
    {0.7f, 1.6f},    {0.75f, 1.6f},   {1.15f, 0.85f}, {1.2f, 0.8f},    {1.2f, 0.5f},
    {1.2f, 0.5f},    {1.1f, 0.4f},    {1.2f, 0.3f},   {1.2f, 0.3f},    {1.2f, 0.0f},
    {1.2f, 0.0f},    {0.0f, 0.0f},    {0.0f, 0.0f},
};
constexpr vec2 KING_CROSS_UPRIGHT[] = {
    {0.0f, 5.4f},  {0.2f, 5.4f},  {0.2f, 5.4f},  {0.2f, 7.0f},  {0.2f, 7.0f},
    {-0.2f, 7.0f}, {-0.2f, 7.0f}, {-0.2f, 5.4f}, {-0.2f, 5.4f}, {0.0f, 5.4f},
};
constexpr vec2 KING_CROSS_BAR[] = {
    {0.0f, 6.1f},  {0.7f, 6.1f},  {0.7f, 6.1f},  {0.7f, 6.5f},  {0.7f, 6.5f},
    {-0.7f, 6.5f}, {-0.7f, 6.5f}, {-0.7f, 6.1f}, {-0.7f, 6.1f}, {0.0f, 6.1f},
};
constexpr vec2 QUEEN[] = {
    {-0.2f, 6.0f},  {0.0f, 6.0f},    {0.3f, 5.85f},    {0.2f, 5.7f},    {0.3f, 5.6f},
    {0.301f, 5.6f}, {0.55f, 5.4f},   {0.55f, 5.4f},    {0.85f, 5.4f},   {0.8f, 5.4f},
    {0.8f, 5.0f},   {0.8f, 5.0f},    {0.65f, 4.75f},   {0.554f, 4.35f}, {0.554f, 4.35f},
    {0.65f, 4.25f}, {0.55f, 4.15f},  {0.55f, 4.15f},   {0.55f, 3.9f},   {0.551f, 3.9f},
    {0.75f, 3.65f}, {0.75f, 3.651f}, {0.751f, 3.651f}, {0.92f, 3.55f},  {0.5f, 3.45f},
    {0.5f, 3.4f},   {0.65f, 1.6f},   {0.7f, 1.6f},     {0.75f, 1.6f},   {1.15f, 0.85f},
    {1.2f, 0.8f},   {1.2f, 0.5f},    {1.2f, 0.5f},     {1.1f, 0.4f},    {1.2f, 0.3f},
    {1.2f, 0.3f},   {1.2f, 0.0f},    {1.2f, 0.0f},     {0.0f, 0.0f},    {0.0f, 0.0f},
};

// How chess_piece.vert scales the horizontal axes
enum class PieceShape {
    Revolved = 0,
    ExtrudedX = 1,
    ExtrudedZ = 2,
};

class PieceBuilder {
public:
    void addTriangle(const PieceVertex& a, const PieceVertex& b, const PieceVertex& c)
    {
        const vec3 normal = math::cross(b.position - a.position, c.position - a.position);
        if (math::dot(normal, normal) < 1e-14f) {
            return; // Where a profile touches the axis
        }
        // Counter-clockwise seen from outside
        const bool flip = math::dot(normal, a.normal + b.normal + c.normal) < 0.0f;
        const auto first = static_cast<uint32_t>(m_mesh.vertices.size());
        m_mesh.vertices.insert(m_mesh.vertices.end(), {a, flip ? c : b, flip ? b : c});
        m_mesh.indices.insert(m_mesh.indices.end(), {first, first + 1, first + 2});
    }

    void addQuad(const PieceVertex& a, const PieceVertex& b, const PieceVertex& c,
                 const PieceVertex& d)
    {
        addTriangle(a, b, c);
        addTriangle(a, c, d);
    }

    void addRevolved(std::span<const vec2> profile);
    void addExtruded(std::span<const vec2> profile, float halfWidth, PieceShape shape);
    void addBattlements(float referenceHeight);

    PieceMeshData finish();

private:
    PieceMeshData m_mesh;
};

// A part of a profile between two points, with the normals at its ends
struct Segment {
    vec2 start;
    vec2 end;
    vec2 startNormal;
    vec2 endNormal;
};

vec2 getNormal(const vec2& start, const vec2& end)
{
    const vec2 d = end - start;
    return math::normalize(vec2(-d.y, d.x));
}

/** Normals point to the left of the direction of the points. */
std::vector<Segment> createSegments(std::span<const vec2> points, bool closed)
{
    std::vector<vec2> corners;
    std::vector<bool> hard;
    const auto isSame = [](const vec2& a, const vec2& b) { return math::length(b - a) < 0.002f; };
    for (const vec2& point : points) {
        if (!corners.empty() && isSame(corners.back(), point)) {
            hard.back() = true;
        }
        else {
            corners.push_back(point);
            hard.push_back(false);
        }
    }

    const size_t count = closed ? corners.size() : corners.size() - 1;
    std::vector<Segment> segments(count);
    for (size_t i = 0; i < count; i++) {
        const vec2 start = corners[i];
        const vec2 end = corners[(i + 1) % corners.size()];
        const vec2 normal = getNormal(start, end);
        segments[i] = {start, end, normal, normal};
    }
    // Smooth the other corners, unless they are too sharp for it
    for (size_t i = closed ? 0 : 1; i < count; i++) {
        Segment& before = segments[(i + count - 1) % count];
        Segment& after = segments[i];
        const vec2 normalBefore = getNormal(before.start, before.end);
        const vec2 normalAfter = getNormal(after.start, after.end);
        if (!hard[i] && math::dot(normalBefore, normalAfter) > 0.2f) {
            before.endNormal = after.startNormal = math::normalize(normalBefore + normalAfter);
        }
    }
    return segments;
}

/** Cuts off corners until a triangle is left. The outline is counter-clockwise. */
std::vector<std::array<vec2, 3>> triangulate(std::vector<vec2> outline)
{
    const auto cross = [](const vec2& a, const vec2& b, const vec2& c) {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    };

    std::vector<std::array<vec2, 3>> triangles;
    while (outline.size() >= 3) {
        const size_t count = outline.size();
        size_t corner = 0;
        for (; corner < count; corner++) {
            const vec2& a = outline[(corner + count - 1) % count];
            const vec2& b = outline[corner];
            const vec2& c = outline[(corner + 1) % count];
            const bool containsPoint = std::ranges::any_of(outline, [&](const vec2& p) {
                return cross(a, b, p) > 0.0f && cross(b, c, p) > 0.0f && cross(c, a, p) > 0.0f;
            });
            if (cross(a, b, c) > 0.0f && !containsPoint) {
                triangles.push_back({a, b, c});
                break;
            }
        }
        if (corner == count) {
            break; // Not a simple polygon
        }
        outline.erase(outline.begin() + static_cast<std::ptrdiff_t>(corner));
    }
    return triangles;
}

void PieceBuilder::addRevolved(std::span<const vec2> profile)
{
    const vec2 deform(PI / (profile.front().y * UNIT), static_cast<float>(PieceShape::Revolved));
    const auto makeVertex = [&](const vec2& point, const vec2& normal, int segment) {
        const float angle = static_cast<float>(segment % SEGMENTS) * 2.0f * PI / SEGMENTS;
        const float c = std::cos(angle);
        const float s = std::sin(angle);
        return PieceVertex{vec3(c * point.x, point.y, s * point.x) * UNIT,
                           vec3(c * normal.x, normal.y, s * normal.x), deform};
    };

    // From top to bottom, so the outside is on the left
    for (const Segment& segment : createSegments(profile.subspan(1, profile.size() - 2), false)) {
        for (int i = 0; i < SEGMENTS; i++) {
            addQuad(makeVertex(segment.start, segment.startNormal, i),
                    makeVertex(segment.end, segment.endNormal, i),
                    makeVertex(segment.end, segment.endNormal, i + 1),
                    makeVertex(segment.start, segment.startNormal, i + 1));
        }
    }
}

void PieceBuilder::addExtruded(std::span<const vec2> profile, float halfWidth, PieceShape shape)
{
    const vec2 deform(PI / (profile.front().y * UNIT), static_cast<float>(shape));
    const auto makeVertex = [&](const vec2& point, float side, const vec3& normal) {
        // The profile is along Z; a quarter turn puts it along X
        const vec3 position(side * halfWidth, point.y * UNIT, point.x * UNIT);
        if (shape == PieceShape::ExtrudedZ) {
            return PieceVertex{vec3(position.z, position.y, -position.x),
                               vec3(normal.z, normal.y, -normal.x), deform};
        }
        return PieceVertex{position, normal, deform};
    };

    // The first and the last point are in the middle of the bottom edge
    const std::vector<Segment> segments =
        createSegments(profile.subspan(1, profile.size() - 2), true);
    for (const Segment& segment : segments) {
        // Counter-clockwise, so the outside is on the right
        const vec3 start(0.0f, -segment.startNormal.y, -segment.startNormal.x);
        const vec3 end(0.0f, -segment.endNormal.y, -segment.endNormal.x);
        addQuad(makeVertex(segment.start, 1.0f, start), makeVertex(segment.end, 1.0f, end),
                makeVertex(segment.end, -1.0f, end), makeVertex(segment.start, -1.0f, start));
    }

    std::vector<vec2> outline;
    for (const Segment& segment : segments) {
        outline.push_back(segment.start);
    }
    for (const auto& triangle : triangulate(std::move(outline))) {
        for (const float side : {-1.0f, 1.0f}) {
            const vec3 normal(side, 0.0f, 0.0f);
            addTriangle(makeVertex(triangle[0], side, normal),
                        makeVertex(triangle[1], side, normal),
                        makeVertex(triangle[2], side, normal));
        }
    }
}

void PieceBuilder::addBattlements(float referenceHeight)
{
    constexpr float INNER = 0.6f;
    constexpr float OUTER = 0.8f;
    constexpr float BOTTOM = 3.2f;
    constexpr float TOP = 3.4f;
    constexpr int WIDTH = SEGMENTS / 8;

    const vec2 deform(PI / (referenceHeight * UNIT), static_cast<float>(PieceShape::Revolved));
    const auto direction = [](int segment) {
        const float angle = static_cast<float>(segment % SEGMENTS) * 2.0f * PI / SEGMENTS;
        return vec3(std::cos(angle), 0.0f, std::sin(angle));
    };
    const auto makeVertex = [&](int segment, float radius, float height, const vec3& normal) {
        vec3 position = direction(segment) * radius;
        position.y = height;
        return PieceVertex{position * UNIT, normal, deform};
    };

    for (int first = WIDTH; first < SEGMENTS; first += WIDTH * 2) {
        for (int i = first; i < first + WIDTH; i++) {
            const vec3 a = direction(i);
            const vec3 b = direction(i + 1);
            const vec3 up(0.0f, 1.0f, 0.0f);
            addQuad(makeVertex(i, OUTER, BOTTOM, a), makeVertex(i, OUTER, TOP, a),
                    makeVertex(i + 1, OUTER, TOP, b), makeVertex(i + 1, OUTER, BOTTOM, b));
            addQuad(makeVertex(i, INNER, BOTTOM, a * -1.0f), makeVertex(i, INNER, TOP, a * -1.0f),
                    makeVertex(i + 1, INNER, TOP, b * -1.0f),
                    makeVertex(i + 1, INNER, BOTTOM, b * -1.0f));
            addQuad(makeVertex(i, INNER, TOP, up), makeVertex(i, OUTER, TOP, up),
                    makeVertex(i + 1, OUTER, TOP, up), makeVertex(i + 1, INNER, TOP, up));
        }
        for (const bool isEnd : {false, true}) {
            const int i = isEnd ? first + WIDTH : first;
            const vec3 d = direction(i);
            const vec3 normal = vec3(-d.z, 0.0f, d.x) * (isEnd ? 1.0f : -1.0f);
            addQuad(makeVertex(i, INNER, BOTTOM, normal), makeVertex(i, OUTER, BOTTOM, normal),
                    makeVertex(i, OUTER, TOP, normal), makeVertex(i, INNER, TOP, normal));
        }
    }
}

PieceMeshData PieceBuilder::finish()
{
    const float restCos = std::cos(REST_PHASE);
    for (const PieceVertex& vertex : m_mesh.vertices) {
        m_mesh.height = std::max(m_mesh.height, vertex.position.y);
        if (vertex.deform.y == static_cast<float>(PieceShape::Revolved)) {
            const float scale =
                1.0f + std::sin(vertex.position.y * vertex.deform.x) * restCos * 0.7f;
            const float radius = math::length(vec2(vertex.position.x, vertex.position.z));
            m_mesh.radius = std::max(m_mesh.radius, radius * scale);
        }
    }
    return std::move(m_mesh);
}

template <size_t N>
std::array<vec2, N> scaleProfile(const vec2 (&profile)[N], const vec2& scale)
{
    std::array<vec2, N> result;
    for (size_t i = 0; i < N; i++) {
        result[i] = vec2(profile[i].x * scale.x, profile[i].y * scale.y);
    }
    return result;
}

void addQuad(BoardMeshData& mesh, const std::array<vec3, 4>& corners,
             const std::array<vec2, 4>& uvs, const vec3& normal)
{
    const vec3 cross = math::cross(corners[1] - corners[0], corners[2] - corners[0]);
    const bool flip = math::dot(cross, normal) < 0.0f;
    const auto first = static_cast<uint32_t>(mesh.vertices.size());
    for (size_t i = 0; i < 4; i++) {
        // The edge of the first square is at -0.5
        mesh.vertices.push_back({corners[i] - vec3(0.5f, 0.0f, 0.5f), normal, uvs[i]});
    }
    for (const uint32_t i : {0, 1, 2, 0, 2, 3}) {
        mesh.indices.push_back(first + (flip ? 3 - i : i));
    }
}

} // namespace

float getHeightScale(float phase)
{
    return 1.0f - std::cos(phase) / 3.0f;
}

PieceMeshData createPieceMeshData(PieceType type)
{
    PieceBuilder builder;
    switch (type) {
    case PieceType::Pawn: {
        // The first points after the reference are replaced by a sphere
        auto profile = scaleProfile(PAWN, vec2(1.0f, 1.0f));
        for (int i = 0; i < 7; i++) {
            const float angle = static_cast<float>(i) * PI / 8.0f;
            profile[i + 1] = vec2(std::sin(angle) * 0.56f, std::cos(angle) * 0.56f + 2.44f);
        }
        profile[8] = profile[7];
        builder.addRevolved(profile);
        break;
    }
    case PieceType::Rook:
        builder.addRevolved(ROOK);
        builder.addBattlements(ROOK[0].y);
        break;
    case PieceType::Knight:
        builder.addRevolved(KNIGHT);
        builder.addExtruded(KNIGHT_HEAD, 0.08f, PieceShape::ExtrudedX);
        break;
    case PieceType::Bishop:
        builder.addRevolved(BISHOP);
        break;
    case PieceType::King:
        builder.addRevolved(scaleProfile(KING, vec2(0.95f, 1.05f)));
        builder.addExtruded(scaleProfile(KING_CROSS_UPRIGHT, vec2(1.05f, 1.05f)), 0.05f,
                            PieceShape::ExtrudedZ);
        builder.addExtruded(scaleProfile(KING_CROSS_BAR, vec2(1.05f, 1.05f)), 0.05f,
                            PieceShape::ExtrudedZ);
        break;
    case PieceType::Queen:
        builder.addRevolved(QUEEN);
        break;
    }
    return builder.finish();
}

BoardMeshData createSquaresMeshData(PieceColor color)
{
    BoardMeshData mesh;
    for (int x = 0; x < 8; x++) {
        for (int z = 0; z < 8; z++) {
            if ((x + z) % 2 != (color == PieceColor::White ? 0 : 1)) {
                continue;
            }
            const auto left = static_cast<float>(x);
            const auto back = static_cast<float>(z);
            const vec2 uv(0.2f * left, 0.2f * back);
            addQuad(mesh,
                    {vec3(left, 0.0f, back), vec3(left + 1.0f, 0.0f, back),
                     vec3(left + 1.0f, 0.0f, back + 1.0f), vec3(left, 0.0f, back + 1.0f)},
                    {uv, uv + vec2(0.17f, 0.0f), uv + vec2(0.17f, 0.17f), uv + vec2(0.0f, 0.17f)},
                    vec3(0.0f, 1.0f, 0.0f));
        }
    }
    return mesh;
}

BoardMeshData createBasePlaneMeshData()
{
    BoardMeshData mesh;
    addQuad(mesh,
            {vec3(0.0f, 0.0f, 0.0f), vec3(8.0f, 0.0f, 0.0f), vec3(8.0f, 0.0f, 8.0f),
             vec3(0.0f, 0.0f, 8.0f)},
            {}, vec3(0.0f, 1.0f, 0.0f));
    return mesh;
}

BoardMeshData createBorderMeshData()
{
    constexpr float TOP = 0.08f;
    constexpr float BOTTOM = -0.08f;
    const std::array<vec2, 4> uvs = {vec2(0.0f, 0.0f), vec2(0.6f, 0.0f), vec2(0.6f, 0.6f),
                                     vec2(0.0f, 0.6f)};
    const vec2 inner[] = {{0.0f, 0.0f}, {8.0f, 0.0f}, {8.0f, 8.0f}, {0.0f, 8.0f}};
    const vec2 outer[] = {{-0.5f, -0.5f}, {8.5f, -0.5f}, {8.5f, 8.5f}, {-0.5f, 8.5f}};
    const vec3 outward[] = {
        {0.0f, 0.0f, -1.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, {-1.0f, 0.0f, 0.0f}};
    const auto at = [](const vec2& p, float y) { return vec3(p.x, y, p.y); };

    BoardMeshData mesh;
    for (int i = 0; i < 4; i++) {
        const int next = (i + 1) % 4;
        addQuad(mesh,
                {at(inner[i], TOP), at(inner[next], TOP), at(outer[next], TOP), at(outer[i], TOP)},
                uvs, vec3(0.0f, 1.0f, 0.0f));
        // Down to the squares only: anything below would show through them
        addQuad(
            mesh,
            {at(inner[i], TOP), at(inner[next], TOP), at(inner[next], 0.0f), at(inner[i], 0.0f)},
            {uvs[0], uvs[1], vec2(0.6f, 0.3f), vec2(0.0f, 0.3f)}, outward[i] * -1.0f);
        addQuad(mesh,
                {at(outer[i], TOP), at(outer[next], TOP), at(outer[next], BOTTOM),
                 at(outer[i], BOTTOM)},
                uvs, outward[i]);
    }
    return mesh;
}
