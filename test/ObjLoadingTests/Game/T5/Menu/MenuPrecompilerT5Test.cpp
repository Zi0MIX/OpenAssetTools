#include "Game/T5/Menu/MenuPrecompilerT5.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <format>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace menu::t5;
using namespace std::literals;

namespace
{
    using Files = std::unordered_map<std::string, std::string>;

    class PrecompilerTest
    {
    public:
        explicit PrecompilerTest(const std::string& text, Files files = {})
            : m_files(std::move(files)),
              m_precompiler("ui/test.menu",
                            text,
                            [this](const std::string& path) -> std::optional<std::string>
                            {
                                m_opened.emplace_back(path);
                                const auto file = m_files.find(path);
                                if (file == m_files.end())
                                    return std::nullopt;
                                return file->second;
                            })
        {
            m_precompiler.AddDefine("PC");
        }

        // All tokens joined with spaces, strings in double quotes. nullopt on an error.
        std::optional<std::string> ReadAll()
        {
            std::string result;
            MenuToken token;
            while (m_precompiler.ReadToken(token))
            {
                if (!result.empty())
                    result += ' ';
                result += token.m_type == MenuTokenType::STRING ? "\"" + token.m_string + "\"" : token.m_string;
            }

            if (m_precompiler.HasError())
                return std::nullopt;

            return result;
        }

        Files m_files;
        std::vector<std::string> m_opened;
        MenuPrecompiler m_precompiler;
    };

    std::optional<std::string> Precompile(const std::string& text, Files files = {})
    {
        PrecompilerTest test(text, std::move(files));
        return test.ReadAll();
    }
} // namespace

