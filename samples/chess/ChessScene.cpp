// SPDX-License-Identifier: MIT
// The stunts are ported from the GLUT chess demo (chess.c).

/*
 * chess.c - part of the chess demo in the glut distribution.
 *
 * (C) Henk Kok (kok@wins.uva.nl)
 *
 * This file can be freely copied, changed, redistributed, etc. as long as
 * this copyright notice stays intact.
 */
#include "ChessScene.h"

#include <ocf/core/Engine.h>
#include <ocf/core/event/WindowEvent.h>
#include <ocf/input/InputSystem.h>
#include <ocf/math/geometric.h>
#include <ocf/scene/3d/FirstPersonCamera.h>
#include <ocf/scene/3d/FirstPersonController.h>
#include <ocf/scene/Node.h>
#include <ocf/scene/SceneGraph.h>
#include <ocf/scene/View.h>

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <random>

using namespace ocf;

namespace {

constexpr float PI = 3.14159265f;

constexpr float FIELD_OF_VIEW = 36.87f; // glFrustum(-0.1, 0.1, -0.1, 0.1, 0.3, 200.0)
constexpr float NEAR_PLANE = 0.1f;
constexpr float FAR_PLANE = 200.0f;

constexpr float PIECE_SCALE = 1.2f;

// Do not try to catch up after a long frame, e.g. while the window is dragged
constexpr float MAX_STEPS_PER_FRAME = 8.0f;

// What a stunt adds to the pose of a piece at rest
struct StuntPose {
    float phase = REST_PHASE;
    float height = 0.0f;
    float flip = 0.0f; ///< Degrees around X, about the middle of the piece
    float rock = 0.0f; ///< Degrees around Z
    float spin = 0.0f; ///< Degrees around Y
};

/** Crouch, stretch in the air, crouch again on landing and return to rest. */
float getJumpPhase(float time)
{
    float phase = 0.0f; // In units of pi / 16
    if (time < 8.0f) {
        phase = std::max(7.0f - time, 0.0f);
    }
    else if (time < 24.0f) {
        phase = time - 8.0f;
    }
    else if (time < 40.0f) {
        phase = 40.0f - time;
    }
    else {
        phase = std::min(time - 40.0f, 7.0f);
    }
    return phase * PI / 16.0f;
}

StuntPose getStuntPose(const PiecePose& pose, float radius)
{
    StuntPose result;
    const float time = pose.stuntTime;
    if (time < 0.0f) {
        return result;
    }

    switch (pose.stunt) {
    case Stunt::Jump:
    case Stunt::FlipForward:
    case Stunt::FlipBackward:
        result.phase = getJumpPhase(time);
        if (time > 12.0f && time < 44.0f) {
            result.height = std::sin((time - 12.0f) * PI / 32.0f) / 1.5f;
        }
        if (pose.stunt != Stunt::Jump) {
            const float angle = (std::clamp(time, 16.0f, 32.0f) - 16.0f) * 22.5f;
            result.flip = pose.stunt == Stunt::FlipForward ? angle : -angle;
        }
        break;
    case Stunt::Rock:
    case Stunt::RockAndSpin: {
        const float s = std::sin(time * PI / 12.0f);
        result.rock = 15.0f * s;
        result.height = radius * s * s; // Keeps the edge of the base above the board
        if (pose.stunt == Stunt::RockAndSpin) {
            result.spin = time * 30.0f;
        }
        break;
    }
    }
    return result;
}

} // namespace

void ChessScene::onEnter()
{
    Engine& engine = getEngine();

    SceneGraph* world = createSceneGraph();
    Node* root = world->getRoot();

    // The controller goes before the camera, so the camera applies its input in the same frame
    Node* cameraNode = root->createChild();
    auto* controller =
        cameraNode->addComponent<FirstPersonController>(engine.getInputSystem(), nullptr);
    m_camera = cameraNode->addComponent<FirstPersonCamera>();
    m_camera->setMoveSpeed(6.0f);
    controller->setCamera(m_camera);
    resetCamera();

    const math::ivec2 size = engine.getWindowSize();
    updateProjection(size.x, size.y);

    View* view = createView();
    view->setScene(world);
    view->setCamera(m_camera);
    view->setClearColor(math::vec4(0.0f, 0.0f, 0.0f, 1.0f));

    m_resources = std::make_unique<ChessResources>(engine);
    // Before the pieces, see BoardRenderer
    m_board = root->createChild()->addComponent<BoardRenderer>(*m_resources);
    m_board->setTextured(m_textured);

    m_mirror = root->createChild();
    m_mirror->setScale(math::vec3(1.0f, -1.0f, 1.0f));
    m_mirror->setVisible(m_reflection);
    createPieces(m_mirror, m_mirroredPieces, true);
    createPieces(root, m_pieces, false);

    restart();
}

void ChessScene::onExit()
{
    getEngine().getInputSystem().setCursorMode(CursorMode::Normal);
    m_resources.reset();
}

