// SPDX-License-Identifier: MIT
#include "ocf/input/InputSystem.h"

#include "ocf/core/event/EventDispatcher.h"
#include "ocf/core/Logger.h"

namespace ocf {

InputSystem::InputSystem(EventDispatcher& dispatcher)
    : m_dispatcher(dispatcher)
{
    m_emptyGamepad = {};

    m_gamepadConnectionSubscription = m_dispatcher.subscribe<GamepadConnectionEvent>(
        [this](const GamepadConnectionEvent& event) {
            handleGamepadConnectionEvent(event);
        }
    );

    m_gamepadButtonSubscription = m_dispatcher.subscribe<GamepadButtonEvent>(
        [this](const GamepadButtonEvent& event) {
            handleGamepadButtonEvent(event);
        }
    );
    m_gamepadAxisSubscription = m_dispatcher.subscribe<GamepadAxisEvent>(
        [this](const GamepadAxisEvent& event) {
            handleGamepadAxisEvent(event);
        }
    );

}


const Gamepad& InputSystem::getGamepad(int slot) const noexcept 
{
    if (slot < 0 || slot >= Gamepad::MaxGamepads) {
        OCF_LOG_WARN("Invalid gamepad slot: {}", slot);
        return m_emptyGamepad;
    }
    return m_gamepads[slot];
}

void InputSystem::setDeadzone(float deadzone) noexcept
{
    m_emptyGamepad.setDeadzone(deadzone);
    for (auto& gamepad : m_gamepads) {
        gamepad.setDeadzone(deadzone);
    }
}

void InputSystem::update() 
{
    for (auto& gamepad : m_gamepads) {
        gamepad.update();
    }
}

void InputSystem::handleGamepadConnectionEvent(const GamepadConnectionEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        if (event.isConnected()) {
            m_gamepads[slot].m_current.connected = true;
            m_gamepads[slot].m_current.name = event.getName();
        }
        else {
            // Release every button and center every axis, so nothing stays held after unplugging
            m_gamepads[slot].m_current = GamepadState{};
        }
    }
}

void InputSystem::handleGamepadButtonEvent(const GamepadButtonEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        GamepadState& state = m_gamepads[slot].m_current;
        state.buttons[static_cast<size_t>(event.getButton())] = event.isPressed();
    }
}

void InputSystem::handleGamepadAxisEvent(const GamepadAxisEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        GamepadState& state = m_gamepads[slot].m_current;
        state.axes[static_cast<size_t>(event.getAxis())] = event.getValue();
    }
}

} // namespace ocf