namespace test::game::t5::menu
{
    // =========================================================
    // Macros
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Expands object-like macros", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define A 1 + 2\nx A y") == "x 1 + 2 y");
        CHECK(Precompile("#define EMPTY\nx EMPTY y") == "x y");
    }

    TEST_CASE("MenuPrecompilerT5: Expands function-like macros", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define F(a, b) b a\nF(x, y)") == "y x");
        CHECK(Precompile("#define F(a) [a]\nF((1, 2))") == "[ ( 1 , 2 ) ]");
        CHECK(Precompile("#define F() x\nF()") == "x ( )");
    }

    TEST_CASE("MenuPrecompilerT5: A macro is only function-like without white space before its parenthesis", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define F (a) a\nF") == "( a ) a");
    }

    TEST_CASE("MenuPrecompilerT5: Macro arguments can start on the next line", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define F(a) a\nF\n(1)") == "1");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on macro usages without arguments", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#define F(a) a\nF x"));
        CHECK_FALSE(Precompile("#define F(a) a\nF"));
        CHECK_FALSE(Precompile("#define F(a) a\nF(1"));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on too many macro arguments, which make the game stop reading", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#define F(a) a\nF(1, 2)"));
    }

    TEST_CASE("MenuPrecompilerT5: Too few macro arguments leave the missing ones empty", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define F(a, b) [a b]\nF(1)") == "[ 1 ]");
        CHECK(Precompile("#define F(a, b) [a b]\nF(, 2)") == "[ 2 ]");
    }

    TEST_CASE("MenuPrecompilerT5: Arguments are not expanded before they replace parameters", "[t5][menu][precompiler]")
    {
        // The result is read again, so macros of arguments are expanded afterwards
        CHECK(Precompile("#define A 1\n#define F(a) a\nF(A)") == "1");
        CHECK(Precompile("#define F(a) #a\n#define A 1\nF(A)") == "\"A\"");
    }

    TEST_CASE("MenuPrecompilerT5: Stringizes arguments without white space", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define S(x) #x\nS(a b + 1)") == "\"ab+1\"");
        CHECK(Precompile("#define S(x) #x\nS(\"q\")") == "\"\"q\"\"");
    }

    TEST_CASE("MenuPrecompilerT5: Drops stringizing operators without parameter", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define S #y\nS") == "y");
        CHECK(Precompile("#define HASH #\nHASH define X") == "define X");
    }

    TEST_CASE("MenuPrecompilerT5: Merges tokens", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define M(a) a ## 1\nM(x)") == "x1");
        CHECK(Precompile("#define M(a, b) a##b\nM(x, y)") == "xy");
        CHECK(Precompile("#define M \"a\" ## \"b\"\nM") == "\"ab\"");
        CHECK(Precompile("#define M(a) a ## _suffix\nM(name)") == "name_suffix");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on tokens that cannot be merged", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#define M(a) a ## +\nM(x)"));
        CHECK_FALSE(Precompile("#define M(a) 1 ## a\nM(x)"));
        CHECK_FALSE(Precompile("#define M ## a\n"));
        CHECK_FALSE(Precompile("#define M a ##\n"));
    }

    TEST_CASE("MenuPrecompilerT5: Expands macros in the result again", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define A B\n#define B 2\nA") == "2");
        CHECK(Precompile("#define CAT(a, b) a##b\n#define xy done\nCAT(x, y)") == "done");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on macros that contain themselves", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#define A A\n"));
        CHECK_FALSE(Precompile("#define A 1 A\n"));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on macros that expand without end", "[t5][menu][precompiler]")
    {
        // The game has no protection against this and never finishes reading the file
        CHECK_FALSE(Precompile("#define A B\n#define B A\nA"));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on macros that repeat themselves or grow without end", "[t5][menu][precompiler]")
    {
        const auto text = GENERATE("#define F(a) G(a)\n#define G(a) F(a)\nF(1)",
                                   "#define F(a) G(a a)\n#define G(a) F(a a)\nF(1)",
                                   "#define A B C\n#define B A\n#define C x\nA",
                                   "#define A(x) B(x x)\n#define B(x) A(x x)\n{ menuDef { name \"m\" rect A(1) 2 3 4 } }");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Finds long cycles of macros", "[t5][menu][precompiler]")
    {
        constexpr auto CYCLE_LENGTH = 5000;
        std::string text;
        for (auto i = 0; i < CYCLE_LENGTH; i++)
            text += std::format("#define M{}(a) M{}(a)\n", i, (i + 1) % CYCLE_LENGTH);
        text += "M0(1)";

        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Expands macros that double their tokens while they end", "[t5][menu][precompiler]")
    {
        constexpr auto DOUBLINGS = 19;
        constexpr auto TOKENS = 1uz << DOUBLINGS;

        // About a million expansions
        std::string expansions = "#define F0(x) x\n";
        for (auto i = 1; i <= DOUBLINGS; i++)
            expansions += std::format("#define F{}(x) F{}(x) F{}(x)\n", i, i - 1, i - 1);
        expansions += std::format("F{}(1)", DOUBLINGS);

        const auto expanded = Precompile(expansions);
        REQUIRE(expanded);
        CHECK(expanded->size() == TOKENS * 2 - 1);

        // Arguments with half a million tokens
        std::string arguments = "#define G0(x) x\n";
        for (auto i = 1; i <= DOUBLINGS; i++)
            arguments += std::format("#define G{}(x) G{}(x x)\n", i, i - 1);
        arguments += std::format("G{}(1)", DOUBLINGS);

        const auto passed = Precompile(arguments);
        REQUIRE(passed);
        CHECK(passed->size() == TOKENS * 2 - 1);

        // Nested calls that end at one token after about a million expansions
        std::string nested = "#define H0(x) x\n";
        for (auto i = 1; i <= DOUBLINGS; i++)
            nested += std::format("#define H{}(x) H{}(H{}(x))\n", i, i - 1, i - 1);
        nested += std::format("H{}(1)", DOUBLINGS);

        CHECK(Precompile(nested) == "1");
    }

    TEST_CASE("MenuPrecompilerT5: Expands long chains of macros that end", "[t5][menu][precompiler]")
    {
        // The Mod Tools linker builds a chain of 1201 macros
        constexpr auto CHAIN_LENGTH = 1201;
        std::string text;
        for (auto i = 0; i < CHAIN_LENGTH; i++)
            text += std::format("#define M{} M{}\n", i, i + 1);
        text += std::format("#define M{} done\nM0", CHAIN_LENGTH);

        CHECK(Precompile(text) == "done");
    }

    TEST_CASE("MenuPrecompilerT5: Macros can be defined again and undefined", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define A 1\n#define A 2\nA") == "2");
        CHECK(Precompile("#define A 1\n#undef A\nA") == "A");
        CHECK(Precompile("#undef NOT_DEFINED\nx") == "x");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on malformed definitions", "[t5][menu][precompiler]")
    {
        const auto text =
            GENERATE("#define\nx", "#define 1 2\n", "#define F(a, a) a\n", "#define F(a b) a\n", "#define F(1) a\n", "#define F(a\n", "#undef\nx");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: A backslash continues definitions on the next line", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define A 1 \\\n 2\nA 3") == "1 2 3");
    }

    TEST_CASE("MenuPrecompilerT5: PC is defined", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#ifdef PC\nyes\n#endif") == "yes");
        CHECK(Precompile("PC") == "");
    }

    // =========================================================
    // Conditional blocks
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Applies conditional blocks", "[t5][menu][precompiler]")
    {
        const auto [conditions, expected] = GENERATE(std::pair<std::string, std::string>{"1 1", "a"},
                                                     std::pair<std::string, std::string>{"0 1", "b"},
                                                     std::pair<std::string, std::string>{"0 0", "c"},
                                                     std::pair<std::string, std::string>{"1 0", "a"});

        const auto text = std::format("#if {}\na\n#elif {}\nb\n#else\nc\n#endif\nd", conditions[0], conditions[2]);
        CHECK(Precompile(text) == expected + " d");
    }

    TEST_CASE("MenuPrecompilerT5: Applies ifdef and ifndef blocks", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define A\n#ifdef A\na\n#endif\n#ifndef A\nb\n#endif\n#ifdef B\nc\n#else\nd\n#endif") == "a d");
    }

    TEST_CASE("MenuPrecompilerT5: Nested blocks in skipped blocks stay skipped", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#if 0\n#if 1\na\n#else\nb\n#endif\nc\n#endif\nd") == "d");
        CHECK(Precompile("#if 0\n#define A 1\n#include \"missing.inc\"\n#error x\n#endif\nA") == "A");
    }

    TEST_CASE("MenuPrecompilerT5: Conditions are evaluated in skipped blocks", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#if 0\n#if NOT_DEFINED\n#endif\n#endif"));
        CHECK_FALSE(Precompile("#if 0\n#elif 1 / 0\n#endif"));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on misplaced conditional directives", "[t5][menu][precompiler]")
    {
        const auto text = GENERATE("#endif\n", "#else\n", "#elif 1\n", "#if 1\n#else\n#else\n#endif\n", "#if 1\n#else\n#elif 1\n#endif\n");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Closes blocks the file leaves open", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#if 1\na") == "a");
        CHECK(Precompile("#if 0\na\n#if 1\nb") == "");
    }

    // =========================================================
    // Evaluation
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Evaluates conditions with the game's operator priorities", "[t5][menu][precompiler]")
    {
        const auto [condition, result] = GENERATE(std::pair<std::string, bool>{"2 + 3 * 4 == 14", true},
                                                  std::pair<std::string, bool>{"(2 + 3) * 4 == 20", true},
                                                  std::pair<std::string, bool>{"7 / 2 == 3 && 7 % 2 == 1", true},
                                                  std::pair<std::string, bool>{"1 || 0 ? 0 : 1", false},
                                                  std::pair<std::string, bool>{"0 ? 0 : 1", true},
                                                  std::pair<std::string, bool>{"1 << 33 == 2", true},
                                                  std::pair<std::string, bool>{"-8 >> 1 == -4", true},
                                                  std::pair<std::string, bool>{"(6 & 3) == 2 && (6 | 1) == 7 && (6 ^ 2) == 4", true},
                                                  std::pair<std::string, bool>{"!0 && ~0 == -1", true},
                                                  std::pair<std::string, bool>{"3 > 2 && 2 >= 2 && 1 < 2 && 2 <= 2 && 1 != 2", true},
                                                  std::pair<std::string, bool>{"defined(PC) && defined PC && !defined(NOT_DEFINED)", true});

        CHECK(Precompile(std::format("#if {}\ntrue\n#else\nfalse\n#endif", condition)) == (result ? "true" : "false"));
    }

    TEST_CASE("MenuPrecompilerT5: Expands macros in conditions", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define VALUE (1 + 1)\n#if VALUE == 2\nyes\n#endif") == "yes");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on conditions the game cannot evaluate", "[t5][menu][precompiler]")
    {
        const auto condition =
            GENERATE("NOT_DEFINED", "1 / 0", "1 % 0", "(-2147483647 - 1) / -1", "(-2147483647 - 1) % -1", "-(1)", "1 +", "(1", "1)", "1 : 2", "\"string\"", "");

        CHECK_FALSE(Precompile(std::format("#if {}\n#endif", condition)));
    }

    TEST_CASE("MenuPrecompilerT5: Evaluates dollar directives", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("$evalint(1 + 2)") == "3");
        CHECK(Precompile("$evalint(1 - 3)") == "- 2");
        CHECK(Precompile("$evalfloat(1 / 4.0)") == "0.25");
        CHECK(Precompile("$evalfloat(1)") == "1.00");
        CHECK(Precompile("#define W 10\n$evalint(W * 2)") == "20");
    }

    TEST_CASE("MenuPrecompilerT5: Writes $evalfloat numbers like the C runtime of the game", "[t5][menu][precompiler]")
    {
        // Values the Mod Tools linker wrote: halves round up, digits after the 17th significant one are zeros
        const auto [expression, expected] =
            GENERATE(std::pair<std::string, std::string>{"1 / 8.0", "0.13"},
                     std::pair<std::string, std::string>{"5 / 8.0", "0.63"},
                     std::pair<std::string, std::string>{"3 / 8.0", "0.38"},
                     std::pair<std::string, std::string>{"1 / 16.0", "0.06"},
                     std::pair<std::string, std::string>{"2.675", "2.67"},
                     std::pair<std::string, std::string>{"0.0 - 0.125", "- 0.13"},
                     std::pair<std::string, std::string>{"16777216.0 * 16777216.0 * 16777216.0", "4722366482869645200000.00"},
                     std::pair<std::string, std::string>{"16777216.0 * 16777216.0 * 16777216.0 * 8.0", "37778931862957162000000.00"},
                     std::pair<std::string, std::string>{"16777216.0 * 16777216.0 * 16777216.0 * 16777216.0", "79228162514264338000000000000.00"},
                     std::pair<std::string, std::string>{"1000000.0 * 1000000.0 * 1000000.0 * 1000000.0 * 1000000.0", "1000000015047466200000000000000.00"});

        CHECK(Precompile(std::format("$evalfloat({})", expression)) == expected);
    }

    TEST_CASE("MenuPrecompilerT5: Fails on $evalfloat results out of the range of a float", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("$evalfloat(1000000000000.0 * 1000000000000.0 * 1000000000000.0 * 1000000000000.0)"));
    }

    TEST_CASE("MenuPrecompilerT5: The numbers of dollar directives keep the sign of the value", "[t5][menu][precompiler]")
    {
        // The game writes the number without sign and puts a minus token before it, but the value keeps the sign
        PrecompilerTest test("$evalint(1 - 3)");
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "-");
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_type == MenuTokenType::NUMBER);
        CHECK(token.m_string == "2");
        CHECK(token.m_int_value == -2);
    }

    TEST_CASE("MenuPrecompilerT5: Fails on dollar directives the game fails on", "[t5][menu][precompiler]")
    {
        const auto text = GENERATE("$unknown", "$evalint(NOT_DEFINED)", "$evalint(1 / 0)", "$\nevalint(1)");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on eval directives outside of skipped blocks", "[t5][menu][precompiler]")
    {
        // The game does not set the value of the numbers they produce
        CHECK_FALSE(Precompile("#eval 1 + 2\n"));
        CHECK_FALSE(Precompile("#evalfloat 1.5\n"));
        CHECK(Precompile("#if 0\n#eval 1 + 2\n#evalfloat 1.5\n#endif\nx") == "x");
        CHECK_FALSE(Precompile("#if 0\n#eval NOT_DEFINED\n#endif\nx"));
    }

    // =========================================================
    // Includes
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Includes files", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("a\n#include \"ui/b.inc\"\nc",
                         {
                             {"ui/b.inc", "b"}
        })
              == "a b c");
        CHECK(Precompile("#include <ui/b.inc>\nc",
                         {
                             {"ui/b.inc", "b"}
        })
              == "b c");
    }

    TEST_CASE("MenuPrecompilerT5: Converts include paths like PC_ConvertPath", "[t5][menu][precompiler]")
    {
        // Two slashes would start a comment, so the repeated separators are backslashes
        PrecompilerTest test("#include \"ui\\\\\\\\sub/b.inc\"",
                             {
                                 {"ui/sub/b.inc", "b"}
        });
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "b");
        CHECK(test.m_precompiler.GetFileName() == "ui\\sub\\b.inc");
        CHECK(test.m_opened == std::vector<std::string>{"ui/sub/b.inc"});
    }

    TEST_CASE("MenuPrecompilerT5: Sanitizes file names like FS_SanitizeFilename", "[t5][menu][precompiler]")
    {
        const auto [fileName, expected] = GENERATE(std::pair<std::string, std::optional<std::string>>{"ui/a.menu", "ui/a.menu"},
                                                   std::pair<std::string, std::optional<std::string>>{"/ui/a.menu", "ui/a.menu"},
                                                   std::pair<std::string, std::optional<std::string>>{"\\\\ui\\a.menu", "ui/a.menu"},
                                                   std::pair<std::string, std::optional<std::string>>{"ui//\\a.menu", "ui/a.menu"},
                                                   std::pair<std::string, std::optional<std::string>>{"./ui/./a.menu.", "ui/a.menu"},
                                                   std::pair<std::string, std::optional<std::string>>{"ui/../ui/a.menu", std::nullopt},
                                                   std::pair<std::string, std::optional<std::string>>{"ui/a..menu", std::nullopt},
                                                   std::pair<std::string, std::optional<std::string>>{"ui/a.menu::$DATA", std::nullopt},
                                                   std::pair<std::string, std::optional<std::string>>{"C:/ui/a.menu", std::nullopt},
                                                   std::pair<std::string, std::optional<std::string>>{"/", std::nullopt});

        CHECK(SanitizeFileName(fileName) == expected);
    }

    TEST_CASE("MenuPrecompilerT5: Includes files with the names the game's file system opens", "[t5][menu][precompiler]")
    {
        const Files files{
            {"ui/x.inc", "x"}
        };
        CHECK(Precompile("#include \"/ui/x.inc\"", files) == "x");
        CHECK(Precompile("#include \"./ui/x.inc\"", files) == "x");
        CHECK_FALSE(Precompile("#include \"ui/../ui/x.inc\"", files));
        CHECK_FALSE(Precompile("#include \"C:/ui/x.inc\"", files));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on included files that do not exist or include themselves", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#include \"ui/missing.inc\"\n"));
        CHECK_FALSE(Precompile("#include \"ui/a.inc\"\n",
                               {
                                   {"ui/a.inc", "#include \"UI/A.inc\"\n"},
                                   {"UI/A.inc", "x"                      }
        }));
        CHECK_FALSE(Precompile("#include \"ui/test.menu\"\n",
                               {
                                   {"ui/test.menu", "x"}
        }));
        CHECK_FALSE(Precompile("#include\nx"));
        CHECK_FALSE(Precompile("#include x\n"));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on include paths longer than the game supports", "[t5][menu][precompiler]")
    {
        const auto path63 = "ui/" + std::string(56, 'a') + ".inc";
        const auto path64 = "ui/" + std::string(57, 'a') + ".inc";
        CHECK(Precompile("#include \"" + path63 + "\"",
                         {
                             {path63, "x"}
        })
              == "x");
        CHECK_FALSE(Precompile("#include \"" + path64 + "\"",
                               {
                                   {path64, "x"}
        }));
    }

    TEST_CASE("MenuPrecompilerT5: The text after an include follows the included file", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#include \"ui/b.inc\" c\nd",
                         {
                             {"ui/b.inc", "b\n"}
        })
              == "b c d");
    }

    TEST_CASE("MenuPrecompilerT5: A definition at the end of an included file continues on the line of the include", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#include \"ui/b.inc\" more\nA",
                         {
                             {"ui/b.inc", "#define A value\n"}
        })
              == "value more");
    }

    TEST_CASE("MenuPrecompilerT5: Included files cannot close blocks of the including file", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("#if 1\n#include \"ui/b.inc\"\n",
                               {
                                   {"ui/b.inc", "#endif\n"}
        }));
    }

    TEST_CASE("MenuPrecompilerT5: Blocks of included files end with them", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#include \"ui/b.inc\"\nafter",
                         {
                             {"ui/b.inc", "#if 0\nskipped\n"}
        })
              == "after");
    }

    // =========================================================
    // Other directives
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Fails on directives the game fails on", "[t5][menu][precompiler]")
    {
        const auto text = GENERATE("#error stop\n", "#line 10\n", "#if 0\n#line 10\n#endif\n", "#unknown\n", "#\ndefine A\n", "#");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Ignores pragmas with the rest of their line", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#pragma once x\ny") == "y");
        CHECK(Precompile("#pragma a \\\n b\ny") == "y");
    }

    TEST_CASE("MenuPrecompilerT5: Directives do not need to start their line", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("a #define B c\nB") == "a c");
    }

    TEST_CASE("MenuPrecompilerT5: Directive names are tokens", "[t5][menu][precompiler]")
    {
        // White space may follow the # and a directive name ends where a name ends
        CHECK(Precompile("# define A 1\nA") == "1");
        CHECK(Precompile("#if(1)\na\n#endif") == "a");
        CHECK(Precompile("#include\"ui/b.inc\"\nc",
                         {
                             {"ui/b.inc", "b"}
        })
              == "b c");
    }

    // =========================================================
    // Tokens
    // =========================================================

    TEST_CASE("MenuPrecompilerT5: Concatenates strings, also from macros", "[t5][menu][precompiler]")
    {
        CHECK(Precompile("#define S \"b\"\nx \"a\" S x") == "x \"ab\" x");
        CHECK(Precompile("#define S(x) #x\n\"a\" S(b) \"c\"") == "\"abc\"");
    }

    TEST_CASE("MenuPrecompilerT5: Concatenates strings with an escaped NUL character like C strings", "[t5][menu][precompiler]")
    {
        // The string ends at the NUL without its closing quote, so concatenating removes its last character instead (PC_ReadToken)
        CHECK(Precompile("#define S \"ab\\0c\"\nS \"d\"") == "\"ad\"");
        CHECK(Precompile("#define S \"a\\0b\"\nS \"c\"") == "\"c\"");
        CHECK(Precompile("#define S \"b\\0c\"\nx \"a\" S") == "x \"ab\"");
        CHECK(Precompile("#define S \"b\\0c\"\nx S S S") == "x \"b\"");
        CHECK(Precompile("#define S \"b\\0c\"\nx \"a\" S S") == "x \"ab\"");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on strings that start with an escaped NUL character", "[t5][menu][precompiler]")
    {
        // Only the opening quote would be left, the game accesses the character before the string when it removes the quotes
        const auto text = GENERATE("\"\\0\"",
                                   "#define S \"\\0\"\nx S S S",
                                   "#define S \"\\0\"\nx \"a\" S S",
                                   "#define M(a, b, c, d) a ## b ## c ## d\nM(\"\\0\", \"\\0\", \"\\0\", \"\\0\")",
                                   "#define M(a, b, c) a ## b ## c\nM(\"\\0\", \"\\0\", \"x\")");
        CHECK_FALSE(Precompile(text));
    }

    TEST_CASE("MenuPrecompilerT5: Fails on more strings following each other than the game can read", "[t5][menu][precompiler]")
    {
        // Empty strings never reach the length limit of a token
        std::string tooMany = "#define E \"\"\nx";
        for (auto i = 0; i < 1001; i++)
            tooMany += " E";
        CHECK_FALSE(Precompile(tooMany));

        std::string text = "#define S \"a\"\nx";
        for (auto i = 0; i < 500; i++)
            text += " S";
        CHECK(Precompile(text) == "x \"" + std::string(500, 'a') + "\"");
    }

    TEST_CASE("MenuPrecompilerT5: Fails on concatenated strings longer than MAX_TOKEN", "[t5][menu][precompiler]")
    {
        const auto half = std::string(510, 'a');
        CHECK(Precompile("#define S \"" + half + "\"\nx \"" + half + "\" S") == "x \"" + half + half + "\"");
        CHECK_FALSE(Precompile("#define S \"" + half + "a\"\nx \"" + half + "a\" S"));
    }

    TEST_CASE("MenuPrecompilerT5: A string at the end of a definition joins a string on the next line", "[t5][menu][precompiler]")
    {
        // The lexer concatenates strings across line breaks before the precompiler sees where the definition ends,
        // so the rest of that line belongs to the definition as well
        CHECK(Precompile("#define S \"a\"\n\"b\" x\nS") == "\"ab\" x");
    }

    TEST_CASE("MenuPrecompilerT5: Strips the quotes of strings", "[t5][menu][precompiler]")
    {
        PrecompilerTest test("\"text\" 'c'");
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_type == MenuTokenType::STRING);
        CHECK(token.m_string == "text");
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_type == MenuTokenType::LITERAL);
        CHECK(token.m_string == "'c'");
    }

    TEST_CASE("MenuPrecompilerT5: Reads tokens of the same line", "[t5][menu][precompiler]")
    {
        PrecompilerTest test("#define B b1 b2\na B\\\nc\nd");
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "a");
        REQUIRE(test.m_precompiler.ReadLine(token));
        CHECK(token.m_string == "b1");
        REQUIRE(test.m_precompiler.ReadLine(token));
        CHECK(token.m_string == "b2");
        REQUIRE(test.m_precompiler.ReadLine(token));
        CHECK(token.m_string == "c");
        CHECK_FALSE(test.m_precompiler.ReadLine(token));
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "d");
        CHECK_FALSE(test.m_precompiler.HasError());
    }

    TEST_CASE("MenuPrecompilerT5: Reads the last token again", "[t5][menu][precompiler]")
    {
        PrecompilerTest test("a b");
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        test.m_precompiler.UnreadLastToken();
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "a");
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(token.m_string == "b");
    }

    TEST_CASE("MenuPrecompilerT5: Reports the line the lexer is at", "[t5][menu][precompiler]")
    {
        PrecompilerTest test("a\n\nb c\nd");
        MenuToken token;
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(test.m_precompiler.GetLine() == 1);
        REQUIRE(test.m_precompiler.ReadToken(token));
        CHECK(test.m_precompiler.GetLine() == 3);
        CHECK(test.m_precompiler.GetFileName() == "ui/test.menu");
    }

    TEST_CASE("MenuPrecompilerT5: Fails at NUL characters", "[t5][menu][precompiler]")
    {
        CHECK_FALSE(Precompile("a\0b"s));
    }
} // namespace test::game::t5::menu
