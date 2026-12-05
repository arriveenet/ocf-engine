// SPDX-License-Identifier: MIT
#include "ocf/core/event/EventDispatcher.h"
#include "ocf/input/Gamepad.h"
#include "ocf/input/GamepadEvent.h"
#include "ocf/input/InputSystem.h"
#include "ocf/platform/GLFWGamepadPoller.h"
#include "ocf/platform/GamepadChanges.h"

#include <gtest/gtest.h>

#include <vector>

using namespace ocf;

namespace {

// The aliases name the same buttons as the positions
static_assert(GamepadButton::A == GamepadButton::South && GamepadButton::Cross == GamepadButton::South);
static_assert(GamepadButton::B == GamepadButton::East && GamepadButton::Circle == GamepadButton::East);
static_assert(GamepadButton::X == GamepadButton::West && GamepadButton::Square == GamepadButton::West);
static_assert(GamepadButton::Y == GamepadButton::North && GamepadButton::Triangle == GamepadButton::North);

size_t index(GamepadButton button)
{
    return static_cast<size_t>(button);
}

size_t index(GamepadAxis axis)
{
    return static_cast<size_t>(axis);
}

/** Sends gamepad events to an InputSystem, as the platform would. */
class InputSystemTest : public ::testing::Test {
protected:
    void connect(int slot, const std::string& name = "Test Pad")
    {
        GamepadConnectionEvent event(slot, true, name);
        dispatcher.dispatch(event);
    }

    void disconnect(int slot)
    {
        GamepadConnectionEvent event(slot, false);
        dispatcher.dispatch(event);
    }

    void button(int slot, GamepadButton button, bool pressed)
    {
        GamepadButtonEvent event(slot, button, pressed);
        dispatcher.dispatch(event);
    }

    void axis(int slot, GamepadAxis axis, float value)
    {
        GamepadAxisEvent event(slot, axis, value);
        dispatcher.dispatch(event);
    }

    EventDispatcher dispatcher;
    InputSystem input{dispatcher};
};

/** One event that dispatchGamepadChanges sent. */
struct Recorded {
    enum class Kind { Connected, Disconnected, Button, Axis };

    Kind kind;
    int slot = 0;
    size_t index = 0;
    bool pressed = false;
    float value = 0.0f;
};

/** Records every gamepad event in the order it is dispatched. */
class GamepadChangesTest : public ::testing::Test {
protected:
    GamepadChangesTest()
    {
        m_connection = dispatcher.subscribe<GamepadConnectionEvent>([this](GamepadConnectionEvent& e) {
            events.push_back({e.isConnected() ? Recorded::Kind::Connected : Recorded::Kind::Disconnected,
                              e.getSlot()});
        });
        m_button = dispatcher.subscribe<GamepadButtonEvent>([this](GamepadButtonEvent& e) {
            events.push_back({Recorded::Kind::Button, e.getSlot(), index(e.getButton()), e.isPressed()});
        });
        m_axis = dispatcher.subscribe<GamepadAxisEvent>([this](GamepadAxisEvent& e) {
            events.push_back({Recorded::Kind::Axis, e.getSlot(), index(e.getAxis()), false, e.getValue()});
        });
    }

    static GamepadState connectedState()
    {
        GamepadState state;
        state.connected = true;
        state.name = "Test Pad";
        return state;
    }

    EventDispatcher dispatcher;
    std::vector<Recorded> events;

private:
    Subscription m_connection;
    Subscription m_button;
    Subscription m_axis;
};

} // namespace

// ------------------------------------------------------------------------------------------------
// InputSystem and Gamepad
// ------------------------------------------------------------------------------------------------

TEST_F(InputSystemTest, SlotsStartDisconnectedAndReleased)
{
    for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
        const Gamepad& gamepad = input.getGamepad(slot);
        EXPECT_FALSE(gamepad.isConnected());
        for (size_t i = 0; i < GamepadState::ButtonCount; ++i) {
            EXPECT_FALSE(gamepad.isDown(static_cast<GamepadButton>(i)));
        }
        for (size_t i = 0; i < GamepadState::AxisCount; ++i) {
            EXPECT_EQ(gamepad.getAxis(static_cast<GamepadAxis>(i)), 0.0f);
        }
    }
}

TEST_F(InputSystemTest, ConnectionEventConnectsOnlyItsSlot)
{
    connect(1);

    EXPECT_FALSE(input.getGamepad(0).isConnected());
    EXPECT_TRUE(input.getGamepad(1).isConnected());
    EXPECT_FALSE(input.getGamepad(2).isConnected());
}

