// SPDX-License-Identifier: MIT
#pragma once

#include <bitset>
#include <cstddef>

namespace ocf {

/**
 * @brief Maps a button to its bit in InputDevice. Specialize it for buttons that are not
 * numbered from 0 (e.g. MouseButton, which is a bit flag).
 */
template <typename Button>
struct InputButtonTraits {
    static constexpr size_t toIndex(Button button) noexcept
    {
        return static_cast<size_t>(button);
    }
};

/**
 * @brief Buttons of an input device, as they were this frame and the previous one.
 *
 * Shared by Keyboard, Mouse and Gamepad. It is a template, not a virtual interface, so each
 * device keeps its own button type: keyboard.isPressed(GamepadButton::A) does not compile.
 *
 * Only InputSystem changes the state, through the derived classes.
 */
template <typename Button, size_t Count>
class InputDevice {
public:
    using ButtonType = Button;
    static constexpr size_t ButtonCount = Count;

    /** @brief Whether the button is held. */
    bool isPressed(Button button) const noexcept
    {
        const size_t index = toIndex(button);
        return index < Count && m_current[index];
    }

    /** @brief Whether the button went down this frame. */
    bool isJustPressed(Button button) const noexcept
    {
        const size_t index = toIndex(button);
        return index < Count && m_current[index] && !m_previous[index];
    }

    /** @brief Whether the button went up this frame. */
    bool isJustReleased(Button button) const noexcept
    {
        const size_t index = toIndex(button);
        return index < Count && !m_current[index] && m_previous[index];
    }

    bool isAnyPressed() const noexcept { return m_current.any(); }

    bool isAnyJustPressed() const noexcept { return (m_current & ~m_previous).any(); }

protected:
    InputDevice() = default;
    ~InputDevice() = default;

    void setButton(Button button, bool down) noexcept
    {
        const size_t index = toIndex(button);
        if (index < Count) {
            m_current[index] = down;
        }
    }

    /** @brief Releases every button, e.g. when the device is unplugged. */
    void releaseAll() noexcept { m_current.reset(); }

    /** @brief Makes this frame's state the previous one. Called once at the end of a frame. */
    void advanceFrame() noexcept { m_previous = m_current; }

private:
    /** @brief Index of the button's bit, or Count or more if the button is invalid. */
    static constexpr size_t toIndex(Button button) noexcept
    {
        return InputButtonTraits<Button>::toIndex(button);
    }

    std::bitset<Count> m_previous;
    std::bitset<Count> m_current;
};

} // namespace ocf
