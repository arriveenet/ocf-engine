// SPDX-License-Identifier: MIT
#include "ResourcePack.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <set>

using namespace ocf;

namespace {

constexpr size_t alignUp(size_t size, size_t alignment)
{
    return (size + alignment - 1) & ~(alignment - 1);
}

// The functions in <cctype> are undefined for negative values, such as the bytes of UTF-8 text
bool isAlpha(char c)
{
    return std::isalpha(static_cast<unsigned char>(c)) != 0;
}

bool isAlnum(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0;
}

void appendData(std::vector<uint8_t>& destination, const uint8_t* source, size_t size)
{
    size_t offset = destination.size();
    size_t paddingSize = alignUp(size, respack::PACKING_ALIGNMENT);

    destination.resize(offset + paddingSize, 0);

    std::memcpy(destination.data() + offset, source, size);
}

} // anonymous namespace

namespace respack {

bool isValidIdentifier(std::string_view name)
{
    // Check if the name is empty
    if (name.empty()) {
        return false;
    }

    // Check if the first character is a valid identifier start character
    if (!(isAlpha(name[0]) || name[0] == '_')) {
        return false;
    }

    // Check if the remaining characters are valid identifier characters
    for (char c : name) {
        if (!(isAlnum(c) || c == '_')) {
            return false;
        }
    }

    return true;
}

std::string toMacroName(std::string_view name)
{
    std::string macroName;
    for (char c : name) {
        if (isAlnum(c)) {
            macroName += std::toupper(c);
        }
        else {
            macroName += '_';
        }
    }

    return macroName;
}

std::string toFileName(const std::filesystem::path& path)
{
    const std::u8string name = path.filename().u8string();
    return std::string(name.begin(), name.end());
}

Result<ResourcePack, std::string> buildResourcePack(std::string_view name,
                                                    std::span<const InputFile> files)
{
    if (!isValidIdentifier(name)) {
        return Result<ResourcePack, std::string>::Err("Invalid resource pack name: " +
                                                      std::string(name));
    }

    std::set<std::string> macroNames;

    ResourcePack resourcePack;
    resourcePack.name = std::string(name);
    resourcePack.prefix = toMacroName(name);

    for (const auto& file : files) {
        std::string macroName = toMacroName(file.fileName);

        if (macroNames.contains(macroName)) {
            return Result<ResourcePack, std::string>::Err("Duplicate macro name: " + macroName);
        }

        ResourceEntry entry{
            .fileName = file.fileName,
            .macroName = macroName,
            .offset = resourcePack.data.size(),
            .size = file.data.size(),
        };

        appendData(resourcePack.data, file.data.data(), file.data.size());

        resourcePack.entries.push_back(std::move(entry));
        macroNames.emplace(macroName);
    }

    return Result<ResourcePack, std::string>::Ok(resourcePack);
}

} // namespace respack