TEST_F(InputSystemTest, PressedLastsUntilTheEndOfTheFrame)
{
    connect(0);
    button(0, GamepadButton::South, true);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_TRUE(gamepad.isDown(GamepadButton::South));
    EXPECT_TRUE(gamepad.isPressed(GamepadButton::South));
    EXPECT_FALSE(gamepad.isReleased(GamepadButton::South));
    EXPECT_FALSE(gamepad.isDown(GamepadButton::East));

    input.update();
    EXPECT_TRUE(gamepad.isDown(GamepadButton::South));
    EXPECT_FALSE(gamepad.isPressed(GamepadButton::South));

    button(0, GamepadButton::South, false);
    EXPECT_FALSE(gamepad.isDown(GamepadButton::South));
    EXPECT_TRUE(gamepad.isReleased(GamepadButton::South));

    input.update();
    EXPECT_FALSE(gamepad.isReleased(GamepadButton::South));
}

TEST_F(InputSystemTest, AliasesReadTheSameButton)
{
    connect(0);
    button(0, GamepadButton::Cross, true);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_TRUE(gamepad.isDown(GamepadButton::South));
    EXPECT_TRUE(gamepad.isDown(GamepadButton::A));
}

TEST_F(InputSystemTest, AxisEventSetsTheRawValue)
{
    connect(0);
    axis(0, GamepadAxis::RightY, -0.25f);
    axis(0, GamepadAxis::LeftTrigger, 0.75f);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_FLOAT_EQ(gamepad.getAxis(GamepadAxis::RightY), -0.25f);
    EXPECT_FLOAT_EQ(gamepad.getAxis(GamepadAxis::LeftTrigger), 0.75f);
    EXPECT_EQ(gamepad.getAxis(GamepadAxis::LeftX), 0.0f);
}

TEST_F(InputSystemTest, DisconnectionReleasesButtonsAndCentersAxes)
{
    connect(0);
    button(0, GamepadButton::North, true);
    axis(0, GamepadAxis::LeftX, 0.8f);
    axis(0, GamepadAxis::RightTrigger, 1.0f);
    input.update();

    disconnect(0);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_FALSE(gamepad.isConnected());
    EXPECT_FALSE(gamepad.isDown(GamepadButton::North));
    EXPECT_TRUE(gamepad.isReleased(GamepadButton::North));
    EXPECT_EQ(gamepad.getAxis(GamepadAxis::LeftX), 0.0f);
    EXPECT_EQ(gamepad.getAxis(GamepadAxis::RightTrigger), 0.0f);
    EXPECT_EQ(gamepad.getLeftStick(), math::vec2(0.0f, 0.0f));
}

TEST_F(InputSystemTest, ButtonHeldWhileUnpluggingIsNotHeldAfterReconnecting)
{
    // The poller and the input system together, as GLFWGamepadPoller::poll() drives them
    GamepadState held;
    held.connected = true;
    held.buttons[index(GamepadButton::East)] = true;
    const GamepadState unplugged;
    GamepadState replugged;
    replugged.connected = true;

    dispatchGamepadChanges(0, GamepadState{}, held, dispatcher);
    input.update();
    dispatchGamepadChanges(0, held, unplugged, dispatcher);
    input.update();
    dispatchGamepadChanges(0, unplugged, replugged, dispatcher);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_TRUE(gamepad.isConnected());
    EXPECT_FALSE(gamepad.isDown(GamepadButton::East));
    EXPECT_FALSE(gamepad.isPressed(GamepadButton::East));
}

TEST_F(InputSystemTest, OutOfRangeSlotsAreIgnoredAndReadAsEmpty)
{
    connect(Gamepad::MaxGamepads);
    button(Gamepad::MaxGamepads, GamepadButton::South, true);
    axis(-1, GamepadAxis::LeftX, 1.0f);

    for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
        EXPECT_FALSE(input.getGamepad(slot).isConnected());
        EXPECT_FALSE(input.getGamepad(slot).isDown(GamepadButton::South));
        EXPECT_EQ(input.getGamepad(slot).getAxis(GamepadAxis::LeftX), 0.0f);
    }

    const Gamepad& empty = input.getGamepad(Gamepad::MaxGamepads);
    EXPECT_FALSE(empty.isConnected());
    EXPECT_FALSE(empty.isDown(GamepadButton::South));
    EXPECT_EQ(&empty, &input.getGamepad(-1));
}

