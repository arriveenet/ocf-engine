// SPDX-License-Identifier: MIT
#pragma once
#include "ocf/core/event/EventDispatcher.h"
#include "ocf/input/Gamepad.h"
#include "ocf/input/GamepadEvent.h"

#include <array>

namespace ocf {

class OCF_API InputSystem {
public:
    explicit InputSystem(EventDispatcher& dispatcher);

    const Gamepad& getGamepad(int slot) const noexcept;

    /** @brief Sets the deadzone of the sticks and triggers of every gamepad. */
    void setDeadzone(float deadzone) noexcept;
    float getDeadzone() const noexcept { return m_emptyGamepad.getDeadzone(); }

    /** @brief Called once at the end of Engine::update(). */
    void update();

private:
    void handleGamepadConnectionEvent(const GamepadConnectionEvent& event);
    void handleGamepadButtonEvent(const GamepadButtonEvent& event);
    void handleGamepadAxisEvent(const GamepadAxisEvent& event);

private:
    EventDispatcher& m_dispatcher;
    Gamepad m_emptyGamepad;
    std::array<Gamepad, Gamepad::MaxGamepads> m_gamepads;
    Subscription m_gamepadConnectionSubscription;
    Subscription m_gamepadButtonSubscription;
    Subscription m_gamepadAxisSubscription;
};

} // namespace ocf
