// SPDX-License-Identifier: MIT
#pragma once

#include "ChessGame.h"

#include <ocf/math/vec2.h>
#include <ocf/math/vec3.h>

#include <cstdint>
#include <vector>

struct PieceVertex {
    ocf::math::vec3 position;
    ocf::math::vec3 normal;
    /** How chess_piece.vert bends the piece: x is the angle per height, y is a PieceShape. */
    ocf::math::vec2 deform;
};

struct PieceMeshData {
    std::vector<PieceVertex> vertices;
    std::vector<uint32_t> indices;

    float height = 0.0f;
    float radius = 0.0f; ///< Largest distance to the axis, at rest
};

struct BoardVertex {
    ocf::math::vec3 position;
    ocf::math::vec3 normal;
    ocf::math::vec2 uv;
};

struct BoardMeshData {
    std::vector<BoardVertex> vertices;
    std::vector<uint32_t> indices;
};

/**
 * Pieces are squashed and stretched by a phase from 0 (low and bulgy) to pi (tall and thin).
 * This is the one at rest.
 */
constexpr float REST_PHASE = 3.14159265f * 7.0f / 16.0f;

/** The factor on the height of a piece at a phase. */
float getHeightScale(float phase);

PieceMeshData createPieceMeshData(PieceType type);

/** The squares of one color. The far left one is white. */
BoardMeshData createSquaresMeshData(PieceColor color);

/** A single quad below all squares. */
BoardMeshData createBasePlaneMeshData();

BoardMeshData createBorderMeshData();
