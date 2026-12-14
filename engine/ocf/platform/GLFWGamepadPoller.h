// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/event/EventDispatcher.h"
#include "ocf/input/Gamepad.h"

#include <array>

namespace ocf {


class GLFWGamepadPoller {
public:
    explicit GLFWGamepadPoller(EventDispatcher& dispatcher);

    void poll();

    /** @brief Converts a GLFW stick Y value, +1 pointing down, to the engine's +1 pointing up. */
    float convertGLFWStickYValue(float value) noexcept
    {
        return -value;
    }

    /** @brief Converts a GLFW trigger value, -1 (released) to 1, to the engine's 0 to 1. */
    float convertGLFWTriggerValue(float value) noexcept
    {
        return (value + 1.0f) * 0.5f;
    }

private:
    EventDispatcher& m_dispatcher;
    std::array<GamepadState, Gamepad::MaxGamepads> m_previous;
};

} // namespace ocf
