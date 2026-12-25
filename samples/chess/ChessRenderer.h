// SPDX-License-Identifier: MIT
#pragma once

#include "ChessGame.h"
#include "ChessMeshData.h"

#include <ocf/rhi/Handle.h>
#include <ocf/scene/Component.h>

#include <array>
#include <span>

namespace ocf {
class Engine;
class IndexBuffer;
class Material;
class MaterialInstance;
class Texture;
class VertexBuffer;
} // namespace ocf

/** @brief The GPU resources shared by the board and all pieces. */
class ChessResources {
public:
    explicit ChessResources(ocf::Engine& engine);
    ~ChessResources();

    ChessResources(const ChessResources&) = delete;
    ChessResources& operator=(const ChessResources&) = delete;

    float getPieceHeight(PieceType type) const { return getPieceMesh(type).height; }
    float getPieceRadius(PieceType type) const { return getPieceMesh(type).radius; }

private:
    friend class BoardRenderer;
    friend class PieceRenderer;

    static constexpr size_t PIECE_TYPE_COUNT = 6;

    struct Mesh {
        ocf::VertexBuffer* vertexBuffer = nullptr;
        ocf::IndexBuffer* indexBuffer = nullptr;
    };

    struct PieceMesh : Mesh {
        float height = 0.0f;
        float radius = 0.0f;
    };

    PieceMesh createPieceMesh(PieceType type);
    Mesh createBoardMesh(const BoardMeshData& data);
    ocf::IndexBuffer* createIndexBuffer(std::span<const uint32_t> indices);
    void destroyMesh(Mesh& mesh);
    void createMaterials();
    void createTextures();
    void createPipelines();

    const PieceMesh& getPieceMesh(PieceType type) const
    {
        return m_pieceMeshes[static_cast<size_t>(type)];
    }

    ocf::Engine& m_engine;

    std::array<PieceMesh, PIECE_TYPE_COUNT> m_pieceMeshes; // Indexed by PieceType
    Mesh m_basePlaneMesh;
    Mesh m_borderMesh;
    Mesh m_whiteSquaresMesh;
    Mesh m_blackSquaresMesh;

    ocf::Texture* m_whiteTexture = nullptr;
    ocf::Texture* m_blackTexture = nullptr;
    ocf::Texture* m_borderTexture = nullptr;

    ocf::Material* m_pieceMaterial = nullptr;
    ocf::Material* m_boardMaterial = nullptr;

    ocf::rhi::PipelineHandle m_piecePipeline;
    ocf::rhi::PipelineHandle m_mirroredPiecePipeline;
    ocf::rhi::PipelineHandle m_basePlanePipeline;
    ocf::rhi::PipelineHandle m_borderPipeline;
    ocf::rhi::PipelineHandle m_squaresPipeline;
};

/**
 * @brief Draws the board.
 *
 * The squares are half transparent and show the reflected pieces below, or a white plane that is
 * always behind them. That plane is drawn without depth, so add this before any PieceRenderer.
 */
class BoardRenderer : public ocf::Component {
public:
    /** resources must outlive the drawing of this component. */
    explicit BoardRenderer(ChessResources& resources);
    ~BoardRenderer() override;

    void setTextured(bool textured);

private:
    std::array<ocf::MaterialInstance*, 3> m_texturedMaterials = {}; // Owned by the material
};

/** @brief Draws one piece. It is squashed and stretched in the vertex shader. */
class PieceRenderer : public ocf::Component {
public:
    /**
     * resources must outlive the drawing of this component. A mirrored piece is a reflection in
     * the board, and its node must have a mirroring world matrix.
     */
    PieceRenderer(ChessResources& resources, PieceType type, PieceColor color, bool mirrored);
    ~PieceRenderer() override;

    /** phase is from 0 (squashed) to pi (stretched). At rest it is REST_PHASE. */
    void setPhase(float phase);

private:
    ocf::MaterialInstance* m_materialInstance = nullptr; // Owned by the material
};
