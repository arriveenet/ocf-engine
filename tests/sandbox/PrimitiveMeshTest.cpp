// SPDX-License-Identifier: MIT
#include "PrimitiveMeshTest.h"

#include <ocf/core/Engine.h>
#include <ocf/input/InputSystem.h>
#include <ocf/math/geometric.h>
#include <ocf/platform/FileSystem.h>
#include <ocf/resource/PrimitiveMesh.h>
#include <ocf/scene/3d/FirstPersonCamera.h>
#include <ocf/scene/3d/FirstPersonController.h>
#include <ocf/scene/3d/InfiniteGrid.h>
#include <ocf/scene/3d/MeshInstance.h>
#include <ocf/scene/SceneGraph.h>
#include <ocf/scene/View.h>

#include <imgui.h>

#include <string>

using namespace ocf;

namespace {

Mesh::MaterialParams makeMaterial(const math::vec4& color, float metallic, float roughness)
{
    Mesh::MaterialParams params;
    params.baseColorFactor = color;
    params.metallicFactor = metallic;
    params.roughnessFactor = roughness;
    return params;
}

} // namespace

void PrimitiveMeshTest::onEnter()
{
    initializeScene();

    m_view->setClearColor(math::vec4(0.2f, 0.3f, 0.4f, 1.0f));

    Engine& engine = getEngine();

    Node* cameraNode = m_world->getRoot()->createChild();
    m_controller = cameraNode->addComponent<FirstPersonController>(engine.getInputSystem(), nullptr);
    m_fpsCamera = cameraNode->addComponent<FirstPersonCamera>();
    m_controller->setCamera(m_fpsCamera);

    const math::ivec2 size = engine.getWindowSize();
    m_fpsCamera->perspective(math::radians(60.0f),
                             static_cast<float>(size.x) / static_cast<float>(size.y), 0.1f, 100.0f);
    m_fpsCamera->lookAt(math::vec3(0.0f, 3.0f, 8.0f), math::vec3(0.0f, 0.5f, 0.0f));
    m_fpsCamera->setMoveSpeed(4.0f);
    m_view->setCamera(m_fpsCamera);

    const auto ground = PrimitiveMesh::createPlane(
        math::vec2(10.0f, 10.0f), 1, 1, makeMaterial(math::vec4(0.6f, 0.6f, 0.6f, 1.0f), 0.0f, 0.9f));
    const auto box = PrimitiveMesh::createBox(
        math::vec3(1.0f), makeMaterial(math::vec4(0.9f, 0.2f, 0.2f, 1.0f), 0.0f, 0.5f));
    const auto sphere = PrimitiveMesh::createSphere(
        0.75f, 32, 16, makeMaterial(math::vec4(0.2f, 0.4f, 0.9f, 1.0f), 0.5f, 0.3f));
    const auto cylinder = PrimitiveMesh::createCylinder(
        0.5f, 1.5f, 32, 1, true, makeMaterial(math::vec4(0.2f, 0.8f, 0.3f, 1.0f), 0.0f, 0.4f));
    const auto torus = PrimitiveMesh::createTorus(
        0.6f, 0.2f, 48, 24, makeMaterial(math::vec4(0.9f, 0.7f, 0.2f, 1.0f), 0.8f, 0.3f));

    // Slightly below the grids, so they do not fight for the same depth
    m_groundNode = addPrimitive(ground, math::vec3(0.0f, -0.01f, 0.0f));
    m_groundNode->setVisible(m_showGround);
    m_gridNode = addPrimitive(PrimitiveMesh::createGrid(), math::vec3(0.0f), "unlit_color");
    m_gridNode->setVisible(m_showGrid);
    m_infiniteGridNode = m_world->getRoot()->createChild();
    m_infiniteGrid = m_infiniteGridNode->addComponent<InfiniteGrid>(engine);
    m_infiniteGridNode->setVisible(m_showInfiniteGrid);
    m_boxNode = addPrimitive(box, math::vec3(-3.0f, 0.5f, 0.0f));
    m_sphereNode = addPrimitive(sphere, math::vec3(-1.0f, 0.75f, 0.0f));
    m_cylinderNode = addPrimitive(cylinder, math::vec3(1.0f, 0.75f, 0.0f));
    m_torusNode = addPrimitive(torus, math::vec3(3.0f, 0.9f, 0.0f));
}

