// SPDX-License-Identifier: MIT
#include "ocf/platform/GamepadChanges.h"

#include "ocf/core/Logger.h"
#include "ocf/input/GamepadEvent.h"

namespace ocf {

void dispatchGamepadChanges(int slot, const GamepadState& previous,
                            const GamepadState& current, EventDispatcher& dispatcher)
{
 if (previous.connected && !current.connected) {
        // Dispatch connection change event
        GamepadConnectionEvent event(slot, false, current.name);
        dispatcher.dispatch(event);
        OCF_LOG_TRACE("Gamepad slot {} connection changed: {}", slot, current.connected);
    }

    // If the gamepad is not connected, no further events need to be dispatched.
    if (!current.connected) {
        return;
    }

    // Determine the base state for comparison. 
    // If the previous state was connected, use it; otherwise, use an empty state.
    const GamepadState empty{};
    const GamepadState base = previous.connected ? previous : empty;

    if (!previous.connected && current.connected) {
        GamepadConnectionEvent event(slot, true, current.name);
        dispatcher.dispatch(event);
        OCF_LOG_TRACE("Gamepad slot {} connection changed: {}", slot, current.connected);
    }

    for (size_t i = 0; i < GamepadState::ButtonCount; ++i) {
        if (base.buttons[i] != current.buttons[i]) {
            GamepadButtonEvent event(slot, static_cast<GamepadButton>(i), current.buttons[i]);
            dispatcher.dispatch(event);
            OCF_LOG_TRACE("Gamepad slot {} button {} changed: {}", slot, i, current.buttons[i]);
        }
    }
    for (size_t i = 0; i < GamepadState::AxisCount; ++i) {
        if (base.axes[i] != current.axes[i]) {
            GamepadAxisEvent event(slot, static_cast<GamepadAxis>(i), current.axes[i]);
            dispatcher.dispatch(event);
            OCF_LOG_TRACE("Gamepad slot {} axis {} changed: {}", slot, i, current.axes[i]);
        }
    }
}

} // namespace ocf
