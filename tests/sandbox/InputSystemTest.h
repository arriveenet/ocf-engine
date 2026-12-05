// SPDX-License-Identifier: MIT
#pragma once

#include "TestBaseScene.h"

#include <ocf/core/event/EventDispatcher.h>
#include <ocf/input/Gamepad.h>

#include <array>
#include <deque>
#include <string>

/**
 * Shows the polled state of every gamepad slot and the gamepad events as they arrive.
 * Pressed and released last a single frame, so they are counted in onUpdate() and shown as counts.
 */
class InputSystemTest : public TestBaseScene {
public:
    void onEnter() override;
    void onExit() override;
    void onUpdate(float deltaTime) override;
    void onImGui() override;

private:
    struct ButtonCounts {
        int pressed = 0;
        int released = 0;
    };
    using SlotCounts = std::array<ButtonCounts, ocf::GamepadState::ButtonCount>;

    void drawGamepad(int slot, const ocf::Gamepad& gamepad);
    void addLog(std::string line);

    std::array<SlotCounts, ocf::Gamepad::MaxGamepads> m_counts{};
    std::deque<std::string> m_log;
    bool m_logAxes = false;

    ocf::Subscription m_connectionSubscription;
    ocf::Subscription m_buttonSubscription;
    ocf::Subscription m_axisSubscription;
};
