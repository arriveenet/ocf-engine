// SPDX-License-Identifier: MIT
#pragma once

#include "ChessGame.h"
#include "ChessRenderer.h"

#include <ocf/scene/Scene.h>

#include <array>
#include <memory>

namespace ocf {
class FirstPersonCamera;
class Node;
} // namespace ocf

/** @brief A game of chess that plays itself on a reflecting board, after the GLUT chess demo. */
class ChessScene : public ocf::Scene {
public:
    void onEnter() override;
    void onExit() override;
    void onUpdate(float deltaTime) override;
    void onEvent(ocf::Event& event) override;
    void onImGui() override;

private:
    struct PieceNodes {
        ocf::Node* base = nullptr;   ///< Position and the direction a piece faces
        ocf::Node* tumble = nullptr; ///< Flips and rocking
        ocf::Node* model = nullptr;  ///< Spin and the size of the piece
        PieceRenderer* renderer = nullptr;
    };
    using PieceNodesArray = std::array<PieceNodes, ChessGame::PIECE_COUNT>;

    void createPieces(ocf::Node* root, PieceNodesArray& pieces, bool mirrored);
    void updatePieces(PieceNodesArray& pieces, float interpolation);
    void updateMouseLook();
    void updateProjection(int width, int height);
    void resetCamera();
    void restart();

    std::unique_ptr<ChessResources> m_resources;
    std::unique_ptr<ChessGame> m_game;
    BoardRenderer* m_board = nullptr;
    PieceNodesArray m_pieces;
    PieceNodesArray m_mirroredPieces;
    ocf::Node* m_mirror = nullptr;
    ocf::FirstPersonCamera* m_camera = nullptr;

    bool m_playing = true;
    bool m_chaos = false;
    bool m_textured = true;
    bool m_reflection = true;
    float m_stepsPerSecond = 30.0f;
    float m_stepProgress = 0.0f; // Steps since the last one, in [0, 1)
};
