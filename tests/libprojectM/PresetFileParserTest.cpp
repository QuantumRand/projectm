#include <gtest/gtest.h>

#include <MilkdropPreset/DoublePreset.hpp>
#include <MilkdropPreset/Factory.hpp>
#include <MilkdropPreset/PresetFileParser.hpp>

#include <sstream>
#include <stdexcept>

static constexpr auto fileParserTestDataPath{ PROJECTM_TEST_DATA_DIR "/PresetFileParser/" };

using libprojectM::MilkdropPreset::PresetFileParser;
using libprojectM::MilkdropPreset::DoublePreset;
using libprojectM::MilkdropPreset::Factory;

TEST(PresetFileParser, TwoMiBSizeLimit)
{
    std::string text = "fDecay=1\n";
    text.resize(0x200000, '\n');
    std::istringstream accepted(text);
    std::istringstream rejected(text + "\n");
    PresetFileParser parser;
    EXPECT_TRUE(parser.Read(accepted));
    EXPECT_FALSE(parser.Read(rejected));
}

TEST(DoublePreset, SplitsBodiesAndInheritsOnlyMissingShaderHeaders)
{
    const auto parts = DoublePreset::Split(
        "MILKDROP_PRESET_VERSION=201\r\n"
        "PSVERSION_WARP=4\r\n"
        "PSVERSION_COMP=3\r\n"
        "mix_type=5\r\n"
        "mix_amount = 0.25\r\n"
        "blend_direction=1\r\n"
        "[PRESET00]\r\n"
        "PSVERSION_WARP=2\r\n"
        "zoom=1.0\r\n"
        "[Preset01]\r\n"
        "zoom=2.0");
    ASSERT_TRUE(parts);
    EXPECT_EQ(parts->blendPattern, 5);
    EXPECT_FLOAT_EQ(parts->blendAlpha, 0.25f);
    EXPECT_EQ(parts->blendDirection, 1);

    PresetFileParser a;
    PresetFileParser b;
    std::istringstream streamA(parts->presetA);
    std::istringstream streamB(parts->presetB);
    ASSERT_TRUE(a.Read(streamA));
    ASSERT_TRUE(b.Read(streamB));
    EXPECT_FLOAT_EQ(a.GetFloat("zoom", 0.0f), 1.0f);
    EXPECT_FLOAT_EQ(b.GetFloat("zoom", 0.0f), 2.0f);
    EXPECT_EQ(a.GetInt("MILKDROP_PRESET_VERSION", 0), 201);
    EXPECT_EQ(b.GetInt("MILKDROP_PRESET_VERSION", 0), 201);
    EXPECT_EQ(a.GetInt("PSVERSION_WARP", 0), 2);
    EXPECT_EQ(b.GetInt("PSVERSION_WARP", 0), 4);
    EXPECT_EQ(a.GetInt("PSVERSION_COMP", 0), 3);
    EXPECT_EQ(b.GetInt("PSVERSION_COMP", 0), 3);
}

TEST(DoublePreset, IgnoresInlineOrMissingHeaders)
{
    EXPECT_FALSE(DoublePreset::Split(""));
    EXPECT_FALSE(DoublePreset::Split("[preset00]\nper_frame_1=x=[preset01]\n [preset01]\n"));
    EXPECT_EQ(Factory().supportedExtensions(), ".milk .prjm .milk2");
}

TEST(DoublePreset, HandlesInvalidMetadataAndRejectsEmptySection)
{
    const auto parts = DoublePreset::Split(
        "blend_pattern=invalid\nblend_alpha=nan\nblend_direction=invalid\n"
        "[preset00]\nzoom=1\n[preset01]\nzoom=2");
    ASSERT_TRUE(parts);
    EXPECT_EQ(parts->blendPattern, 0);
    EXPECT_FLOAT_EQ(parts->blendAlpha, 0.5f);
    EXPECT_EQ(parts->blendDirection, 0);
    EXPECT_THROW(DoublePreset::Split("PSVERSION=4\n[preset00]\nzoom=1\n[preset01]\n "), std::runtime_error);
}

