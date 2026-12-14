// SPDX-License-Identifier: MIT
#include "Gamepad.h"

#include "ocf/math/geometric.h"

namespace ocf {

float Gamepad::applyDeadzone(float value, float deadzone, float maxValue)
{
    float result = 0.0f;

    const float absValue = std::abs(value);

    if (absValue > deadzone) {
        result = (absValue - deadzone) / (maxValue - deadzone);
        if (value < 0)
            result = -result;
    }
    return result;
}

math::vec2 Gamepad::applyDeadzone(const math::vec2& stick, float deadzone, float maxLength)
{
   const float length = math::length(stick);

   // If the stick's length is less than the deadzone, consider it as zero.
   if (length < deadzone) {
       return math::vec2(0.0f, 0.0f);
   }
   else {
       // Scale the stick vector to account for the deadzone
       const float scale = (length - deadzone) / (maxLength - deadzone);
       return stick * (scale / length);
   }
}

Gamepad::Gamepad(float deadzone, float maxLength)
    : m_deadzone(deadzone)
    , m_maxLength(maxLength)
{
}

math::vec2 Gamepad::getLeftStick() const
{
    math::vec2 axes(m_axes[static_cast<size_t>(GamepadAxis::LeftX)],
                    m_axes[static_cast<size_t>(GamepadAxis::LeftY)]);
    return applyDeadzone(axes, m_deadzone, m_maxLength);
}

math::vec2 Gamepad::getRightStick() const
{
    math::vec2 axes(m_axes[static_cast<size_t>(GamepadAxis::RightX)],
                    m_axes[static_cast<size_t>(GamepadAxis::RightY)]);
    return applyDeadzone(axes, m_deadzone, m_maxLength);
}

float Gamepad::getLeftTrigger() const
{
    const float value = m_axes[static_cast<size_t>(GamepadAxis::LeftTrigger)];
    return applyDeadzone(value, m_deadzone);
}

float Gamepad::getRightTrigger() const
{
    const float value = m_axes[static_cast<size_t>(GamepadAxis::RightTrigger)];
    return applyDeadzone(value, m_deadzone);
}

float Gamepad::getAxis(GamepadAxis axis) const
{
    return m_axes[static_cast<size_t>(axis)];
}

void Gamepad::connect(const std::string& name)
{
    m_connected = true;
    m_name = name;
}

void Gamepad::disconnect()
{
    m_connected = false;
    m_name.clear();
    m_axes = {};
    releaseAll();
}

void Gamepad::setAxis(GamepadAxis axis, float value) noexcept
{
    const size_t index = static_cast<size_t>(axis);
    if (index < m_axes.size()) {
        m_axes[index] = value;
    }
}

} // namespace ocf
