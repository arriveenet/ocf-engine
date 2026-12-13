// SPDX-License-Identifier: MIT
#pragma once

#include "TestBaseScene.h"

#include <ocf/core/Reference.h>
#include <ocf/resource/Mesh.h>
#include <ocf/scene/Node.h>

namespace ocf {
class FirstPersonCamera;
class FirstPersonController;
} // namespace ocf

class FirstPersonCameraTest : public TestBaseScene {
public:
    void onLoad() override;
    void onEnter() override;
    void onExit() override;
    void onUpdate(float deltaTime) override;
    void onImGui() override;

private:
    ocf::Ref<ocf::Mesh> m_mesh;
    ocf::Node* m_modelNode = nullptr;
    ocf::FirstPersonCamera* m_fpsCamera = nullptr;
    ocf::FirstPersonController* m_controller = nullptr;
};
