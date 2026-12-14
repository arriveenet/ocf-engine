// SPDX-License-Identifier: MIT
#include "ocf/input/InputSystem.h"

#include "ocf/core/event/EventDispatcher.h"
#include "ocf/core/Logger.h"
#include "ocf/input/KeyboardEvent.h"
#include "ocf/input/MouseEvent.h"
#include "ocf/platform/Window.h"

namespace ocf {

InputSystem::InputSystem(EventDispatcher& dispatcher, Window* window)
    : m_dispatcher(dispatcher)
    , m_window(window)
{
    m_emptyGamepad = {};

    m_keyboardSubscription = m_dispatcher.subscribe<KeyboardEvent>(
        [this](const KeyboardEvent& event) {
            handleKeyboardEvent(event);
        }
    );

    m_mouseSubscription = m_dispatcher.subscribe<MouseEvent>(
        [this](const MouseEvent& event) {
            handleMouseEvent(event);
        }
    );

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

void InputSystem::setCursorMode(CursorMode mode)
{
    if (m_window != nullptr) {
        m_window->setCursorMode(mode);
    }
    m_mouse.m_cursorMode = mode;
}

void InputSystem::update()
{
    m_keyboard.advanceFrame();
    m_mouse.update();

    for (auto& gamepad : m_gamepads) {
        gamepad.update();
    }
}

void InputSystem::handleKeyboardEvent(const KeyboardEvent& event)
{
    if (event.getKeyCode() != KeyCode::Unknown) {
        m_keyboard.setButton(event.getKeyCode(), event.isPressed());
    }
}

void InputSystem::handleMouseEvent(const MouseEvent& event)
{
    switch (event.getMouseEventType()) {
    case MouseEvent::MouseEventType::Down:
        m_mouse.setButton(event.getMouseButton(), true);
        m_mouse.m_position = event.getPosition();
        break;
    case MouseEvent::MouseEventType::Up:
        m_mouse.setButton(event.getMouseButton(), false);
        m_mouse.m_position = event.getPosition();
        break;
    case MouseEvent::MouseEventType::Move:
        // Several move events may come in one frame
        m_mouse.m_delta += event.getDelta();
        m_mouse.m_position = event.getPosition();
        break;
    case MouseEvent::MouseEventType::Scroll:
        m_mouse.m_scroll += event.getScrollDelta();
        break;
    default:
        break;
    }
}

void InputSystem::handleGamepadConnectionEvent(const GamepadConnectionEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        if (event.isConnected()) {
            m_gamepads[slot].connect(event.getName());
        }
        else {
            // Release every button and center every axis, so nothing stays held after unplugging
            m_gamepads[slot].disconnect();
        }
    }
}

void InputSystem::handleGamepadButtonEvent(const GamepadButtonEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        m_gamepads[slot].setButton(event.getButton(), event.isPressed());
    }
}

void InputSystem::handleGamepadAxisEvent(const GamepadAxisEvent& event)
{
    const int slot = event.getSlot();
    if (slot >= 0 && slot < Gamepad::MaxGamepads) {
        m_gamepads[slot].setAxis(event.getAxis(), event.getValue());
    }
}

} // namespace ocf
