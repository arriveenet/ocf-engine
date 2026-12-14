// SPDX-License-Identifier: MIT
#include "ocf/platform/GLFWGamepadPoller.h"

#include "ocf/input/GamepadEvent.h"
#include "ocf/core/Logger.h"
#include "ocf/platform/GamepadChanges.h"

#include <GLFW/glfw3.h>

namespace ocf {

GLFWGamepadPoller::GLFWGamepadPoller(EventDispatcher& dispatcher)
    : m_dispatcher(dispatcher)
{
}

void GLFWGamepadPoller::poll()
{
    for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
        const int jid = GLFW_JOYSTICK_1 + slot;
        GamepadState current{};
        GLFWgamepadstate state{};
        
        if ((glfwJoystickIsGamepad(jid) == GLFW_TRUE)
            && (glfwGetGamepadState(jid, &state) == GLFW_TRUE)) {

            current.connected = true;
            for (size_t i = 0; i < GamepadState::ButtonCount; ++i) {
                current.buttons[i] = state.buttons[i] == GLFW_PRESS;
            }
            for (size_t i = 0; i < GamepadState::AxisCount; ++i) {
                current.axes[i] = state.axes[i];
            }

            // GLFW points the stick Y axes down, the engine up
            for (const GamepadAxis stickY : {GamepadAxis::LeftY, GamepadAxis::RightY}) {
                float& value = current.axes[static_cast<size_t>(stickY)];
                value = convertGLFWStickYValue(value);
            }

            // GLFW reports the triggers from -1 (released) to 1, the engine from 0 to 1
            for (const GamepadAxis trigger : {GamepadAxis::LeftTrigger, GamepadAxis::RightTrigger}) {
                float& value = current.axes[static_cast<size_t>(trigger)];
                value = convertGLFWTriggerValue(value);
            }

            if (!m_previous[slot].connected) {
                current.name = glfwGetGamepadName(jid);
            }
            else {
                current.name = m_previous[slot].name;
            }
        }

        dispatchGamepadChanges(slot, m_previous[slot], current, m_dispatcher);
        m_previous[slot] = std::move(current);
    }
}

} // namespace ocf
