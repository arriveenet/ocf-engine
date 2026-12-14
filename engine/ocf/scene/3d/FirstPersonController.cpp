// SPDX-License-Identifier: MIT
#include "ocf/scene/3d/FirstPersonController.h"

#include "ocf/input/InputSystem.h"
#include "ocf/scene/3d/FirstPersonCamera.h"

namespace ocf {

namespace {

float axisOf(const Keyboard& keyboard, KeyCode negative, KeyCode positive)
{
    float value = 0.0f;
    if (keyboard.isPressed(positive)) {
        value += 1.0f;
    }
    if (keyboard.isPressed(negative)) {
        value -= 1.0f;
    }
    return value;
}

} // namespace

FirstPersonController::FirstPersonController(const InputSystem& input, FirstPersonCamera* camera)
    : m_input(input)
    , m_camera(camera)
{
}

FirstPersonController::~FirstPersonController()
{
}

void FirstPersonController::update(float deltaTime)
{
    if (m_camera == nullptr) {
        return;
    }

    if (!m_enabled) {
        m_camera->setMoveInput(math::vec3(0.0f, 0.0f, 0.0f));
        return;
    }

    const Keyboard& keyboard = m_input.getKeyboard();
    const Mouse& mouse = m_input.getMouse();
    const float ySign = m_invertY ? -1.0f : 1.0f;

    // Move: x right, y up, z forward
    math::vec3 move(axisOf(keyboard, m_bindings.left, m_bindings.right),
                    axisOf(keyboard, m_bindings.down, m_bindings.up),
                    axisOf(keyboard, m_bindings.back, m_bindings.forward));

    // Look: the mouse delta is +Y down, the camera looks up for +Y
    if (!m_mouseLookRequiresLock || mouse.getCursorMode() == CursorMode::Locked) {
        const math::vec2& delta = mouse.getDelta();
        m_camera->addLookInput(math::vec2(delta.x, -delta.y * ySign));
    }

    if (m_gamepadSlot >= 0) {
        const Gamepad& gamepad = m_input.getGamepad(m_gamepadSlot);
        if (gamepad.isConnected()) {
            const math::vec2 leftStick = gamepad.getLeftStick();
            move.x += leftStick.x;
            move.z += leftStick.y;

            // The camera scales the look input by its sensitivity; give it degrees instead
            const float sensitivity = m_camera->getLookSensitivity();
            if (sensitivity > 0.0f) {
                const math::vec2 rightStick = gamepad.getRightStick();
                const float scale = m_gamepadLookSpeed * deltaTime / sensitivity;
                m_camera->addLookInput(math::vec2(rightStick.x, rightStick.y * ySign) * scale);
            }
        }
    }

    m_camera->setMoveInput(move);
}

} // namespace ocf
