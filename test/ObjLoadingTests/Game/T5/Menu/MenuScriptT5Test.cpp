#include "Game/T5/Menu/MenuScriptT5.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <string>
#include <vector>

using namespace menu::t5;
using namespace std::literals;

namespace
{
    std::vector<ScriptToken> ReadAll(const std::string& text, bool* success = nullptr)
    {
        MenuScript script("test.menu", text);
        std::vector<ScriptToken> tokens;
        ScriptToken token;
        while (script.ReadToken(token))
            tokens.emplace_back(token);

        if (success)
            *success = !script.HasError();

        return tokens;
    }

    std::vector<std::string> ReadStrings(const std::string& text, bool* success = nullptr)
    {
        std::vector<std::string> strings;
        for (const auto& token : ReadAll(text, success))
            strings.emplace_back(token.m_string);

        return strings;
    }

    bool Fails(const std::string& text)
    {
        auto success = true;
        ReadAll(text, &success);
        return !success;
    }

    std::string RemoveCommentsFrom(const std::string& text, bool* unclosed = nullptr)
    {
        auto unclosedBlockComment = false;
        auto result = RemoveComments(text, unclosedBlockComment);
        if (unclosed)
            *unclosed = unclosedBlockComment;

        return result;
    }
} // namespace

namespace test::game::t5::menu
{
    TEST_CASE("MenuScriptT5: Removes comments like Com_Compress", "[t5][menu][script]")
    {
        // Line comments end before the line feed, so they include a carriage return
        CHECK(RemoveCommentsFrom("a // comment\r\nb") == "a \nb");
        CHECK(RemoveCommentsFrom("a\r\nb") == "a\r\nb");
        CHECK(RemoveCommentsFrom("a /* one\ntwo\r\n */ b") == "a \n\n b");

        // Quotes do not protect comments
        CHECK(RemoveCommentsFrom("\"http://example\" x") == "\"http:");
        CHECK(RemoveCommentsFrom("\"/* no */ string\"") == "\" string\"");

        // The star that opens a block comment can also close it
        CHECK(RemoveCommentsFrom("a /*/ b") == "a  b");

        // Removing a comment can join a slash with another one, which Com_Compress does not look at again
        CHECK(RemoveCommentsFrom("/*x*//b") == "/b");
        CHECK(RemoveCommentsFrom("//") == "");
    }

    TEST_CASE("MenuScriptT5: An unclosed block comment hides the rest of the text", "[t5][menu][script]")
    {
        auto unclosed = false;
        CHECK(RemoveCommentsFrom("a /* b\nc", &unclosed) == "a \n");
        CHECK(unclosed);

        CHECK(RemoveCommentsFrom("a /* b */ c", &unclosed) == "a  c");
        CHECK_FALSE(unclosed);
    }

    TEST_CASE("MenuScriptT5: Reads the token types of the game's lexer", "[t5][menu][script]")
    {
        const auto tokens = ReadAll("name \"string\" 'literal' #\"hash\" 12 1.5 { }");
        REQUIRE(tokens.size() == 8u);

        CHECK(tokens[0].m_type == MenuTokenType::NAME);
        CHECK(tokens[0].m_string == "name");
        CHECK(tokens[1].m_type == MenuTokenType::STRING);
        CHECK(tokens[1].m_string == "\"string\"");
        CHECK(tokens[2].m_type == MenuTokenType::LITERAL);
        CHECK(tokens[2].m_string == "'literal'");
        CHECK(tokens[3].m_type == MenuTokenType::HASH);
        CHECK(tokens[3].m_string == "\xFFhash\xFF");
        CHECK(tokens[4].m_type == MenuTokenType::NUMBER);
        CHECK(tokens[4].m_int_value == 12u);
        CHECK(tokens[5].m_type == MenuTokenType::NUMBER);
        CHECK(tokens[5].m_float_value == Catch::Approx(1.5));
        CHECK(tokens[6].m_type == MenuTokenType::PUNCTUATION);
        CHECK(tokens[7].m_string == "}");
    }

    TEST_CASE("MenuScriptT5: Reads the longest punctuation", "[t5][menu][script]")
    {
        CHECK(ReadStrings("a>>=b&&c||d!=e<=f##g...h")
              == std::vector<std::string>{"a", ">>=", "b", "&&", "c", "||", "d", "!=", "e", "<=", "f", "##", "g", "...", "h"});

        const auto tokens = ReadAll("- && ( )");
        REQUIRE(tokens.size() == 4u);
        CHECK(tokens[0].m_subtype == punctuation::SUB);
        CHECK(tokens[1].m_subtype == punctuation::LOGIC_AND);
        CHECK(tokens[2].m_subtype == punctuation::PARENTHESES_OPEN);
        CHECK(tokens[3].m_subtype == punctuation::PARENTHESES_CLOSE);
    }

    TEST_CASE("MenuScriptT5: Concatenates strings that only white space separates", "[t5][menu][script]")
    {
        CHECK(ReadStrings("\"a\" \"b\"\n\t\"c\" x") == std::vector<std::string>{"\"abc\"", "x"});
        CHECK(ReadStrings("'a' 'b' \"c\"") == std::vector<std::string>{"'ab'", "\"c\""});
    }

    TEST_CASE("MenuScriptT5: Reads escape characters", "[t5][menu][script]")
    {
        const std::string escapes = "\"a\\\"b\\\\c\\n\\x41\\65\"";
        CHECK(ReadStrings(escapes) == std::vector<std::string>{"\"a\"b\\c\nAA\""});

        const std::string unknownEscape = "\"\\q\"";
        CHECK(Fails(unknownEscape));
    }