/**
 * Class to make protected function accessible to tests.
 */
class PresetFileParserMock : public PresetFileParser
{
public:
};

TEST(PresetFileParser, ReadEmptyFile)
{
    PresetFileParser parser;
    ASSERT_FALSE(parser.Read(std::string(fileParserTestDataPath) + "parser-empty.milk"));
}

TEST(PresetFileParser, ReadFileWithNullByte)
{
    PresetFileParser parser;
    ASSERT_FALSE(parser.Read(std::string(fileParserTestDataPath) + "parser-nullbyte.milk"));
}

TEST(PresetFileParser, ReadSimpleFile)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));
}

TEST(PresetFileParser, GetRawPresetValues)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    EXPECT_FALSE(values.empty());
}

TEST(PresetFileParser, EmptyValue)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    // Lines with empty values should be stored as such
    ASSERT_FALSE(values.find("empty_value") == values.end());
    EXPECT_EQ(values.at("empty_value"), "");
}

TEST(PresetFileParser, EmptyKey)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    // Lines with empty key should be ignored
    ASSERT_TRUE(values.find("value_with_space") != values.end());
    EXPECT_EQ(values.at("value_with_space"), "123");
}

TEST(PresetFileParser, ValueWithSpaceDelimiter)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-simple.milk"));

    const auto& values = parser.PresetValues();

    // Lines with empty key should be ignored
    EXPECT_TRUE(values.find("empty_key") == values.end());
}

TEST(PresetFileParser, ReadFileWithRepeatedKey)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-repeatedkey.milk"));

    const auto& values = parser.PresetValues();

    ASSERT_TRUE(values.find("warp") != values.end());
    EXPECT_EQ(values.at("warp"), "0");
}

TEST(PresetFileParser, GetCode)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\n\nb=1.0;\n");
}

TEST(PresetFileParser, GetCodeWithGap)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_gap_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\n");
}

TEST(PresetFileParser, GetCodeWithRepeatedLine)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("per_frame_repeat_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\nb=1.0;\n");
}

TEST(PresetFileParser, GetCodeMultilineComment)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("multiline_comment_");
    EXPECT_EQ(code, "r = 1.0; /* Comment...\ng = 1.0;\n... ends here */b = 1.0;\n");
}

TEST(PresetFileParser, GetCodeShaderSyntax)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-code.milk"));

    auto code = parser.GetCode("warp_");
    EXPECT_EQ(code, "r=1.0;\ng=1.0;\nb=1.0;\n");
}

TEST(PresetFileParser, GetIntValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("nVideoEchoOrientation", 0), 3);
}

TEST(PresetFileParser, GetIntInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("nSomeWeirdStuff", 123), 123);
}

TEST(PresetFileParser, GetIntDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetInt("RandomKey", 123), 123);
}

TEST(PresetFileParser, GetFloatValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("fVideoEchoAlpha", 0), 0.5f);
}

TEST(PresetFileParser, GetFloatInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("fSomeWeirdStuff", 123.0f), 123.0f);
}

TEST(PresetFileParser, GetFloatDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_FLOAT_EQ(parser.GetFloat("RandomKey", 123.0f), 123.0f);
}

TEST(PresetFileParser, GetBooleanValid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("bAdditiveWaves", false), true);
}

TEST(PresetFileParser, GetBooleanInvalid)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("bSomeWeirdStuff", true), true);
}

TEST(PresetFileParser, GetBooleanDefault)
{
    PresetFileParser parser;
    ASSERT_TRUE(parser.Read(std::string(fileParserTestDataPath) + "parser-valueconversion.milk"));

    EXPECT_EQ(parser.GetBool("RandomKey", true), true);
}
