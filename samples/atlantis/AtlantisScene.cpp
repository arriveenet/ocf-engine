// SPDX-License-Identifier: MIT
#include "AtlantisScene.h"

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
#include <random>

using namespace ocf;

namespace {

// The demo passes 400 degrees to gluPerspective(), which is the same as 40
constexpr float FIELD_OF_VIEW = 40.0f;
// The engine clips at about twice the near plane, as perspective() maps the depth to [-1, 1] and
// Vulkan only keeps [0, 1]. Half of the near plane of the demo therefore clips where the demo does.
constexpr float NEAR_PLANE = 5000.0f;
constexpr float FAR_PLANE = 400000.0f;

// Do not try to catch up after a long frame, e.g. while the window is dragged
constexpr float MAX_STEPS_PER_FRAME = 8.0f;

} // namespace

void AtlantisScene::onEnter()
{
    Engine& engine = getEngine();

    SceneGraph* world = createSceneGraph();
    Node* root = world->getRoot();

    // The controller goes before the camera, so the camera applies its input in the same frame
    Node* cameraNode = root->createChild();
    auto* controller =
        cameraNode->addComponent<FirstPersonController>(engine.getInputSystem(), nullptr);
    m_camera = cameraNode->addComponent<FirstPersonCamera>();
    m_camera->setMoveSpeed(30000.0f);
    controller->setCamera(m_camera);
    resetCamera();

    const math::ivec2 size = engine.getWindowSize();
    updateProjection(size.x, size.y);

    View* view = createView();
    view->setScene(world);
    view->setCamera(m_camera);
    view->setClearColor(math::vec4(0.0f, 0.5f, 0.9f, 1.0f));

    m_resources = std::make_unique<FishResources>(engine);
    for (size_t i = 0; i < m_fish.size(); i++) {
        m_fish[i] = createFish(root, i);
    }
    restart();
}

void AtlantisScene::onExit()
{
    getEngine().getInputSystem().setCursorMode(CursorMode::Normal);
    m_resources.reset();
}

AtlantisScene::FishNodes AtlantisScene::createFish(Node* root, size_t index)
{
    FishNodes fish;
    fish.heading = root->createChild();
    fish.attitude = fish.heading->createChild();
    fish.body = fish.attitude->createChild();
    if (index == FishSimulation::BABY_WHALE) {
        fish.attitude->setScale(math::vec3(0.45f, 0.45f, 0.3f));
    }

    // From the space of the model to that of the fish
    Node* model = fish.body->createChild();
    const FishSpecies species = FishSimulation::getSpecies(index);
    switch (species) {
    case FishSpecies::Shark:
        model->setPosition(math::vec3(0.0f, 0.0f, -3000.0f));
        model->setScale(math::vec3(2.0f, 1.0f, 1.0f));
        break;
    case FishSpecies::Dolphin:
        model->setPosition(math::vec3(0.0f, 0.0f, 7000.0f));
        model->setRotation(math::vec3(0.0f, 180.0f, 0.0f));
        break;
    case FishSpecies::Whale:
        model->setPosition(math::vec3(0.0f, 0.0f, 8000.0f));
        model->setRotation(math::vec3(0.0f, 180.0f, 0.0f));
        model->setScale(math::vec3(3.0f));
        break;
    }
    fish.renderer = model->addComponent<FishRenderer>(*m_resources, species);
    return fish;
}

void AtlantisScene::onUpdate(float deltaTime)
{
    updateMouseLook();

    if (m_moving) {
        m_stepProgress += std::min(deltaTime * m_stepsPerSecond, MAX_STEPS_PER_FRAME);
        while (m_stepProgress >= 1.0f) {
            m_simulation->step();
            m_stepProgress -= 1.0f;
        }
    } else if (getEngine().getInputSystem().getKeyboard().isJustPressed(KeyCode::Space)) {
        m_simulation->step();
    }

    updateFish(m_stepProgress);
}

void AtlantisScene::updateFish(float interpolation)
{
    for (size_t i = 0; i < m_fish.size(); i++) {
        const FishPose pose = FishPose::interpolate(m_simulation->getPreviousPose(i),
                                                    m_simulation->getPose(i), interpolation);
        FishNodes& fish = m_fish[i];
        fish.heading->setPosition(pose.position);
        fish.heading->setRotation(math::vec3(0.0f, pose.yaw, 0.0f));
        fish.attitude->setRotation(math::vec3(pose.tilt, 0.0f, pose.roll));
        fish.body->setRotation(math::vec3(pose.pitch, 0.0f, 0.0f));
        fish.renderer->setPose(pose);
    }
}

void AtlantisScene::updateMouseLook()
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

void AtlantisScene::onEvent(Event& event)
{
    if (event.getEventType() == EventType::WindowResizeEvent) {
        const auto& resize = static_cast<const WindowResizeEvent&>(event);
        updateProjection(resize.getWidth(), resize.getHeight());
    }
}

void AtlantisScene::updateProjection(int width, int height)
{
    // Zero while the window is minimized
    if (width > 0 && height > 0) {
        m_camera->perspective(math::radians(FIELD_OF_VIEW),
                              static_cast<float>(width) / static_cast<float>(height), NEAR_PLANE,
                              FAR_PLANE);
    }
}

void AtlantisScene::resetCamera()
{
    m_camera->lookAt(math::vec3(0.0f), math::vec3(0.0f, 0.0f, -1.0f));
}

void AtlantisScene::restart()
{
    m_simulation = std::make_unique<FishSimulation>(std::random_device{}());
    m_stepProgress = 0.0f;
}

void AtlantisScene::onImGui()
{
    ImGui::Begin("Atlantis", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::TextUnformatted("Right click: toggle mouse look (Esc: release)");
    ImGui::TextUnformatted("WASD: move, E/Q: up/down");

    if (ImGui::Checkbox("Motion", &m_moving) && !m_moving) {
        m_stepProgress = 0.0f;
    }
    if (!m_moving) {
        ImGui::SameLine();
        if (ImGui::Button("Step (Space)")) {
            m_simulation->step();
        }
    }
    ImGui::SliderFloat("Steps per second", &m_stepsPerSecond, 1.0f, 120.0f, "%.0f");

    if (ImGui::Button("Restart")) {
        restart();
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset camera")) {
        resetCamera();
    }

    ImGui::End();
}
