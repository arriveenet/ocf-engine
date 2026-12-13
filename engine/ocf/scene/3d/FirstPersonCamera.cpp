// SPDX-License-Identifier: MIT
#include "ocf/scene/3d/FirstPersonCamera.h"

#include "ocf/math/geometric.h"

#include <cmath>

namespace ocf {

namespace {

constexpr float MaxPitchLimit = 89.9f;

} // namespace

FirstPersonCamera::FirstPersonCamera()
{
    updateView();
}

FirstPersonCamera::~FirstPersonCamera()
{
}

void FirstPersonCamera::update(float deltaTime)
{
    // Look
    m_yaw += m_lookInput.x * m_lookSensitivity;
    m_pitch += m_lookInput.y * m_lookSensitivity;
    m_lookInput = math::vec2(0.0f, 0.0f);

    m_yaw = std::remainder(m_yaw, 360.0f);
    m_pitch = math::clamp(m_pitch, -m_pitchLimit, m_pitchLimit);

    // Move on the ground plane, so looking up or down does not change the height
    math::vec3 axis = m_moveInput;
    const float length = math::length(axis);
    if (length > 1.0f) {
        axis = axis / length;
    }

    if (length > 0.0f) {
        const float yaw = math::radians(m_yaw);
        const math::vec3 forward(std::sin(yaw), 0.0f, -std::cos(yaw));
        const math::vec3 right = getRight();
        const math::vec3 up(0.0f, 1.0f, 0.0f);

        const math::vec3 velocity = right * axis.x + up * axis.y + forward * axis.z;
        m_eye += velocity * (m_moveSpeed * deltaTime);
    }

    updateView();

    Camera::update(deltaTime);
}

void FirstPersonCamera::lookAt(const math::vec3& eye, const math::vec3& center,
                               const math::vec3& /*up*/)
{
    m_eye = eye;

    const math::vec3 offset = center - eye;
    if (math::length(offset) > 0.0f) {
        const math::vec3 direction = math::normalize(offset);
        m_yaw = math::degrees(std::atan2(direction.x, -direction.z));
        m_pitch = math::clamp(math::degrees(std::asin(math::clamp(direction.y, -1.0f, 1.0f))),
                              -m_pitchLimit, m_pitchLimit);
    }

    updateView();
}

void FirstPersonCamera::addLookInput(const math::vec2& delta)
{
    m_lookInput += delta;
}

void FirstPersonCamera::setMoveInput(const math::vec3& axis)
{
    m_moveInput = axis;
}

void FirstPersonCamera::setEyePosition(const math::vec3& position)
{
    m_eye = position;
    updateView();
}

void FirstPersonCamera::setYawPitch(float yaw, float pitch)
{
    m_yaw = yaw;
    m_pitch = math::clamp(pitch, -m_pitchLimit, m_pitchLimit);
    updateView();
}

math::vec3 FirstPersonCamera::getForward() const
{
    const float yaw = math::radians(m_yaw);
    const float pitch = math::radians(m_pitch);
    return math::vec3(std::cos(pitch) * std::sin(yaw), std::sin(pitch),
                      -std::cos(pitch) * std::cos(yaw));
}

math::vec3 FirstPersonCamera::getRight() const
{
    const float yaw = math::radians(m_yaw);
    return math::vec3(std::cos(yaw), 0.0f, std::sin(yaw));
}

void FirstPersonCamera::setPitchLimit(float limit)
{
    m_pitchLimit = math::clamp(limit, 0.0f, MaxPitchLimit);
    m_pitch = math::clamp(m_pitch, -m_pitchLimit, m_pitchLimit);
}

void FirstPersonCamera::updateView()
{
    Camera::lookAt(m_eye, m_eye + getForward(), math::vec3(0.0f, 1.0f, 0.0f));
}

} // namespace ocf
