// SPDX-License-Identifier: MIT
// Ported from the GLUT atlantis demo (atlantis.c, swim.c, shark.c, dolphin.c, whale.c).

/* Copyright (c) Mark J. Kilgard, 1994. */

/**
 * (c) Copyright 1993, 1994, Silicon Graphics, Inc.
 * ALL RIGHTS RESERVED
 * Permission to use, copy, modify, and distribute this software for
 * any purpose and without fee is hereby granted, provided that the above
 * copyright notice appear in all copies and that both the copyright notice
 * and this permission notice appear in supporting documentation, and that
 * the name of Silicon Graphics, Inc. not be used in advertising
 * or publicity pertaining to distribution of the software without specific,
 * written prior permission.
 *
 * THE MATERIAL EMBODIED ON THIS SOFTWARE IS PROVIDED TO YOU "AS-IS"
 * AND WITHOUT WARRANTY OF ANY KIND, EXPRESS, IMPLIED OR OTHERWISE,
 * INCLUDING WITHOUT LIMITATION, ANY WARRANTY OF MERCHANTABILITY OR
 * FITNESS FOR A PARTICULAR PURPOSE.  IN NO EVENT SHALL SILICON
 * GRAPHICS, INC.  BE LIABLE TO YOU OR ANYONE ELSE FOR ANY DIRECT,
 * SPECIAL, INCIDENTAL, INDIRECT OR CONSEQUENTIAL DAMAGES OF ANY
 * KIND, OR ANY DAMAGES WHATSOEVER, INCLUDING WITHOUT LIMITATION,
 * LOSS OF PROFIT, LOSS OF USE, SAVINGS OR REVENUE, OR THE CLAIMS OF
 * THIRD PARTIES, WHETHER OR NOT SILICON GRAPHICS, INC.  HAS BEEN
 * ADVISED OF THE POSSIBILITY OF SUCH LOSS, HOWEVER CAUSED AND ON
 * ANY THEORY OF LIABILITY, ARISING OUT OF OR IN CONNECTION WITH THE
 * POSSESSION, USE OR PERFORMANCE OF THIS SOFTWARE.
 *
 * US Government Users Restricted Rights
 * Use, duplication, or disclosure by the Government is subject to
 * restrictions set forth in FAR 52.227.19(c)(2) or subparagraph
 * (c)(1)(ii) of the Rights in Technical Data and Computer Software
 * clause at DFARS 252.227-7013 and/or in similar or successor
 * clauses in the FAR or the DOD or NASA FAR Supplement.
 * Unpublished-- rights reserved under the copyright laws of the
 * United States.  Contractor/manufacturer is Silicon Graphics,
 * Inc., 2011 N.  Shoreline Blvd., Mountain View, CA 94039-7311.
 *
 * OpenGL(TM) is a trademark of Silicon Graphics, Inc.
 */

#include "FishSimulation.h"

#include <algorithm>
#include <cmath>

using namespace ocf;

namespace {

// The constants of the demo, rounded as they are there
constexpr float RAD = 57.295f;
constexpr float RRAD = 0.01745f;
constexpr float SHARK_SIZE = 6000.0f;
constexpr float SHARK_SPEED = 100.0f;
constexpr float WHALE_SPEED = 250.0f;

float lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

float wave(float degrees)
{
    return std::sin(degrees * RRAD);
}

// Turns the tail back by a whole number of degrees
float beatTail(float htail, float speed)
{
    return static_cast<float>(static_cast<int>(htail - static_cast<float>(static_cast<int>(speed))) %
                              360);
}

} // namespace

FishPose FishPose::interpolate(const FishPose& from, const FishPose& to, float t)
{
    FishPose pose;
    pose.position = math::vec3(lerp(from.position.x, to.position.x, t),
                               lerp(from.position.y, to.position.y, t),
                               lerp(from.position.z, to.position.z, t));
    // The heading wraps around, so turn the short way
    pose.yaw = from.yaw + std::remainder(to.yaw - from.yaw, 360.0f) * t;
    pose.tilt = lerp(from.tilt, to.tilt, t);
    pose.roll = lerp(from.roll, to.roll, t);
    pose.pitch = lerp(from.pitch, to.pitch, t);
    for (size_t i = 0; i < CHANNEL_COUNT; i++) {
        pose.channels[i] = lerp(from.channels[i], to.channels[i], t);
    }
    return pose;
}