TEST_F(InputSystemTest, SetDeadzoneAppliesToEveryGamepad)
{
    input.setDeadzone(0.3f);

    EXPECT_FLOAT_EQ(input.getDeadzone(), 0.3f);
    for (int slot = 0; slot < Gamepad::MaxGamepads; ++slot) {
        EXPECT_FLOAT_EQ(input.getGamepad(slot).getDeadzone(), 0.3f);
    }
    EXPECT_FLOAT_EQ(input.getGamepad(Gamepad::MaxGamepads).getDeadzone(), 0.3f);
}

TEST_F(InputSystemTest, SticksAndTriggersApplyTheDeadzone)
{
    input.setDeadzone(0.2f);
    connect(0);
    axis(0, GamepadAxis::LeftX, 0.1f);       // inside the deadzone
    axis(0, GamepadAxis::RightX, 1.0f);      // full right
    axis(0, GamepadAxis::LeftTrigger, 0.6f);

    const Gamepad& gamepad = input.getGamepad(0);
    EXPECT_EQ(gamepad.getLeftStick(), math::vec2(0.0f, 0.0f));
    EXPECT_FLOAT_EQ(gamepad.getRightStick().x, 1.0f);
    EXPECT_FLOAT_EQ(gamepad.getRightStick().y, 0.0f);
    EXPECT_FLOAT_EQ(gamepad.getLeftTrigger(), 0.5f);  // (0.6 - 0.2) / (1 - 0.2)
    EXPECT_FLOAT_EQ(gamepad.getAxis(GamepadAxis::LeftX), 0.1f);  // raw value is untouched
}

// ------------------------------------------------------------------------------------------------
// Gamepad::applyDeadzone
// ------------------------------------------------------------------------------------------------

TEST(GamepadDeadzoneTest, ValueInsideTheDeadzoneIsZero)
{
    EXPECT_EQ(Gamepad::applyDeadzone(0.1f, 0.2f), 0.0f);
    EXPECT_EQ(Gamepad::applyDeadzone(-0.2f, 0.2f), 0.0f);
}

TEST(GamepadDeadzoneTest, ValueIsRescaledAndKeepsItsSign)
{
    EXPECT_FLOAT_EQ(Gamepad::applyDeadzone(1.0f, 0.2f), 1.0f);
    EXPECT_FLOAT_EQ(Gamepad::applyDeadzone(-1.0f, 0.2f), -1.0f);
    EXPECT_FLOAT_EQ(Gamepad::applyDeadzone(0.6f, 0.2f), 0.5f);
    EXPECT_FLOAT_EQ(Gamepad::applyDeadzone(-0.6f, 0.2f), -0.5f);
}

TEST(GamepadDeadzoneTest, StickInsideTheDeadzoneIsZero)
{
    // Each axis is below 0.2, and so is the length (about 0.18)
    EXPECT_EQ(Gamepad::applyDeadzone(math::vec2(0.13f, 0.13f), 0.2f), math::vec2(0.0f, 0.0f));
}

TEST(GamepadDeadzoneTest, StickDeadzoneIsCircular)
{
    // Each axis is below 0.2, but the length (about 0.25) is not
    const math::vec2 result = Gamepad::applyDeadzone(math::vec2(0.18f, 0.18f), 0.2f);
    EXPECT_GT(result.x, 0.0f);
    EXPECT_GT(result.y, 0.0f);
}

TEST(GamepadDeadzoneTest, StickKeepsItsDirectionAndFullLength)
{
    const math::vec2 result = Gamepad::applyDeadzone(math::vec2(0.6f, -0.8f), 0.2f);
    EXPECT_FLOAT_EQ(result.x, 0.6f);
    EXPECT_FLOAT_EQ(result.y, -0.8f);
}

TEST(GamepadDeadzoneTest, StickIsRescaledFromTheDeadzoneEdge)
{
    // Length 0.6 with deadzone 0.2 → (0.6 - 0.2) / (1 - 0.2) = 0.5, pointing up
    const math::vec2 result = Gamepad::applyDeadzone(math::vec2(0.0f, 0.6f), 0.2f);
    EXPECT_FLOAT_EQ(result.x, 0.0f);
    EXPECT_FLOAT_EQ(result.y, 0.5f);
}

// ------------------------------------------------------------------------------------------------
// dispatchGamepadChanges and the GLFW conversions
// ------------------------------------------------------------------------------------------------

namespace {

/** The conversions are members of the poller. Constructing one does not call GLFW. */
class GLFWGamepadConversionTest : public ::testing::Test {
protected:
    EventDispatcher dispatcher;
    GLFWGamepadPoller poller{dispatcher};
};

} // namespace

