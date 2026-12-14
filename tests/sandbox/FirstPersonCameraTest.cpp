// SPDX-License-Identifier: MIT
#include "FirstPersonCameraTest.h"

#include <ocf/core/Engine.h>
#include <ocf/input/InputSystem.h>
#include <ocf/math/geometric.h>
#include <ocf/platform/FileSystem.h>
#include <ocf/resource/ModelImporter.h>
#include <ocf/scene/3d/FirstPersonCamera.h>
#include <ocf/scene/3d/FirstPersonController.h>
#include <ocf/scene/3d/MeshInstance.h>
#include <ocf/scene/SceneGraph.h>
#include <ocf/scene/View.h>

#include <imgui.h>

using namespace ocf;

void FirstPersonCameraTest::onLoad()
{
    ModelImporter importer;
    auto result = importer.loadFromFile("models/FlightHelmet/glTF/FlightHelmet.gltf");
    if (result.isOk()) {
        m_mesh = result.unwrap();
    }

    m_modelNode = m_world->getRoot()->createChild();
}

void FirstPersonCameraTest::onEnter()
{
    initializeScene();

    m_view->setClearColor(math::vec4(0.2f, 0.3f, 0.4f, 1.0f));

    Engine& engine = getEngine();

    // The controller goes before the camera, so the camera applies its input in the same frame
    Node* cameraNode = m_world->getRoot()->createChild();
    m_controller = cameraNode->addComponent<FirstPersonController>(engine.getInputSystem(), nullptr);
    m_fpsCamera = cameraNode->addComponent<FirstPersonCamera>();
    m_controller->setCamera(m_fpsCamera);

    const math::ivec2 size = engine.getWindowSize();
    m_fpsCamera->perspective(math::radians(60.0f),
                             static_cast<float>(size.x) / static_cast<float>(size.y), 0.1f, 100.0f);
    m_fpsCamera->lookAt(math::vec3(0.0f, 0.5f, 2.0f), math::vec3(0.0f, 0.3f, 0.0f));
    m_fpsCamera->setMoveSpeed(2.0f);
    m_view->setCamera(m_fpsCamera);

    if (m_mesh.ptr() != nullptr) {
        m_mesh->createSubMeshBuffers(engine);

        FileSystem* fileSystem = FileSystem::getInstance();
        const auto vsPath = fileSystem->getAssetFullPath("shaders/basic_pbr.vert.spv");
        const auto fsPath = fileSystem->getAssetFullPath("shaders/basic_pbr.frag.spv");

        m_modelNode->addComponent<MeshInstance>(engine, vsPath, fsPath)->setMesh(m_mesh);
    }
}

void FirstPersonCameraTest::onExit()
{
    getEngine().getInputSystem().setCursorMode(CursorMode::Normal);

    if (m_mesh.ptr() != nullptr) {
        m_mesh->terminate(getEngine());
    }
}

void FirstPersonCameraTest::onUpdate(float /*deltaTime*/)
{
    InputSystem& input = getEngine().getInputSystem();
    const Mouse& mouse = input.getMouse();

    // Right click toggles mouse look; Escape always releases the cursor
    if (mouse.isJustPressed(MouseButton::Right)) {
        const bool locked = mouse.getCursorMode() == CursorMode::Locked;
        input.setCursorMode(locked ? CursorMode::Normal : CursorMode::Locked);
    }
    if (input.getKeyboard().isJustPressed(KeyCode::Escape)) {
        input.setCursorMode(CursorMode::Normal);
    }
}

void FirstPersonCameraTest::onImGui()
{
    ImGui::Begin("FirstPersonCameraTest");

    ImGui::TextUnformatted("Right click: toggle mouse look (Esc: release)");
    ImGui::TextUnformatted("WASD: move, E/Q: up/down, gamepad sticks also work");

    const math::vec3& eye = m_fpsCamera->getEyePosition();
    ImGui::Text("Eye   %.2f %.2f %.2f", eye.x, eye.y, eye.z);
    ImGui::Text("Yaw %.1f  Pitch %.1f", m_fpsCamera->getYaw(), m_fpsCamera->getPitch());

    const Mouse& mouse = getEngine().getInputSystem().getMouse();
    ImGui::Text("Mouse delta %.1f %.1f", mouse.getDelta().x, mouse.getDelta().y);

    float speed = m_fpsCamera->getMoveSpeed();
    if (ImGui::SliderFloat("Move speed", &speed, 0.1f, 20.0f)) {
        m_fpsCamera->setMoveSpeed(speed);
    }

    float sensitivity = m_fpsCamera->getLookSensitivity();
    if (ImGui::SliderFloat("Look sensitivity", &sensitivity, 0.01f, 1.0f)) {
        m_fpsCamera->setLookSensitivity(sensitivity);
    }

    bool invertY = m_controller->getInvertY();
    if (ImGui::Checkbox("Invert Y", &invertY)) {
        m_controller->setInvertY(invertY);
    }

    bool enabled = m_controller->isEnabled();
    if (ImGui::Checkbox("Controller enabled", &enabled)) {
        m_controller->setEnabled(enabled);
    }

    if (ImGui::Button("Reset")) {
        m_fpsCamera->lookAt(math::vec3(0.0f, 0.5f, 2.0f), math::vec3(0.0f, 0.3f, 0.0f));
    }

    ImGui::End();
}
