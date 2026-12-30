// SPDX-License-Identifier: MIT
#include "Generator.h"
#include "ResourcePack.h"

#include <gtest/gtest.h>

using namespace respack;

TEST(ResourcePackTest, EmptyNameIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier(""));
}

TEST(ResourcePackTest, NameStartingWithDigitIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier("123InvalidName"));
}

TEST(ResourcePackTest, NameStartingWithUnderscoreIsAnIdentifier)
{
    EXPECT_TRUE(isValidIdentifier("_ValidName"));
}

TEST(ResourcePackTest, NameWithOnlyAlphanumericCharactersAndUnderscoresIsAnIdentifier)
{
    EXPECT_TRUE(isValidIdentifier("Valid_Name123"));
}

TEST(ResourcePackTest, NameWithInvalidCharactersIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier("Invalid-Name"));
}

TEST(ResourcePackTest, NameWithSpacesIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier("Invalid Name"));
}

TEST(ResourcePackTest, NameWithSpecialCharactersIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier("Invalid@Name"));
}

TEST(ResourcePackTest, ToMacroNameConvertsToUpperCaseAndReplacesInvalidCharacters)
{
    EXPECT_EQ(toMacroName("ValidName"), "VALIDNAME");
    EXPECT_EQ(toMacroName("Invalid-Name"), "INVALID_NAME");
    EXPECT_EQ(toMacroName("Invalid Name"), "INVALID_NAME");
    EXPECT_EQ(toMacroName("Invalid@Name"), "INVALID_NAME");
}

TEST(ResourcePackTest, ToMacroNameHandlesEmptyString)
{
    EXPECT_EQ(toMacroName(""), "");
}

TEST(ResourcePackTest, ToMacroNameHandlesOnlyInvalidCharacters)
{
    EXPECT_EQ(toMacroName("-@ "), "___");
}

TEST(ResourcePackTest, ToMacroNameReplacesNonAsciiBytes)
{
    EXPECT_EQ(toMacroName("\xE3\x81\x82.png"), "____PNG"); // UTF-8の「あ.png」
}

TEST(ResourcePackTest, BuildResourcePackReturnsOk)
{
    auto result = buildResourcePack("TestPack", {});
    EXPECT_TRUE(result.isOk());
}

TEST(ResourcePackTest, BuildResourcePackReturnsOkWithFiles)
{
    std::vector<InputFile> files{{"test.txt", {1, 2, 3}}};
    auto result = buildResourcePack("TestPack", {files});
    EXPECT_TRUE(result.isOk());
}

TEST(ResourcePackTest, BuildResourcePackReturnsErrorWithInvalidName)
{
    auto result = buildResourcePack("", {});
    EXPECT_FALSE(result.isOk());
}

TEST(ResourcePackTest, DataIsAlignedAndPaddedWithZeros)
{
    const std::vector<InputFile> files{
        {"a.bin", {1}},
        {"empty.bin", {}},
        {"b.bin", std::vector<uint8_t>(16, 2)},
        {"c.bin", {3}},
    };
    const auto result = buildResourcePack("test_pack", files);
    ASSERT_TRUE(result.isOk());

    const ResourcePack& pack = result.unwrap();
    ASSERT_EQ(pack.entries.size(), 4u);
    EXPECT_EQ(pack.entries[0].offset, 0u);
    EXPECT_EQ(pack.entries[1].offset, 16u);
    EXPECT_EQ(pack.entries[1].size, 0u);
    EXPECT_EQ(pack.entries[2].offset, 16u);
    EXPECT_EQ(pack.entries[3].offset, 32u);

    std::vector<uint8_t> expected(48, 0);
    expected[0] = 1;
    std::fill_n(expected.begin() + 16, 16, uint8_t(2)); // <algorithm>
    expected[32] = 3;
    EXPECT_EQ(pack.data, expected);
}

TEST(ResourcePackTest, SameMacroNameIsAnError)
{
    const std::vector<InputFile> files{{"A.png", {1}}, {"a.png", {2}}};
    EXPECT_TRUE(buildResourcePack("test_pack", files).isErr());
}

TEST(ResourcePackTest, InvalidPackNameIsAnError)
{
    EXPECT_TRUE(buildResourcePack("1abc", {}).isErr());
}

TEST(ResourcePackTest, NameStartingWithNonAsciiCharacterIsNotAnIdentifier)
{
    EXPECT_FALSE(isValidIdentifier("\xE3\x81\x82")); // "あ" in UTF-8
}

TEST(ResourcePackTest, ToFileNameDropsFolders)
{
    EXPECT_EQ(toFileName("/assets/shaders/sprite.frag.spv"), "sprite.frag.spv");
    EXPECT_EQ(toFileName(std::filesystem::path(u8"フォルダ/あ.png")), "\xE3\x81\x82.png");
}

TEST(ResourcePackTest, PackKeepsNameAndHasUpperCasePrefix)
{
    const auto result = buildResourcePack("test_pack", {});
    ASSERT_TRUE(result.isOk());
    EXPECT_EQ(result.unwrap().name, "test_pack");
    EXPECT_EQ(result.unwrap().prefix, "TEST_PACK");
}

TEST(GeneratorTest, AssemblyIncludesBinaryNamedAfterPack)
{
    const auto result = buildResourcePack("test_pack", {});
    ASSERT_TRUE(result.isOk());
    const std::string assembly = generateAssembly(result.unwrap());
    EXPECT_NE(assembly.find(".incbin \"test_pack.bin\""), std::string::npos);
}

TEST(GeneratorTest, SourceOfEmptyDataHasOneElement)
{
    const std::vector<InputFile> files{{"empty.txt", {}}};
    const auto result = buildResourcePack("test_pack", files);
    ASSERT_TRUE(result.isOk());
    const std::string source = generateSource(result.unwrap());
    EXPECT_NE(source.find("0x00"), std::string::npos);
}

TEST(GeneratorTest, SymbolAndMacrosStartWithPackName)
{
    const std::vector<InputFile> files{{"a.bin", {1}}, {"b.bin", {2, 3}}};
    const auto result = buildResourcePack("test_pack", files);
    ASSERT_TRUE(result.isOk());
    const ResourcePack& pack = result.unwrap();

    const std::string header = generateHeader(pack);
    EXPECT_NE(header.find("extern const unsigned char TEST_PACK_DATA[];"), std::string::npos);
    EXPECT_NE(header.find("#define TEST_PACK_B_BIN_DATA (TEST_PACK_DATA + 16)\n"),
              std::string::npos);
    EXPECT_NE(header.find("#define TEST_PACK_B_BIN_SIZE 2\n"), std::string::npos);

    EXPECT_NE(generateAssembly(pack).find("\nTEST_PACK_DATA:\n"), std::string::npos);
    EXPECT_NE(generateSource(pack).find("const unsigned char TEST_PACK_DATA[] = {"),
              std::string::npos);
}