Node* PrimitiveMeshTest::addPrimitive(const Ref<Mesh>& mesh, const math::vec3& position,
                                      std::string_view shaderName)
{
    Engine& engine = getEngine();
    mesh->createSubMeshBuffers(engine);
    m_meshes.push_back(mesh);

    FileSystem* fileSystem = FileSystem::getInstance();
    const std::string shader = "shaders/" + std::string(shaderName);
    const auto vsPath = fileSystem->getAssetFullPath(shader + ".vert.spv");
    const auto fsPath = fileSystem->getAssetFullPath(shader + ".frag.spv");

    Node* node = m_world->getRoot()->createChild();
    node->setPosition(position);
    node->addComponent<MeshInstance>(engine, vsPath, fsPath)->setMesh(mesh);
    return node;
}

void PrimitiveMeshTest::onExit()
{
    getEngine().getInputSystem().setCursorMode(CursorMode::Normal);

    for (auto& mesh : m_meshes) {
        mesh->terminate(getEngine());
    }
    m_meshes.clear();
}

void PrimitiveMeshTest::onUpdate(float deltaTime)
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

    if (m_rotate) {
        m_angle += 45.0f * deltaTime;
        if (m_angle >= 360.0f) {
            m_angle -= 360.0f;
        }
        m_boxNode->setRotation(math::vec3(0.0f, m_angle, 0.0f));
        m_sphereNode->setRotation(math::vec3(0.0f, m_angle, 0.0f));
        m_cylinderNode->setRotation(math::vec3(0.0f, m_angle, 0.0f));
        // Tilted so the hole shows, spinning on the torus's own axis
        m_torusNode->setRotation(math::vec3(60.0f, m_angle, 0.0f));
    }
}

void PrimitiveMeshTest::onImGui()
{
    ImGui::Begin("PrimitiveMeshTest", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

    ImGui::TextUnformatted("Right click: toggle mouse look (Esc: release)");
    ImGui::TextUnformatted("WASD: move, E/Q: up/down");

    ImGui::Checkbox("Rotate", &m_rotate);

    InfiniteGridParams grid = m_infiniteGrid->getParams();
    bool gridChanged = ImGui::SliderFloat("Cell size", &grid.cellSize, 0.1f, 10.0f);
    gridChanged |= ImGui::SliderFloat("Line width", &grid.lineWidth, 0.5f, 5.0f);
    gridChanged |= ImGui::SliderFloat("Fade distance", &grid.fadeDistance, 5.0f, 95.0f);
    if (gridChanged) {
        m_infiniteGrid->setParams(grid);
    }

    if (ImGui::Checkbox("Line grid", &m_showGrid)) {
        m_gridNode->setVisible(m_showGrid);
    }
    if (ImGui::Checkbox("Infinite grid", &m_showInfiniteGrid)) {
        m_infiniteGridNode->setVisible(m_showInfiniteGrid);
    }
    if (ImGui::Checkbox("Ground", &m_showGround)) {
        m_groundNode->setVisible(m_showGround);
    }

    if (ImGui::Button("Reset camera")) {
        m_fpsCamera->lookAt(math::vec3(0.0f, 3.0f, 8.0f), math::vec3(0.0f, 0.5f, 0.0f));
    }
    ImGui::SameLine();
    if (ImGui::Button("High camera")) {
        m_fpsCamera->lookAt(math::vec3(0.0f, 40.0f, 30.0f), math::vec3(0.0f, 0.0f, 0.0f));
    }

    ImGui::End();
}
