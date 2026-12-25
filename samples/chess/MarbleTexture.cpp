// SPDX-License-Identifier: MIT
// Ported from the GLUT chess demo (texture.c).

/*
 * texture.c (marked chess.c in the original) - part of the chess demo in the glut distribution.
 *
 * (C) Henk Kok (kok@wins.uva.nl)
 *
 * This file can be freely copied, changed, redistributed, etc. as long as
 * this copyright notice stays intact.
 */
#include "MarbleTexture.h"

#include <ocf/math/noise.h>
#include <ocf/math/vec3.h>

#include <algorithm>
#include <cmath>

using namespace ocf;

namespace {

float turbulence(float x, float y)
{
    constexpr float LOW_FREQUENCY = 0.3f;
    constexpr float HIGH_FREQUENCY = 400.0f;
    // The demo scales noise with unit gradients by 1.5. Those of the engine are sqrt(2) long.
    constexpr float NOISE_SCALE = 1.5f / 1.41421356f;

    math::vec3 p(x + 123.456f, y, 0.0f);
    float t = 0.0f;
    for (float frequency = LOW_FREQUENCY; frequency < HIGH_FREQUENCY; frequency *= 2.0f) {
        t += std::abs(math::perlin(p)) * NOISE_SCALE / frequency;
        p = p * 2.0f;
    }
    return t - 0.3f; // Readjust to make the mean value 0
}

} // namespace

std::vector<uint8_t> generateMarbleTexture(MarbleStyle style)
{
    constexpr uint32_t SIZE = MARBLE_TEXTURE_SIZE;
    const auto toByte = [](float value) { return static_cast<uint8_t>(value * 255.0f); };

    std::vector<uint8_t> pixels(SIZE * SIZE * 4);
    for (uint32_t row = 0; row < SIZE; row++) {
        for (uint32_t column = 0; column < SIZE; column++) {
            const float marble = std::clamp(
                turbulence(static_cast<float>(row) / 20.0f, static_cast<float>(column) / 20.0f),
                0.0f, 1.0f);
            const float t = std::min(marble + 0.2f, 1.0f);

            // Black is flipped, so that it does not continue the pattern of white
            const uint32_t x = style == MarbleStyle::Black ? SIZE - 1 - column : column;
            uint8_t* pixel = &pixels[(row * SIZE + x) * 4];
            switch (style) {
            case MarbleStyle::White:
                pixel[0] = pixel[1] = pixel[2] = toByte(t);
                break;
            case MarbleStyle::Black:
                pixel[0] = pixel[1] = pixel[2] = toByte(std::max(0.8f - t, 0.0f));
                break;
            case MarbleStyle::Border:
                pixel[0] = toByte(0.6f * t);
                pixel[1] = toByte(0.4f * t);
                pixel[2] = toByte(0.5f - 0.4f * t);
                break;
            }
            pixel[3] = 255;
        }
    }
    return pixels;
}