    TEST_CASE("MenuScriptT5: Fails on strings that do not end on their line", "[t5][menu][script]")
    {
        CHECK(Fails("\"abc\ndef\""));
        CHECK(Fails("\"abc"));
    }

    TEST_CASE("MenuScriptT5: Reads numbers like PS_ReadNumber", "[t5][menu][script]")
    {
        const auto [text, intValue, floatValue] = GENERATE(std::tuple<std::string, std::uint32_t, double>{"42", 42u, 42.0},
                                                           std::tuple<std::string, std::uint32_t, double>{"0x1A", 26u, 26.0},
                                                           std::tuple<std::string, std::uint32_t, double>{"0b101", 5u, 5.0},
                                                           std::tuple<std::string, std::uint32_t, double>{"017", 15u, 15.0},
                                                           std::tuple<std::string, std::uint32_t, double>{"2.5", 2u, 2.5},
                                                           std::tuple<std::string, std::uint32_t, double>{".5", 0u, 0.5},
                                                           std::tuple<std::string, std::uint32_t, double>{"7L", 7u, 7.0});

        const auto tokens = ReadAll(text);
        REQUIRE(tokens.size() == 1u);
        CHECK(tokens[0].m_type == MenuTokenType::NUMBER);
        CHECK(tokens[0].m_int_value == intValue);
        CHECK(tokens[0].m_float_value == Catch::Approx(floatValue));
    }

    TEST_CASE("MenuScriptT5: Fails on numbers that end with a dot", "[t5][menu][script]")
    {
        // NumberValue reads the NUL character after the dot as a digit, so the game gets 1 - 4.8 for "1."
        CHECK(Fails("1."));
        CHECK(Fails("100. x"));
        CHECK_FALSE(Fails("1.0"));

        // With a second dot the game stops before the end of the number
        CHECK_FALSE(Fails("1.2."));
        CHECK_FALSE(Fails("1.."));
    }

    TEST_CASE("MenuScriptT5: An escaped NUL character ends a string like in the game's C strings", "[t5][menu][script]")
    {
        CHECK(ReadStrings("\"a\\0b\" c") == std::vector<std::string>{"\"a", "c"});
        CHECK(ReadStrings("\"a\\x00\"") == std::vector<std::string>{"\"a"});

        // Strings that follow each other are joined after the NUL, so the second one is lost
        CHECK(ReadStrings("\"ab\\0c\" \"d\"") == std::vector<std::string>{"\"ab"});
    }

    TEST_CASE("MenuScriptT5: Fails on strings that start with an escaped NUL character", "[t5][menu][script]")
    {
        CHECK(Fails("\"\\0\""));
        CHECK(Fails("\"\\x00 abc\""));
        CHECK_FALSE(Fails("\"a\\0\""));
    }

    TEST_CASE("MenuScriptT5: Hex numbers only accept the digits the game accepts", "[t5][menu][script]")
    {
        // The game takes lower case letters and only "A" of the upper case ones
        CHECK(ReadStrings("0xfF") == std::vector<std::string>{"0xf", "F"});
    }

    TEST_CASE("MenuScriptT5: Fails on tokens longer than MAX_TOKEN", "[t5][menu][script]")
    {
        CHECK_FALSE(Fails("\"" + std::string(1020, 'a') + "\""));
        CHECK(Fails("\"" + std::string(1021, 'a') + "\""));
        CHECK_FALSE(Fails(std::string(1023, 'a')));
        CHECK(Fails(std::string(1024, 'a')));
        CHECK_FALSE(Fails(std::string(1022, '1')));
        CHECK(Fails(std::string(1023, '1')));
    }

    TEST_CASE("MenuScriptT5: Counts lines and white space before tokens", "[t5][menu][script]")
    {
        const auto tokens = ReadAll("a b\n\n/* x\n*/c(d");
        REQUIRE(tokens.size() == 5u);

        CHECK(tokens[0].m_line == 1);
        CHECK(tokens[1].m_line == 1);
        CHECK(tokens[1].m_lines_crossed == 0);
        CHECK(tokens[1].m_white_space_before);
        CHECK(tokens[2].m_line == 4);
        CHECK(tokens[2].m_lines_crossed == 3);
        CHECK_FALSE(tokens[3].m_white_space_before);
        CHECK(tokens[4].m_string == "d");
    }

    TEST_CASE("MenuScriptT5: Fails at a NUL character", "[t5][menu][script]")
    {
        CHECK(Fails("a\0b"s));
    }

    TEST_CASE("MenuScriptT5: Reaches the end of the script only without comments", "[t5][menu][script]")
    {
        // Like EndOfScript, which compares the read position with the length of the file before comments were removed
        MenuScript plain("plain.menu", "a b");
        MenuScript commented("commented.menu", "a b // comment");

        ScriptToken token;
        while (plain.ReadToken(token))
        {
        }
        while (commented.ReadToken(token))
        {
        }

        CHECK(plain.EndOfScript());
        CHECK_FALSE(commented.EndOfScript());
        CHECK_FALSE(plain.HasError());
        CHECK_FALSE(commented.HasError());
    }

    TEST_CASE("MenuScriptT5: Fails on characters that start no token", "[t5][menu][script]")
    {
        CHECK(Fails("a ` b"));
        CHECK(Fails("a @ b"));
    }

    TEST_CASE("MenuScriptT5: Control characters and bytes outside of ASCII are white space", "[t5][menu][script]")
    {
        // The game compares signed chars with the space character
        CHECK(ReadStrings("a\x01\xC3\xA9"
                          "b")
              == std::vector<std::string>{"a", "b"});
    }
} // namespace test::game::t5::menu
