// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/input/KeyCode.h"
#include "ocf/scene/Component.h"

namespace ocf {

class FirstPersonCamera;
class InputSystem;

/**
 * @brief Drives a FirstPersonCamera from the keyboard, the mouse and a gamepad.
 *
 * This is the only place that knows the bindings: the camera only receives values. Change
 * the bindings, or replace this component with one of your own, without touching the camera.
 *
 * Add it before the camera it drives (to the same node or an earlier one), so the camera
 * applies the input in the same frame.
 */
class OCF_API FirstPersonController : public Component {
public:
    struct Bindings {
        KeyCode forward = KeyCode::W;
        KeyCode back = KeyCode::S;
        KeyCode left = KeyCode::A;
        KeyCode right = KeyCode::D;
        KeyCode up = KeyCode::E;
        KeyCode down = KeyCode::Q;
    };

    FirstPersonController(const InputSystem& input, FirstPersonCamera* camera);
    ~FirstPersonController() override;

    void update(float deltaTime) override;

    void setCamera(FirstPersonCamera* camera) noexcept { m_camera = camera; }
    FirstPersonCamera* getCamera() const noexcept { return m_camera; }

    void setBindings(const Bindings& bindings) noexcept { m_bindings = bindings; }
    const Bindings& getBindings() const noexcept { return m_bindings; }

    /** @brief While disabled the camera gets no input (and stops moving). */
    void setEnabled(bool enabled) noexcept { m_enabled = enabled; }
    bool isEnabled() const noexcept { return m_enabled; }

    /** @brief Use the mouse only while the cursor is locked (default), so it can still click UI. */
    void setMouseLookRequiresLock(bool requiresLock) noexcept { m_mouseLookRequiresLock = requiresLock; }
    bool getMouseLookRequiresLock() const noexcept { return m_mouseLookRequiresLock; }

    void setInvertY(bool invert) noexcept { m_invertY = invert; }
    bool getInvertY() const noexcept { return m_invertY; }

    /** @brief Gamepad slot to read, or -1 for none. */
    void setGamepadSlot(int slot) noexcept { m_gamepadSlot = slot; }
    int getGamepadSlot() const noexcept { return m_gamepadSlot; }

    /** @brief Turn rate of the right stick at full tilt, in degrees per second. */
    void setGamepadLookSpeed(float degreesPerSecond) noexcept { m_gamepadLookSpeed = degreesPerSecond; }
    float getGamepadLookSpeed() const noexcept { return m_gamepadLookSpeed; }

private:
    const InputSystem& m_input;
    FirstPersonCamera* m_camera = nullptr;
    Bindings m_bindings;
    bool m_enabled = true;
    bool m_mouseLookRequiresLock = true;
    bool m_invertY = false;
    int m_gamepadSlot = 0;
    float m_gamepadLookSpeed = 180.0f;
};

} // namespace ocf
