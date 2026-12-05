// SPDX-License-Identifier: MIT
#pragma once

#include "ocf/core/compiler.h"
#include "ocf/core/event/Event.h"
#include "ocf/input/Gamepad.h"

#include <string>

namespace ocf {

/** @brief Sent by Input when a gamepad is connected to or disconnected from a slot. */
class OCF_API GamepadConnectionEvent : public Event {
public:
    GamepadConnectionEvent(int slot, bool connected, const std::string& name = "")
        : Event(EventType::GamepadEvent)
        , m_slot(slot)
        , m_connected(connected)
        , m_name(name)
    {
    }

    int getSlot() const noexcept { return m_slot; }

    bool isConnected() const noexcept { return m_connected; }

    const std::string& getName() const noexcept { return m_name; }

private:
    int m_slot;
    bool m_connected;
    std::string m_name;
};

class OCF_API GamepadButtonEvent : public Event {
public:
    GamepadButtonEvent(int slot, GamepadButton button, bool pressed)
        : Event(EventType::GamepadEvent)
        , m_slot(slot)
        , m_button(button)
        , m_pressed(pressed)
    {
    }

    int getSlot() const noexcept { return m_slot; }

    GamepadButton getButton() const noexcept { return m_button; }

    bool isPressed() const noexcept { return m_pressed; }

private:
    int m_slot;
    GamepadButton m_button;
    bool m_pressed;
};

class OCF_API GamepadAxisEvent : public Event {
public:
    GamepadAxisEvent(int slot, GamepadAxis axis, float value)
        : Event(EventType::GamepadEvent)
        , m_slot(slot)
        , m_axis(axis)
        , m_value(value)
    {
    }

    int getSlot() const noexcept { return m_slot; }

    GamepadAxis getAxis() const noexcept { return m_axis; }

    float getValue() const noexcept { return m_value; }

private:
    int m_slot;
    GamepadAxis m_axis;
    float m_value;
};

} // namespace ocf
