// SPDX-License-Identifier: MIT
#pragma once

#include <ocf/core/Result.h>

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <vector>

namespace respack {

constexpr size_t PACKING_ALIGNMENT = 16;

enum class ResourceFormat {
    Unknown,
    ASM, 
    C
};

struct InputFile {
    std::string fileName;
    std::vector<uint8_t> data;
};

struct ResourceEntry {
    std::string fileName;
    std::string macroName;
    size_t offset = 0;
    size_t size = 0;
};

struct ResourcePack {
    std::string name;   // As given, for the names of the output files
    std::string prefix; // Upper case, for the symbol and the macros
    std::vector<ResourceEntry> entries;
    std::vector<uint8_t> data;
};

bool isValidIdentifier(std::string_view name);

std::string toMacroName(std::string_view name);

/** The name of the file without its folders, in UTF-8. */
std::string toFileName(const std::filesystem::path& path);

ocf::Result<ResourcePack, std::string> buildResourcePack(std::string_view name,
                                                         std::span<const InputFile> files);

} // namespace respack
