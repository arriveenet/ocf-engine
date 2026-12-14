// SPDX-License-Identifier: MIT
#include "InputSystemTest.h"

#include <ocf/core/Engine.h>
#include <ocf/input/GamepadEvent.h>
#include <ocf/input/InputSystem.h>

#include <imgui.h>

#include <format>

using namespace ocf;

namespace {

constexpr size_t MaxLogLines = 100;

constexpr std::array<const char*, GamepadState::ButtonCount> ButtonNames = {
    "South (A / Cross)", "East (B / Circle)", "West (X / Square)", "North (Y / Triangle)",
    "LeftBumper",        "RightBumper",       "Back",              "Start",
    "Guide",             "LeftThumb",         "RightThumb",        "DpadUp",
    "DpadRight",         "DpadDown",          "DpadLeft",
};

constexpr std::array<const char*, GamepadState::AxisCount> AxisNames = {
    "LeftX", "LeftY", "RightX", "RightY", "LeftTrigger", "RightTrigger",
};

// The aliases must name the same buttons as the positions
static_assert(GamepadButton::A == GamepadButton::South && GamepadButton::Cross == GamepadButton::South);
static_assert(GamepadButton::B == GamepadButton::East && GamepadButton::Circle == GamepadButton::East);
static_assert(GamepadButton::X == GamepadButton::West && GamepadButton::Square == GamepadButton::West);
static_assert(GamepadButton::Y == GamepadButton::North && GamepadButton::Triangle == GamepadButton::North);

/** Draws a stick as a circle (+Y up, so it is flipped for the screen), with the deadzone, the raw position (gray) and the result (green). */
void drawStick(const char* label, const math::vec2& raw, const math::vec2& filtered, float deadzone)
{
    constexpr float Radius = 50.0f;

    ImGui::BeginGroup();
    ImGui::TextUnformatted(label);

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 center(origin.x + Radius, origin.y + Radius);
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    drawList->AddCircle(center, Radius, IM_COL32(200, 200, 200, 255), 48);
    drawList->AddCircleFilled(center, Radius * deadzone, IM_COL32(120, 60, 60, 160), 32);
    drawList->AddCircleFilled(ImVec2(center.x + raw.x * Radius, center.y - raw.y * Radius), 4.0f,
                              IM_COL32(160, 160, 160, 255));
    drawList->AddCircleFilled(ImVec2(center.x + filtered.x * Radius, center.y - filtered.y * Radius),
                              5.0f, IM_COL32(80, 220, 80, 255));
    ImGui::Dummy(ImVec2(Radius * 2.0f, Radius * 2.0f));

    ImGui::Text("raw  %+.3f %+.3f", raw.x, raw.y);
    ImGui::Text("out  %+.3f %+.3f", filtered.x, filtered.y);
    ImGui::EndGroup();
}

} // namespace

void InputSystemTest::onEnter()
{
    initializeScene();

    EventDispatcher& dispatcher = getEngine().getEventDispatcher();

    m_connectionSubscription = dispatcher.subscribe<GamepadConnectionEvent>(
        [this](const GamepadConnectionEvent& event) {
            addLog(std::format("[{}] {} \"{}\"", event.getSlot(),
                               event.isConnected() ? "connected" : "disconnected", event.getName()));
        });

    m_buttonSubscription = dispatcher.subscribe<GamepadButtonEvent>(
        [this](const GamepadButtonEvent& event) {
            addLog(std::format("[{}] {} {}", event.getSlot(),
                               ButtonNames[static_cast<size_t>(event.getButton())],
                               event.isPressed() ? "down" : "up"));
        });

    m_axisSubscription = dispatcher.subscribe<GamepadAxisEvent>(
        [this](const GamepadAxisEvent& event) {
            if (m_logAxes) {
                addLog(std::format("[{}] {} {:+.3f}", event.getSlot(),
                                   AxisNames[static_cast<size_t>(event.getAxis())], event.getValue()));
            }
        });
}

void InputSystemTest::onExit()
{
    m_connectionSubscription = {};
    m_buttonSubscription = {};
    m_axisSubscription = {};
}

void InputSystemTest::onUpdate(float /*deltaTime*/)
{
    const InputSystem& input = getEngine().getInputSystem();

    for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
        const Gamepad& gamepad = input.getGamepad(slot);
        for (size_t i = 0; i < GamepadState::ButtonCount; ++i) {
            const auto button = static_cast<GamepadButton>(i);
            if (gamepad.isJustPressed(button)) {
                m_counts[slot][i].pressed++;
            }
            if (gamepad.isJustReleased(button)) {
                m_counts[slot][i].released++;
            }
        }
    }
}