void ChessScene::createPieces(Node* root, PieceNodesArray& pieces, bool mirrored)
{
    for (size_t i = 0; i < pieces.size(); i++) {
        const PieceType type = ChessGame::getType(i);
        const PieceColor color = ChessGame::getColor(i);

        PieceNodes& piece = pieces[i];
        piece.base = root->createChild();
        piece.tumble = piece.base->createChild();
        piece.model = piece.tumble->createChild();
        piece.model->setScale(math::vec3(PIECE_SCALE));
        if (type == PieceType::Knight && color == PieceColor::Black) {
            piece.base->setRotation(math::vec3(0.0f, 180.0f, 0.0f));
        }
        piece.renderer =
            piece.model->addComponent<PieceRenderer>(*m_resources, type, color, mirrored);
    }
}

void ChessScene::onUpdate(float deltaTime)
{
    updateMouseLook();

    m_game->setChaos(m_chaos);
    if (m_playing) {
        m_stepProgress += std::min(deltaTime * m_stepsPerSecond, MAX_STEPS_PER_FRAME);
        while (m_stepProgress >= 1.0f) {
            m_game->step();
            m_stepProgress -= 1.0f;
        }
    }
    else if (getEngine().getInputSystem().getKeyboard().isJustPressed(KeyCode::Space)) {
        m_game->step();
    }

    updatePieces(m_pieces, m_stepProgress);
    if (m_reflection) {
        updatePieces(m_mirroredPieces, m_stepProgress);
    }
}

void ChessScene::updatePieces(PieceNodesArray& pieces, float interpolation)
{
    for (size_t i = 0; i < pieces.size(); i++) {
        const PiecePose pose =
            PiecePose::interpolate(m_game->getPreviousPose(i), m_game->getPose(i), interpolation);
        const PieceType type = ChessGame::getType(i);
        const StuntPose stunt = getStuntPose(pose, m_resources->getPieceRadius(type));

        PieceNodes& piece = pieces[i];
        piece.base->setVisible(pose.visible);
        piece.base->setPosition(pose.position + math::vec3(0.0f, stunt.height, 0.0f));

        const float pivot = stunt.flip == 0.0f ? 0.0f
                                               : m_resources->getPieceHeight(type) *
                                                     getHeightScale(stunt.phase) / 2.0f;
        piece.tumble->setPosition(math::vec3(0.0f, pivot, 0.0f));
        piece.tumble->setRotation(math::vec3(stunt.flip, 0.0f, stunt.rock));
        piece.model->setPosition(math::vec3(0.0f, -pivot, 0.0f));
        piece.model->setRotation(math::vec3(0.0f, stunt.spin, 0.0f));
        piece.renderer->setPhase(stunt.phase);
    }
}

void ChessScene::updateMouseLook()
{
    // Right click toggles mouse look; Escape always releases the cursor
    InputSystem& input = getEngine().getInputSystem();
    const Mouse& mouse = input.getMouse();
    if (mouse.isJustPressed(MouseButton::Right)) {
        const bool locked = mouse.getCursorMode() == CursorMode::Locked;
        input.setCursorMode(locked ? CursorMode::Normal : CursorMode::Locked);
    }
    if (input.getKeyboard().isJustPressed(KeyCode::Escape)) {
        input.setCursorMode(CursorMode::Normal);
    }
}

void ChessScene::onEvent(Event& event)
{
    if (event.getEventType() == EventType::WindowResizeEvent) {
        const auto& resize = static_cast<const WindowResizeEvent&>(event);
        updateProjection(resize.getWidth(), resize.getHeight());
    }
}

void ChessScene::updateProjection(int width, int height)
{
    // Zero while the window is minimized
    if (width > 0 && height > 0) {
        m_camera->perspective(math::radians(FIELD_OF_VIEW),
                              static_cast<float>(width) / static_cast<float>(height), NEAR_PLANE,
                              FAR_PLANE);
    }
}

void ChessScene::resetCamera()
{
    // Down at 45 degrees from behind white
    const math::vec3 eye(3.5f, 12.33f, 16.5f);
    m_camera->lookAt(eye, eye + math::vec3(0.0f, -1.0f, -1.0f));
}

void ChessScene::restart()
{
    m_game = std::make_unique<ChessGame>(std::random_device{}());
    m_stepProgress = 0.0f;
}

void ChessScene::onImGui()
{
    ImGui::Begin("Chess", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::TextUnformatted("Right click: toggle mouse look (Esc: release)");
    ImGui::TextUnformatted("WASD: move, E/Q: up/down");

    if (const size_t number = m_game->getMoveNumber(); number > 0) {
        const std::string_view move = m_game->getMove();
        ImGui::Text("Move %zu / %zu: %.*s", number, ChessGame::getMoveCount(),
                    static_cast<int>(move.size()), move.data());
    }
    else {
        ImGui::TextUnformatted("The game is over");
    }

    if (ImGui::Checkbox("Animation", &m_playing) && !m_playing) {
        m_stepProgress = 0.0f;
    }
    if (!m_playing) {
        ImGui::SameLine();
        if (ImGui::Button("Step (Space)")) {
            m_game->step();
        }
    }
    ImGui::SliderFloat("Steps per second", &m_stepsPerSecond, 1.0f, 240.0f, "%.0f");

    if (ImGui::Checkbox("Texturing", &m_textured)) {
        m_board->setTextured(m_textured);
    }
    if (ImGui::Checkbox("Reflection", &m_reflection)) {
        m_mirror->setVisible(m_reflection);
    }
    ImGui::Checkbox("CHAOS!", &m_chaos);

    if (ImGui::Button("Restart")) {
        restart();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset camera")) {
        resetCamera();
    }

    ImGui::End();
}