FishSimulation::FishSimulation(unsigned int seed)
    : m_random(seed)
{
    for (size_t i = 0; i < SHARK_COUNT; i++) {
        Fish& shark = m_fish[i];
        shark.x = 70000.0f + static_cast<float>(random(6000));
        shark.y = static_cast<float>(random(6000));
        shark.z = static_cast<float>(random(6000));
        shark.psi = static_cast<float>(random(360)) - 180.0f;
        shark.v = 1.0f;
    }

    Fish& dolphin = m_fish[DOLPHIN];
    dolphin.x = 30000.0f;
    dolphin.z = 6000.0f;
    dolphin.psi = 90.0f;
    dolphin.v = 3.0f;

    Fish& mother = m_fish[MOTHER_WHALE];
    mother.x = 70000.0f;
    mother.psi = 90.0f;
    mother.v = 3.0f;

    Fish& baby = m_fish[BABY_WHALE];
    baby.x = 60000.0f;
    baby.y = -2000.0f;
    baby.z = -2000.0f;
    baby.psi = 90.0f;
    baby.v = 3.0f;

    for (size_t i = 0; i < FISH_COUNT; i++) {
        updatePose(i);
        m_fish[i].previousPose = m_fish[i].pose;
    }
}

void FishSimulation::step()
{
    for (size_t i = 0; i < SHARK_COUNT; i++) {
        pilotShark(m_fish[i]);
        avoidSharks(i);
    }
    pilotWhale(m_fish[DOLPHIN]);
    pilotWhale(m_fish[MOTHER_WHALE]);
    pilotWhale(m_fish[BABY_WHALE]);

    for (size_t i = 0; i < FISH_COUNT; i++) {
        m_fish[i].previousPose = m_fish[i].pose;
        updatePose(i);
    }
}

FishSpecies FishSimulation::getSpecies(size_t index)
{
    if (index < SHARK_COUNT) {
        return FishSpecies::Shark;
    }
    return index == DOLPHIN ? FishSpecies::Dolphin : FishSpecies::Whale;
}

int FishSimulation::random(int count)
{
    return static_cast<int>(m_random() % static_cast<unsigned int>(count));
}

void FishSimulation::pilotShark(Fish& shark)
{
    // The sharks circle around this point
    const float X = 60000.0f - shark.x;
    const float Y = 0.0f - shark.y;
    const float Z = 0.0f - shark.z;

    const float lastTheta = shark.theta;
    const float targetTheta = RAD * std::atan(Z / std::sqrt(X * X + Y * Y));
    if (targetTheta > shark.theta + 0.25f) {
        shark.theta += 0.5f;
    } else if (targetTheta < shark.theta - 0.25f) {
        shark.theta -= 0.5f;
    }
    shark.theta = std::clamp(shark.theta, -90.0f, 90.0f);
    shark.dtheta = shark.theta - lastTheta;

    const float targetPsi = RAD * std::atan2(Y, X);
    const float psiError = std::abs(targetPsi - shark.psi);
    const bool attack = psiError < 10.0f;
    if (!attack) {
        if (psiError < 45.0f) {
            shark.psi += shark.psi > targetPsi ? -0.5f : 0.5f;
        } else {
            if (random(100) > 98) {
                m_sharkTurn = 1 - m_sharkTurn;
            }
            shark.psi += static_cast<float>(m_sharkTurn);
        }
        if (shark.psi > 180.0f) {
            shark.psi -= 360.0f;
        }
        if (shark.psi < -180.0f) {
            shark.psi += 360.0f;
        }
    }

    const float acceleration = attack ? 0.2f : 0.05f;
    const float maxSpeed = attack ? 5.0f : 3.0f;
    if (attack) {
        if (shark.v < 1.1f) {
            shark.spurt = true;
        }
    } else if (random(400) == 0) {
        shark.spurt = true;
    }
    if (shark.spurt) {
        shark.v += acceleration;
    }
    if (shark.v > maxSpeed) {
        shark.spurt = false;
    }
    if (shark.v > 1.0f && !shark.spurt) {
        shark.v -= acceleration;
    }

    const float distance = SHARK_SPEED * shark.v;
    shark.x += distance * std::cos(shark.psi / RAD) * std::cos(shark.theta / RAD);
    shark.y += distance * std::sin(shark.psi / RAD) * std::cos(shark.theta / RAD);
    shark.z += distance * std::sin(shark.theta / RAD);
}

