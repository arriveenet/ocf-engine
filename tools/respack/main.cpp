// SPDX-License-Identifier: MIT
#include "Generator.h"
#include "ResourcePack.h"

#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace fs = std::filesystem;
using namespace respack;

constexpr const char* USAGE =
    R"(Usage: respack -n <name> -o <output> --format <asm/c> [<input> ...]
Options:
  -h, --help    Show this help message
)";

struct Arguments {
    std::string name;
    ResourceFormat format = ResourceFormat::Unknown;
    fs::path output;
    std::vector<fs::path> inputs;
    bool help = false;
};

std::optional<Arguments> parseArguments(int argc, char** argv)
{
    Arguments arguments;

    for (int i = 1; i < argc; ++i) {
        const std::string_view argument = argv[i];
        auto takeValue = [&]() -> std::optional<std::string_view> {
            if (i + 1 >= argc) {
                std::cerr << std::format("{} needs a value\n", argument);
                return std::nullopt;
            }
            return std::string_view(argv[++i]);
        };
        auto invalid = [&](std::string_view value) {
            std::cerr << std::format("invalid value for {}: {}\n", argument, value);
            return std::nullopt;
        };

        // Parse command-line arguments
        if (argument == "-h" || argument == "--help") {
            arguments.help = true;
        }
        else if (argument == "-n" || argument == "--name") {
            const std::optional<std::string_view> value = takeValue();
            if (!value)
                return std::nullopt;
            arguments.name = std::string(*value);
        }
        else if (argument == "-o" || argument == "--output") {
            const std::optional<std::string_view> value = takeValue();
            if (!value)
                return std::nullopt;
            arguments.output = fs::path(*value);
        }
        else if (argument == "--format") {
            const std::optional<std::string_view> value = takeValue();
            if (!value)
                return std::nullopt;
            if (*value == "asm") {
                arguments.format = ResourceFormat::ASM;
            }
            else if (*value == "c") {
                arguments.format = ResourceFormat::C;
            }
            else {
                arguments.format = ResourceFormat::Unknown;
                return invalid(*value);
            }
        }
        else {
            arguments.inputs.push_back(fs::path(argument));
        }
    }

    return arguments;
}

std::vector<uint8_t> loadFile(const fs::path& path)
{
    if (!fs::exists(path)) {
        throw std::runtime_error("Not exists file: " + path.generic_string());
    }

    std::ifstream fstream(path, std::ios::binary | std::ios::ate);
    if (!fstream) {
        throw std::runtime_error("Faild open file: " + path.generic_string());
    }

    const auto fileSize = fstream.tellg();
    if (fileSize < 0) {
        throw std::runtime_error("File size is zero: " + path.generic_string());
    }
    std::vector<uint8_t> fileData(static_cast<size_t>(fileSize));

    fstream.seekg(0, std::ios::beg);

    if (!fileData.empty()) {
        fstream.read(reinterpret_cast<char*>(fileData.data()),
                     static_cast<std::streamsize>(fileData.size()));
        if (!fstream) {
            throw std::runtime_error("Failed to read file: " + path.generic_string());
        }
    }

    return fileData;
}

std::vector<InputFile> loadInputFiles(const std::vector<fs::path>& inputs)
{
    std::vector<InputFile> inputFiles;

    for (const auto& file : inputs) {

        InputFile input{
            .fileName = toFileName(file),
            .data = std::move(loadFile(file)),
        };
        inputFiles.emplace_back(std::move(input));
    }

    return inputFiles;
}

void writeTextFile(const fs::path& outPath, std::string_view fileName, const std::string& content)
{
    fs::path path = outPath;
    path.append(fileName);

    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path);
    file << content;
    file.close();
}

void writeBinaryFile(const fs::path& outPath, std::string_view fileName,
                     const std::vector<uint8_t>& data)
{
    fs::path path = outPath;
    path.append(fileName);

    std::ofstream file;
    file.exceptions(std::ios::failbit | std::ios::badbit);
    file.open(path, std::ios::binary | std::ios::trunc);

    if (!data.empty()) {
        file.write(reinterpret_cast<const char*>(data.data()),
                   static_cast<std::streamsize>(data.size()));
    }

    file.close();
}

int main(int argc, char** argv)
{
    const std::optional<Arguments> arguments = parseArguments(argc, argv);

    // Check if arguments are valid
    if (!arguments) {
        std::cerr << "Run with --help for the usage.\n";
        return 2;
    }

    // Show usage if help is requested
    if (arguments->help || arguments->name.empty() || arguments->output.empty() ||
        arguments->format == respack::ResourceFormat::Unknown || arguments->inputs.empty()) {
        std::cout << USAGE;
        return arguments->help ? 0 : 2;
    }

    bool succeeded = true;

    try {
        auto inputs = loadInputFiles(arguments->inputs);

        auto result = buildResourcePack(arguments->name, inputs);
        if (result.isErr()) {
            throw std::runtime_error(result.unwrapErr());
        }

        ResourcePack pack = result.unwrap();

        fs::create_directories(arguments->output);

        // Header file
        std::string headerString = generateHeader(pack);
        writeTextFile(arguments->output, pack.name + ".h", headerString);

        switch (arguments->format) {
        case ResourceFormat::ASM: {
            // Binary file
            writeBinaryFile(arguments->output, pack.name + ".bin", pack.data);

            // Assembly file
            std::string assemblyString = generateAssembly(pack);
            writeTextFile(arguments->output, pack.name + ".S", assemblyString);
        } break;
        case ResourceFormat::C: {
            // C source file
            std::string sourceString = generateSource(pack);
            writeTextFile(arguments->output, pack.name + ".c", sourceString);
        } break;
        default:
            break;
        }
    }
    catch (const std::exception& e) {
        succeeded = false;
        std::cerr << e.what() << '\n';
    }

    return succeeded ? 0 : 1;
}
