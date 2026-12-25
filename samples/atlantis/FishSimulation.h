// SPDX-License-Identifier: MIT
#pragma once

#include <ocf/math/vec3.h>

#include <array>
#include <cstddef>
#include <random>

enum class FishSpecies { Shark, Dolphin, Whale };

/** @brief What is needed to draw a fish. Angles are in degrees. */
struct FishPose {
    static constexpr size_t CHANNEL_COUNT = 12; // Three vec4 in atlantis.vert, the last two unused
    static constexpr size_t CHANNEL_SEGUP = 8;
    static constexpr size_t CHANNEL_CHOMP = 9;

    ocf::math::vec3 position; ///< In engine space (Y up, the camera of the demo looks down -Z)
    float yaw = 0.0f;
    float tilt = 0.0f;  ///< Around X
    float roll = 0.0f;  ///< Around Z
    float pitch = 0.0f; ///< Rocking of the body with the tail beat, around X
    /// Offsets of the body segments (0 to 7: seg0 to seg7 of the demo), the tail and the jaw
    std::array<float, CHANNEL_COUNT> channels = {};

    /** @brief The pose between two steps, with t in [0, 1]. */
    static FishPose interpolate(const FishPose& from, const FishPose& to, float t);
};

/**
 * @brief The swimming of the GLUT atlantis demo.
 *
 * The demo advances by one step per frame, so the speed of the fish is per step, not per second.
 */
class FishSimulation {
public:
    static constexpr size_t SHARK_COUNT = 4;
    static constexpr size_t DOLPHIN = SHARK_COUNT;
    static constexpr size_t MOTHER_WHALE = DOLPHIN + 1;
    static constexpr size_t BABY_WHALE = DOLPHIN + 2;
    static constexpr size_t FISH_COUNT = DOLPHIN + 3;

    explicit FishSimulation(unsigned int seed);

    void step();

    static FishSpecies getSpecies(size_t index);

    const FishPose& getPose(size_t index) const { return m_fish[index].pose; }
    const FishPose& getPreviousPose(size_t index) const { return m_fish[index].previousPose; }

private:
    // The names and the coordinate system (x forward, y right, z up) are those of the demo
    struct Fish {
        float x = 0.0f, y = 0.0f, z = 0.0f;
        float phi = 0.0f, theta = 0.0f, psi = 0.0f;
        float v = 0.0f;
        float htail = 0.0f, vtail = 0.0f;
        float dtheta = 0.0f;
        bool spurt = false;
        FishPose pose;
        FishPose previousPose;
    };

    int random(int count);

    void pilotShark(Fish& shark);
    void avoidSharks(size_t index);
    void pilotWhale(Fish& whale);
    void updatePose(size_t index);

    std::array<Fish, FISH_COUNT> m_fish;
    std::minstd_rand m_random;
    int m_sharkTurn = 1; // Shared by the sharks, as in the demo
};
