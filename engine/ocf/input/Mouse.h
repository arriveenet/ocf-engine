// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/compiler.h"
#include "ocf/input/InputDevice.h"
#include "ocf/math/vec2.h"

#include <bit>
#include <cstddef>

namespace ocf {

enum class MouseButton {
    Button1 = (1 << 0),
    Button2 = (1 << 1),
    Button3 = (1 << 2),
    Button4 = (1 << 3),
    Button5 = (1 << 4),
    Button6 = (1 << 5),
    Button7 = (1 << 6),
    Button8 = (1 << 7),
    ButtonMax = (1 << 8),
    Left = Button1,
    Right = Button2,
    Middle = Button3
};

inline constexpr size_t MouseButtonCount = 8;

/** @brief MouseButton is a bit flag: Button1 is bit 0, Button2 bit 1 and so on. */
template <>
struct InputButtonTraits<MouseButton> {
    static constexpr size_t toIndex(MouseButton button) noexcept
    {
        const unsigned value = static_cast<unsigned>(button);
        if (!std::has_single_bit(value)) {
            return MouseButtonCount; // Invalid: no button or several
        }
        return static_cast<size_t>(std::countr_zero(value));
    }
};

/** @brief How the cursor behaves over the window. */
enum class CursorMode {
    Normal, //!< Visible and free to leave the window
    Hidden, //!< Hidden while over the window, free to leave it
    Locked, //!< Hidden and held in the window; the mouse delta is unbounded (first-person cameras)
};

/** @brief The buttons, position and movement of the mouse. */
class OCF_API Mouse : public InputDevice<MouseButton, MouseButtonCount> {
public:
    Mouse() = default;

    /** @brief Cursor position in window coordinates (origin at the top left). */
    const math::vec2& getPosition() const noexcept { return m_position; }

    /** @brief Movement of the mouse during this frame, in pixels (+X right, +Y down). */
    const math::vec2& getDelta() const noexcept { return m_delta; }

    /** @brief Scroll during this frame. */
    const math::vec2& getScrollDelta() const noexcept { return m_scroll; }

    CursorMode getCursorMode() const noexcept { return m_cursorMode; }

private:
    // Only InputSystem changes the state
    void update() noexcept
    {
        advanceFrame();

        // The delta and the scroll are per frame
        m_delta = math::vec2(0.0f, 0.0f);
        m_scroll = math::vec2(0.0f, 0.0f);
    }

    math::vec2 m_position = {0.0f, 0.0f};
    math::vec2 m_delta = {0.0f, 0.0f};
    math::vec2 m_scroll = {0.0f, 0.0f};
    CursorMode m_cursorMode = CursorMode::Normal;

    friend class InputSystem;
};

} // namespace ocf
