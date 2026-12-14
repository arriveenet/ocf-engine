// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/math/vec2.h"
#include "ocf/math/vec3.h"
#include "ocf/scene/Camera.h"

namespace ocf {

/**
 * @brief Camera that looks around with yaw and pitch and moves on the ground plane, as in an
 * FPS.
 *
 * It knows nothing of the input devices: it is driven with addLookInput() and setMoveInput(),
 * e.g. by a FirstPersonController, so the key bindings can change without touching it.
 *
 * Angles are in degrees. Yaw 0 looks down -Z; positive yaw turns right, positive pitch looks up.
 */
class OCF_API FirstPersonCamera : public Camera {
public:
    FirstPersonCamera();
    ~FirstPersonCamera() override;

    void update(float deltaTime) override;

    void lookAt(const math::vec3& eye, const math::vec3& center,
                const math::vec3& up = math::vec3(0.0f, 1.0f, 0.0f)) override;

    // ===== Input (values only, applied in update()) =====

    /**
     * @brief Turns the camera by delta * look sensitivity degrees.
     *
     * x turns right, y looks up. Accumulated until the next update().
     */
    void addLookInput(const math::vec2& delta);

    /**
     * @brief Sets the movement, each axis in [-1, 1]: x right, y up, z forward.
     *
     * Held until changed. The length is clamped to 1, so diagonals are not faster.
     */
    void setMoveInput(const math::vec3& axis);

    // ===== Pose =====

    void setEyePosition(const math::vec3& position);
    const math::vec3& getEyePosition() const noexcept { return m_eye; }

    void setYawPitch(float yaw, float pitch);
    float getYaw() const noexcept { return m_yaw; }
    float getPitch() const noexcept { return m_pitch; }

    /** @brief Direction the camera looks at (unit length). */
    math::vec3 getForward() const;

    /** @brief Right direction on the ground plane (unit length). */
    math::vec3 getRight() const;

    // ===== Settings =====

    /** @brief Speed in units per second. */
    void setMoveSpeed(float speed) noexcept { m_moveSpeed = speed; }
    float getMoveSpeed() const noexcept { return m_moveSpeed; }

    /** @brief Degrees per unit of look input (per pixel for the mouse). */
    void setLookSensitivity(float sensitivity) noexcept { m_lookSensitivity = sensitivity; }
    float getLookSensitivity() const noexcept { return m_lookSensitivity; }

    /** @brief Pitch is clamped to [-limit, limit] degrees, below 90 to keep the view upright. */
    void setPitchLimit(float limit);
    float getPitchLimit() const noexcept { return m_pitchLimit; }

private:
    void updateView();

    math::vec3 m_eye = {0.0f, 0.0f, 0.0f};
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;

    math::vec2 m_lookInput = {0.0f, 0.0f};
    math::vec3 m_moveInput = {0.0f, 0.0f, 0.0f};

    float m_moveSpeed = 5.0f;
    float m_lookSensitivity = 0.1f;
    float m_pitchLimit = 89.0f;
};

} // namespace ocf
