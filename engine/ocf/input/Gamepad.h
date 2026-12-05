// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/math/vec2.h"

#include <array>
#include <cstddef>
#include <string>

namespace ocf {

/** @brief Buttons of a gamepad, in the layout of an Xbox controller. */
enum class GamepadButton {
    South,
    East,
    West,
    North,
    LeftBumper,
    RightBumper,
    Back,
    Start,
    Guide,
    LeftThumb,
    RightThumb,
    DpadUp,
    DpadRight,
    DpadDown,
    DpadLeft,
    Count,

    // Aliases for Xbox controller buttons
    A = South,
    B = East,
    X = West,
    Y = North,

    // Aliases for PlayStation controller buttons
    Cross = South,
    Circle = East,
    Square = West,
    Triangle = North
};

/**
 * @brief Axes of a gamepad.
 *
 * The sticks range from -1 to 1, with +X pointing right and +Y pointing up (as in Unity and
 * Unreal). The triggers range from 0 (released)
 * to 1 (fully pressed).
 */
enum class GamepadAxis {
    LeftX,
    LeftY,
    RightX,
    RightY,
    LeftTrigger,
    RightTrigger,
    Count,
};

/** @brief The state of one gamepad at the time it was read. */
struct GamepadState {
    static constexpr size_t ButtonCount = static_cast<size_t>(GamepadButton::Count);
    static constexpr size_t AxisCount = static_cast<size_t>(GamepadAxis::Count);

    bool connected = false;
    std::array<bool, ButtonCount> buttons{};
    std::array<float, AxisCount> axes{};
    std::string name;
};

class Gamepad {    
public:
    static constexpr int MaxGamepads = 4;
    static constexpr float DefaultDeadzone = 0.1f;
    static constexpr float DefaultMaxLength = 1.0f;

    static float applyDeadzone(float value, float deadzone, float maxValue = 1.0f);
    static math::vec2 applyDeadzone(const math::vec2& stick, float deadzone, float maxLength = 1.0f);

    Gamepad(float deadzone = DefaultDeadzone, float maxLength = DefaultMaxLength);

    float getDeadzone() const noexcept { return m_deadzone; }
    float getMaxLength() const noexcept { return m_maxLength; }

    bool isConnected() const;

    bool isDown(GamepadButton button) const;
    bool isPressed(GamepadButton button) const;
    bool isReleased(GamepadButton button) const;

    /** @brief Determines the position of the left stick, with deadzone applied. */
    math::vec2 getLeftStick() const;

    /** @brief Determines the position of the right stick, with deadzone applied. */
    math::vec2 getRightStick() const;

    /** @brief Determines the position of the left trigger, with deadzone applied. */
    float getLeftTrigger() const;

    /** @brief Determines the position of the right trigger, with deadzone applied. */
    float getRightTrigger() const;

    /** @brief Gets the raw value of the specified axis, without applying deadzone. */
    float getAxis(GamepadAxis axis) const;

private:
    // Only InputSystem changes the state
    void setDeadzone(float deadzone) noexcept { m_deadzone = deadzone; }
    void setMaxLength(float maxLength) noexcept { m_maxLength = maxLength; }
    void update();

    float m_deadzone;
    float m_maxLength;
    GamepadState m_previous;
    GamepadState m_current;

    friend class InputSystem;
};

} // namespace ocf