void InputSystemTest::onImGui()
{
    InputSystem& input = getEngine().getInputSystem();

    ImGui::SetNextWindowSize(ImVec2(560, 640), ImGuiCond_FirstUseEver);
    ImGui::Begin("InputSystemTest");

    float deadzone = input.getDeadzone();
    if (ImGui::SliderFloat("Deadzone", &deadzone, 0.0f, 0.9f)) {
        input.setDeadzone(deadzone);
    }

    if (ImGui::BeginTabBar("Slots")) {
        for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
            const Gamepad& gamepad = input.getGamepad(slot);
            const std::string tab =
                std::format("Slot {}{}###slot{}", slot, gamepad.isConnected() ? " *" : "", slot);
            if (ImGui::BeginTabItem(tab.c_str())) {
                drawGamepad(slot, gamepad);
                ImGui::EndTabItem();
            }
        }
        ImGui::EndTabBar();
    }

    ImGui::SeparatorText("Events");
    ImGui::Checkbox("Log axis events", &m_logAxes);
    ImGui::SameLine();
    if (ImGui::Button("Clear log")) {
        m_log.clear();
    }
    if (ImGui::BeginChild("Log", ImVec2(0, 160), ImGuiChildFlags_Borders)) {
        for (const std::string& line : m_log) {
            ImGui::TextUnformatted(line.c_str());
        }
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) {
            ImGui::SetScrollHereY(1.0f);
        }
    }
    ImGui::EndChild();

    ImGui::End();
}

void InputSystemTest::drawGamepad(int slot, const Gamepad& gamepad)
{
    ImGui::Text("Connected: %s", gamepad.isConnected() ? "yes" : "no");

    // Disconnecting must release every button and center every axis, so the
    // values below are shown even when no gamepad is connected
    if (ImGui::BeginTable("Buttons", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Button");
        ImGui::TableSetupColumn("Down");
        ImGui::TableSetupColumn("Pressed");
        ImGui::TableSetupColumn("Released");
        ImGui::TableHeadersRow();

        for (size_t i = 0; i < GamepadState::ButtonCount; ++i) {
            const bool down = gamepad.isPressed(static_cast<GamepadButton>(i));
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(ButtonNames[i]);
            ImGui::TableNextColumn();
            if (down) {
                ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.3f, 1.0f), "DOWN");
            }
            ImGui::TableNextColumn();
            ImGui::Text("%d", m_counts[slot][i].pressed);
            ImGui::TableNextColumn();
            ImGui::Text("%d", m_counts[slot][i].released);
        }
        ImGui::EndTable();
    }
    if (ImGui::Button("Reset counts")) {
        m_counts[slot] = {};
    }

    ImGui::SeparatorText("Sticks");
    const math::vec2 leftRaw(gamepad.getAxis(GamepadAxis::LeftX), gamepad.getAxis(GamepadAxis::LeftY));
    const math::vec2 rightRaw(gamepad.getAxis(GamepadAxis::RightX), gamepad.getAxis(GamepadAxis::RightY));
    drawStick("Left", leftRaw, gamepad.getLeftStick(), gamepad.getDeadzone());
    ImGui::SameLine(0.0f, 40.0f);
    drawStick("Right", rightRaw, gamepad.getRightStick(), gamepad.getDeadzone());

    ImGui::SeparatorText("Triggers (0 = released, 1 = fully pressed)");
    const float leftTrigger = gamepad.getAxis(GamepadAxis::LeftTrigger);
    const float rightTrigger = gamepad.getAxis(GamepadAxis::RightTrigger);
    ImGui::ProgressBar(leftTrigger, ImVec2(200, 0), std::format("L raw {:.3f}", leftTrigger).c_str());
    ImGui::SameLine();
    ImGui::Text("out %.3f", gamepad.getLeftTrigger());
    ImGui::ProgressBar(rightTrigger, ImVec2(200, 0), std::format("R raw {:.3f}", rightTrigger).c_str());
    ImGui::SameLine();
    ImGui::Text("out %.3f", gamepad.getRightTrigger());
}

void InputSystemTest::addLog(std::string line)
{
    m_log.push_back(std::move(line));
    if (m_log.size() > MaxLogLines) {
        m_log.pop_front();
    }
}
