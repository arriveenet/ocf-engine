// SPDX-License-Identifier: MIT
#pragma once

#include "TestBaseScene.h"

#include <ocf/core/Reference.h>
#include <ocf/resource/Mesh.h>
#include <ocf/scene/3d/MeshInstance.h>
#include <ocf/scene/Node.h>

#include <vector>

namespace ocf {
class FirstPersonCamera;
class FirstPersonController;
class InfiniteGrid;
} // namespace ocf

class PrimitiveMeshTest : public TestBaseScene {
public:
    void onEnter() override;
    void onExit() override;
    void onUpdate(float deltaTime) override;
    void onImGui() override;

private:
    ocf::Node* addPrimitive(const ocf::Ref<ocf::Mesh>& mesh, const ocf::math::vec3& position,
                            ocf::MeshInstance::Shader shader =
                                ocf::MeshInstance::Shader::BasicPbr);

    std::vector<ocf::Ref<ocf::Mesh>> m_meshes;
    ocf::Node* m_groundNode = nullptr;
    ocf::Node* m_gridNode = nullptr;
    ocf::Node* m_infiniteGridNode = nullptr;
    ocf::InfiniteGrid* m_infiniteGrid = nullptr;
    ocf::Node* m_boxNode = nullptr;
    ocf::Node* m_sphereNode = nullptr;
    ocf::Node* m_cylinderNode = nullptr;
    ocf::Node* m_torusNode = nullptr;
    ocf::FirstPersonCamera* m_fpsCamera = nullptr;
    ocf::FirstPersonController* m_controller = nullptr;
    float m_angle = 0.0f;
    bool m_rotate = true;
    bool m_showGround = false;
    bool m_showGrid = false;
    bool m_showInfiniteGrid = true;
};
