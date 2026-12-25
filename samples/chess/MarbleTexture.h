// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>
#include <vector>

enum class MarbleStyle : uint8_t { White, Black, Border };

constexpr uint32_t MARBLE_TEXTURE_SIZE = 128;

/** @brief RGBA pixels of a square marble texture, the same on every run. */
std::vector<uint8_t> generateMarbleTexture(MarbleStyle style);