TEST_F(GLFWGamepadConversionTest, StickYIsFlippedToPointUp)
{
    EXPECT_FLOAT_EQ(poller.convertGLFWStickYValue(-1.0f), 1.0f);  // GLFW up
    EXPECT_FLOAT_EQ(poller.convertGLFWStickYValue(1.0f), -1.0f);  // GLFW down
    EXPECT_EQ(poller.convertGLFWStickYValue(0.0f), 0.0f);
}

TEST_F(GLFWGamepadConversionTest, TriggerIsConvertedToZeroToOne)
{
    EXPECT_FLOAT_EQ(poller.convertGLFWTriggerValue(-1.0f), 0.0f);
    EXPECT_FLOAT_EQ(poller.convertGLFWTriggerValue(0.0f), 0.5f);
    EXPECT_FLOAT_EQ(poller.convertGLFWTriggerValue(1.0f), 1.0f);
}

TEST_F(GamepadChangesTest, NoChangeDispatchesNothing)
{
    dispatchGamepadChanges(0, GamepadState{}, GamepadState{}, dispatcher);

    GamepadState state = connectedState();
    state.buttons[index(GamepadButton::Start)] = true;
    state.axes[index(GamepadAxis::LeftY)] = 0.5f;
    dispatchGamepadChanges(0, state, state, dispatcher);

    EXPECT_TRUE(events.empty());
}

TEST_F(GamepadChangesTest, ConnectionComesFirstAndHeldInputIsSent)
{
    GamepadState current = connectedState();
    current.buttons[index(GamepadButton::South)] = true;
    current.axes[index(GamepadAxis::LeftX)] = -0.5f;

    dispatchGamepadChanges(2, GamepadState{}, current, dispatcher);

    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].kind, Recorded::Kind::Connected);
    EXPECT_EQ(events[1].kind, Recorded::Kind::Button);
    EXPECT_EQ(events[1].index, index(GamepadButton::South));
    EXPECT_TRUE(events[1].pressed);
    EXPECT_EQ(events[2].kind, Recorded::Kind::Axis);
    EXPECT_EQ(events[2].index, index(GamepadAxis::LeftX));
    EXPECT_FLOAT_EQ(events[2].value, -0.5f);
    for (const Recorded& event : events) {
        EXPECT_EQ(event.slot, 2);
    }
}

TEST_F(GamepadChangesTest, OnlyChangedButtonsAndAxesAreSent)
{
    GamepadState previous = connectedState();
    previous.buttons[index(GamepadButton::West)] = true;
    previous.buttons[index(GamepadButton::DpadUp)] = true;
    previous.axes[index(GamepadAxis::RightX)] = 0.3f;
    GamepadState current = previous;
    current.buttons[index(GamepadButton::West)] = false;
    current.axes[index(GamepadAxis::RightY)] = 0.4f;

    dispatchGamepadChanges(0, previous, current, dispatcher);

    ASSERT_EQ(events.size(), 2u);
    EXPECT_EQ(events[0].kind, Recorded::Kind::Button);
    EXPECT_EQ(events[0].index, index(GamepadButton::West));
    EXPECT_FALSE(events[0].pressed);
    EXPECT_EQ(events[1].kind, Recorded::Kind::Axis);
    EXPECT_EQ(events[1].index, index(GamepadAxis::RightY));
}

TEST_F(GamepadChangesTest, TinyAxisChangeIsSent)
{
    GamepadState previous = connectedState();
    previous.axes[index(GamepadAxis::LeftX)] = 0.5f;
    GamepadState current = previous;
    current.axes[index(GamepadAxis::LeftX)] = 0.501f;

    dispatchGamepadChanges(0, previous, current, dispatcher);

    ASSERT_EQ(events.size(), 1u);
    EXPECT_FLOAT_EQ(events[0].value, 0.501f);
}

TEST_F(GamepadChangesTest, DisconnectionSendsOnlyTheDisconnection)
{
    GamepadState previous = connectedState();
    previous.buttons[index(GamepadButton::South)] = true;
    previous.axes[index(GamepadAxis::LeftX)] = 1.0f;

    dispatchGamepadChanges(1, previous, GamepadState{}, dispatcher);

    ASSERT_EQ(events.size(), 1u);
    EXPECT_EQ(events[0].kind, Recorded::Kind::Disconnected);
    EXPECT_EQ(events[0].slot, 1);
}
