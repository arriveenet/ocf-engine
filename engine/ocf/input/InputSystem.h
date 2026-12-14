// SPDX-License-Identifier: MIT
#pragma once
#include "ocf/core/event/EventDispatcher.h"
#include "ocf/input/Gamepad.h"
#include "ocf/input/GamepadEvent.h"
#include "ocf/input/Keyboard.h"
#include "ocf/input/Mouse.h"

#include <array>

namespace ocf {

class KeyboardEvent;
class MouseEvent;
class Window;

/**
 * @brief Polled state of the keyboard, the mouse and the gamepads.
 *
 * The state is built from the input events of the frame. Input that Dear ImGui captures does
 * not reach it. Pressed and released hold for the frame in which the change happened.
 */
class OCF_API InputSystem {
public:
    /**
     * @param dispatcher Event dispatcher the input events come from
     * @param window Window whose cursor setCursorMode() changes; may be null
     */
    explicit InputSystem(EventDispatcher& dispatcher, Window* window = nullptr);

    const Keyboard& getKeyboard() const noexcept { return m_keyboard; }

    const Mouse& getMouse() const noexcept { return m_mouse; }

    const Gamepad& getGamepad(int slot) const noexcept;

    /**
     * @brief Shows, hides or locks the cursor.
     *
     * While locked, the cursor is hidden and the mouse delta keeps going past the window edges,
     * as needed by a first-person camera.
     */
    void setCursorMode(CursorMode mode);

    /** @brief Sets the deadzone of the sticks and triggers of every gamepad. */
    void setDeadzone(float deadzone) noexcept;
    float getDeadzone() const noexcept { return m_emptyGamepad.getDeadzone(); }

    /** @brief Called once at the end of Engine::update(). */
    void update();

private:
    void handleKeyboardEvent(const KeyboardEvent& event);
    void handleMouseEvent(const MouseEvent& event);
    void handleGamepadConnectionEvent(const GamepadConnectionEvent& event);
    void handleGamepadButtonEvent(const GamepadButtonEvent& event);
    void handleGamepadAxisEvent(const GamepadAxisEvent& event);

private:
    EventDispatcher& m_dispatcher;
    Window* m_window = nullptr;
    Keyboard m_keyboard;
    Mouse m_mouse;
    Gamepad m_emptyGamepad;
    std::array<Gamepad, Gamepad::MaxGamepads> m_gamepads;
    Subscription m_keyboardSubscription;
    Subscription m_mouseSubscription;
    Subscription m_gamepadConnectionSubscription;
    Subscription m_gamepadButtonSubscription;
    Subscription m_gamepadAxisSubscription;
};

} // namespace ocf
