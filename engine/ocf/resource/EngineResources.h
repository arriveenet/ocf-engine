// SPDX-License-Identifier: MIT
#pragma once

// Files embedded into the engine by respack. Only for .cpp files of the engine: the generated header
// is not in the include path of its users.
#include <ocf_engine_resources.h>

#include <cstddef>
#include <span>

/**
 * @brief The contents of an embedded file as std::span<const std::byte>.
 *
 * Use this instead of the generated _DATA and _SIZE macros, so that they always belong to the same
 * file.
 *
 * @param name The file name in upper case with '_' for other characters, such as SPRITE_FRAG_SPV
 */
#define OCF_ENGINE_RESOURCE(name)                                                                  \
    std::as_bytes(                                                                                 \
        std::span(OCF_ENGINE_RESOURCES_##name##_DATA, OCF_ENGINE_RESOURCES_##name##_SIZE))