void FishSimulation::avoidSharks(size_t index)
{
    Fish& shark = m_fish[index];
    for (size_t i = 0; i < SHARK_COUNT; i++) {
        if (i == index) {
            continue;
        }
        const Fish& other = m_fish[i];
        const float X = other.x - shark.x;
        const float Y = other.y - shark.y;
        const float Z = other.z - shark.z;
        if (std::sqrt(X * X + Y * Y + Z * Z) < SHARK_SIZE) {
            const float avoid = Z > 0.0f ? -1.0f : 1.0f;
            shark.theta += avoid;
            shark.dtheta += avoid;
        }
    }
}

void FishSimulation::pilotWhale(Fish& whale)
{
    whale.phi = -19.0f;
    whale.theta = 0.0f;
    whale.psi -= 0.5f;

    const float distance = WHALE_SPEED * whale.v;
    whale.x += distance * std::cos(whale.psi / RAD);
    whale.y += distance * std::sin(whale.psi / RAD);
}

void FishSimulation::updatePose(size_t index)
{
    Fish& fish = m_fish[index];
    FishPose& pose = fish.pose;
    pose.position = math::vec3(fish.y, fish.z, -fish.x);
    pose.yaw = -fish.psi;
    pose.tilt = fish.theta;
    pose.roll = -fish.phi;

    auto& c = pose.channels;
    const float openJaw = fish.v > 2.0f ? -(fish.v - 2.0f) * 200.0f : 0.0f;

    switch (getSpecies(index)) {
    case FishSpecies::Shark: {
        fish.htail = beatTail(fish.htail, 5.0f * fish.v);
        const float thrash = 50.0f * fish.v;
        c[1] = 0.6f * thrash * wave(fish.htail);
        c[2] = 1.8f * thrash * wave(fish.htail + 45.0f);
        c[3] = 3.0f * thrash * wave(fish.htail + 90.0f);
        c[4] = 4.0f * thrash * wave(fish.htail + 110.0f);

        fish.vtail = std::clamp(fish.vtail + (fish.dtheta - fish.vtail) * 0.1f, -0.5f, 0.5f);
        c[FishPose::CHANNEL_SEGUP] = thrash * fish.vtail;
        c[FishPose::CHANNEL_CHOMP] = openJaw;
        break;
    }
    case FishSpecies::Dolphin: {
        fish.htail = beatTail(fish.htail, 10.0f * fish.v);
        const float thrash = 70.0f * fish.v;
        c[0] = 1.0f * thrash * wave(fish.htail);
        c[1] = 2.0f * thrash * wave(fish.htail + 4.0f);
        c[2] = 3.0f * thrash * wave(fish.htail + 6.0f);
        c[3] = 1.0f * thrash * wave(fish.htail);
        c[4] = 4.0f * thrash * wave(fish.htail + 10.0f);
        c[5] = 4.5f * thrash * wave(fish.htail + 15.0f);
        c[6] = 5.0f * thrash * wave(fish.htail + 20.0f);
        c[7] = 6.0f * thrash * wave(fish.htail + 30.0f);
        c[FishPose::CHANNEL_CHOMP] = 100.0f; // The demo keeps the mouth of the dolphin closed
        pose.pitch = fish.v * wave(fish.htail + 180.0f);
        break;
    }
    case FishSpecies::Whale: {
        fish.htail = beatTail(fish.htail, 5.0f * fish.v);
        const float thrash = 70.0f * fish.v;
        c[0] = 1.5f * thrash * wave(fish.htail);
        c[1] = 2.5f * thrash * wave(fish.htail + 10.0f);
        c[2] = 3.7f * thrash * wave(fish.htail + 15.0f);
        c[3] = 4.8f * thrash * wave(fish.htail + 23.0f);
        c[4] = 6.0f * thrash * wave(fish.htail + 28.0f);
        c[5] = 6.5f * thrash * wave(fish.htail + 35.0f);
        c[6] = 6.5f * thrash * wave(fish.htail + 40.0f);
        c[7] = 6.5f * thrash * wave(fish.htail + 55.0f);
        c[FishPose::CHANNEL_CHOMP] = openJaw;
        pose.pitch = fish.v * wave(fish.htail - 160.0f);
        break;
    }
    }
}
