// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/compiler.h"
#include "ocf/input/InputDevice.h"
#include "ocf/input/KeyCode.h"

#include <cstddef>

namespace ocf {

inline constexpr size_t KeyCount = static_cast<size_t>(KeyCode::Last) + 1;

/** @brief The keys of the keyboard. isPressed(), isJustPressed() and isJustReleased() come from InputDevice. */
class OCF_API Keyboard : public InputDevice<KeyCode, KeyCount> {
public:
    Keyboard() = default;

private:
    // Only InputSystem changes the state
    friend class InputSystem;
};

} // namespace ocf
