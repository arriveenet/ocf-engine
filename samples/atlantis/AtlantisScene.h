// SPDX-License-Identifier: MIT
#pragma once

#include "FishRenderer.h"
#include "FishSimulation.h"

#include <ocf/scene/Scene.h>

#include <array>
#include <memory>

namespace ocf {
class FirstPersonCamera;
class Node;
} // namespace ocf

/** @brief Sharks, a dolphin and two whales swimming in the sea, after the GLUT atlantis demo. */
class AtlantisScene : public ocf::Scene {
public:
    void onEnter() override;
    void onExit() override;
    void onUpdate(float deltaTime) override;
    void onEvent(ocf::Event& event) override;
    void onImGui() override;

private:
    // Transform rotates in the order X, Y, Z, so the rotations of a fish are split over nodes
    struct FishNodes {
        ocf::Node* heading = nullptr; ///< Position and yaw
        ocf::Node* attitude = nullptr; ///< Tilt, roll and the size of the fish
        ocf::Node* body = nullptr;     ///< Rocking with the tail beat
        FishRenderer* renderer = nullptr;
    };

    FishNodes createFish(ocf::Node* root, size_t index);
    void updateFish(float interpolation);
    void updateMouseLook();
    void updateProjection(int width, int height);
    void resetCamera();
    void restart();

    std::unique_ptr<FishResources> m_resources;
    std::unique_ptr<FishSimulation> m_simulation;
    std::array<FishNodes, FishSimulation::FISH_COUNT> m_fish;
    ocf::FirstPersonCamera* m_camera = nullptr;

    bool m_moving = true;
    float m_stepsPerSecond = 30.0f;
    float m_stepProgress = 0.0f; // Steps since the last one, in [0, 1)
};
