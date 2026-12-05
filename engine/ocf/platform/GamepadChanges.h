// SPDX-License-Identifier: MIT
#pragma once
#include "ocf/core/compiler.h"
#include "ocf/core/event/EventDispatcher.h"
#include "ocf/input/Gamepad.h"

namespace ocf {

/**
 * @brief Dispatches the events that turn @p previous into @p current for one slot.
 *
 * Connection first, then buttons and axes. A newly connected gamepad is compared with a
 * released one, so buttons held while plugging in are still pressed. A disconnection sends
 * only the disconnection event. Does not call GLFW, so it can be tested on its own.
 */
OCF_API void dispatchGamepadChanges(int slot, const GamepadState& previous,
                                    const GamepadState& current, EventDispatcher& dispatcher);

} // namespace ocf
