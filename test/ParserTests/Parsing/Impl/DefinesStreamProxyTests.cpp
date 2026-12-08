#include "Parsing/Impl/DefinesStreamProxy.h"
#include "Parsing/Mock/MockParserLineStream.h"
#include "Parsing/ParsingException.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

using namespace Catch::Matchers;

namespace test::parsing::impl::defines_stream_proxy
{
    void ExpectLine(IParserLineStream* stream, const int lineNumber, const std::string& value)
    {
        auto line = stream->NextLine();
        REQUIRE(line.m_line_number == lineNumber);
        REQUIRE(line.m_line == value);
    }

    void ExpectErrorInLine(IParserLineStream* stream, const int lineNumber, const int columnNumber)
    {
        REQUIRE_THROWS_MATCHES(
            stream->NextLine(), ParsingException, MessageMatches(ContainsSubstring("L" + std::to_string(lineNumber) + ":" + std::to_string(columnNumber))));
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple define and positive ifdef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef ASDF",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple define and negative ifdef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef NONO",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple define and positive ifndef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifndef NONO",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple define and negative ifndef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifndef ASDF",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure else is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef NONO",
            "Hello World1",
            "#else",
            "Hello World2",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello World2");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure nested ifdef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef ASDF",
            "#ifdef NONO",
            "Hello World1",
            "#else",
            "Hello World2",
            "#endif",
            "#else",
            "#ifdef ASDF",
            "Hello World3",
            "#else",
            "Hello World4",
            "#endif",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "Hello World2");
        ExpectLine(&proxy, 7, "");
        ExpectLine(&proxy, 8, "");
        ExpectLine(&proxy, 9, "");
        ExpectLine(&proxy, 10, "");
        ExpectLine(&proxy, 11, "");
        ExpectLine(&proxy, 12, "");
        ExpectLine(&proxy, 13, "");
        ExpectLine(&proxy, 14, "");
        ExpectLine(&proxy, 15, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure undef is working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef ASDF",
            "Hello World",
            "#endif",
            "#undef ASDF",
            "#ifdef ASDF",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "");
        ExpectLine(&proxy, 8, "");
        ExpectLine(&proxy, 9, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure undef does not undefine everything", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF",
            "#ifdef ASDF",
            "Hello World",
            "#endif",
            "#undef NONO",
            "#ifdef ASDF",
            "Hello World",
            "#endif",
            "Hello Galaxy",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "Hello World");
        ExpectLine(&proxy, 8, "");
        ExpectLine(&proxy, 9, "Hello Galaxy");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple defines are working", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF LOL",
            "ASDF",
            "A ASDF B",
            "ASDF B",
            "A ASDF",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "LOL");
        ExpectLine(&proxy, 3, "A LOL B");
        ExpectLine(&proxy, 4, "LOL B");
        ExpectLine(&proxy, 5, "A LOL");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure defines can be surrounded by symbols", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ASDF LOL",
            "!ASDF%",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "!LOL%");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use multiple defines in one line", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define A Hello",
            "#define B world",
            "A my dear B!",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello my dear world!");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure defines in disabled block are ignored", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#ifdef LOLO",
            "#define hello world",
            "#endif",
            "hello",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "hello");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure undefs in disabled block are ignored", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define hello world",
            "#ifdef LOLO",
            "#undef hello",
            "#endif",
            "hello",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "world");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can define name with underscores and digits", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define __int16 short",
            "unsigned __int16 value;",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "unsigned short value;");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure define can render parameters", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(universe) hello universe",
            "test(mr moneyman)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "hello mr moneyman");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can add define with parameters surrounded by symbols", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(x) alignas(x)",
            "struct test(1337) test_struct",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "struct alignas(1337) test_struct");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use parameter multiple times", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(x) x|x|x|x",
            "struct test(1337) test_struct",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "struct 1337|1337|1337|1337 test_struct");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use parameterized define in between symbols", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(x) x|x|x|x",
            "%test(5)%",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "%5|5|5|5%");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can define multiple parameters", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(a1, a2, a3) a1 + a2 = a3",
            "make calc test(1, 2, 3);",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "make calc 1 + 2 = 3;");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can define multiple parameters without spacing", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(a1,a2,a3) a1+a2=a3",
            "make calc test(1,2,3);",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "make calc 1+2=3;");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can define parameters with underscore", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define test(test_parameter) this is test_parameter",
            "Apparently test(a very cool text);",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Apparently this is a very cool text;");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure does not expand macros in strings", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define TEST Wrong",
            "System.out.println(\"TEST\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "System.out.println(\"TEST\")");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple if is working with truthy value", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#if 1",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello World");
        ExpectLine(&proxy, 3, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple if is working with non-truthy value", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#if 0",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure simple if is working with calculated values", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#if 0 || 1",
            "Hello World",
            "#endif",
            "#if 0 && 1",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello World");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can handle defined operator with defined definition", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff 1",
            "#if defined(someStuff)",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can handle defined operator with undefined definition", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff 1",
            "#if defined(someStuff) && defined(thisIsNotDefined)",
            "Hello World",
            "#endif",
            "#if defined(thisIsNotDefined)",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can negate spaced defined operator", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#if defined( CONSOLE ) && !defined( SPLITSCREEN )",
            "Console",
            "#else",
            "PC",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "PC");
        ExpectLine(&proxy, 5, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use elif", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff 1",
            "#if defined(someStuff) && defined(thisIsNotDefined)",
            "Hello World",
            "#elif 1",
            "Hello Universe",
            "#elif 1",
            "Hello Galaxy",
            "#endif",
            "#if defined(thisIsNotDefined)",
            "Hello World",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "Hello Universe");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "");
        ExpectLine(&proxy, 8, "");
        ExpectLine(&proxy, 9, "");
        ExpectLine(&proxy, 10, "");
        ExpectLine(&proxy, 11, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure elif does not work when if was true", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff 1",
            "#if defined(someStuff)",
            "Hello World",
            "#elif 1",
            "Hello Universe",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello World");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use else when no elif matched", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff 1",
            "#if 0",
            "Hello World",
            "#elif 0",
            "Hello Universe",
            "#else",
            "Hello Galaxy",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "Hello Galaxy");
        ExpectLine(&proxy, 8, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use parenthesis in parameters values", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with (parenthesis) and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello A sentence with (parenthesis) and stuff World");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use comma in parenthesis in parameters values", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with (parenthesis and a , character) and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello A sentence with (parenthesis and a , character) and stuff World");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use comma in square brackets in parameters values", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with [brackets and a , character] and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello A sentence with [brackets and a , character] and stuff World");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use comma in curly braces in parameters values", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with {braces and a , character} and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "Hello A sentence with {braces and a , character} and stuff World");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure can use empty final parameter value in nested macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define inner(param1, param2) param1+param2+end",
            "#define outer(param1) inner(param1, )",
            "outer(begin)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "begin++end");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure throws error on unclosed parenthesis in params", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with [brackets and a , character and stuff)",
            "someStuff(A sentence with {braces and a , character and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectErrorInLine(&proxy, 2, 64);
        ExpectErrorInLine(&proxy, 3, 62);

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure throws error on parenthesis in params closed with wrong equivalent", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World",
            "someStuff(A sentence with (parenthesis and a , character] and stuff)",
            "someStuff(A sentence with [brackets and a , character} and stuff)",
            "someStuff(A sentence with {braces and a , character) and stuff)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectErrorInLine(&proxy, 2, 57);
        ExpectErrorInLine(&proxy, 3, 54);
        ExpectErrorInLine(&proxy, 4, 52);

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Ensure defines can go over multiple lines", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define someStuff(param1) Hello param1 World \\",
            "and hello universe",
            "someStuff(lovely)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "Hello lovely World and hello universe");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Macro definition can span multiple lines when used with backslash", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro( \\",
            "  a, \\",
            "  b, \\",
            "  c) a + b - c",
            "testMacro(1, 2, 3)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "1 + 2 - 3");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Function macro call can have space before arguments", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define CHOICE_X(itemIndex) itemIndex",
            "CHOICE_X(2)",
            "CHOICE_X (2)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "2");
        ExpectLine(&proxy, 3, "2");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Macro definition that has unclosed parameters throws an error", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(",
            "  a,",
            "  b,",
            "  c) a + b - c",
            "testMacro(1, 2, 3)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectErrorInLine(&proxy, 1, 19);
    }

    TEST_CASE("DefinesStreamProxy: Macro usages can span multiple lines if they have args", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a, b, c) Hello a, this is b. Lets meet at c!",
            "testMacro(",
            "Peter,",
            "Anna,",
            "the cinema",
            ")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "Hello Peter, this is Anna. Lets meet at the cinema!");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Macro arguments can contain strings with commas and brackets", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a, b) [a|b]",
            R"(testMacro("Hello, world", "a ) b"))",
            R"(testMacro("with \"quotes, and\" more", x))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, R"(["Hello, world"|"a ) b"])");
        ExpectLine(&proxy, 3, R"(["with \"quotes, and\" more"|x])");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use second macro after multi-line macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define LOL HAHA",
            "#define testMacro(a, b) a likes b",
            "testMacro(",
            "Peter,",
            "Anna",
            ") LOL funny",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "Peter likes Anna HAHA funny");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use second multi-line macro after multi-line macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define LOL HAHA",
            "#define testMacro(a, b) a likes b",
            "testMacro(",
            "Peter,",
            "Anna",
            ") and testMacro(",
            "Anna,",
            "Peter",
            ")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "Peter likes Anna and ");
        ExpectLine(&proxy, 7, "");
        ExpectLine(&proxy, 8, "");
        ExpectLine(&proxy, 9, "Anna likes Peter");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use strinizing operator", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a) #a",
            "testMacro(Hello)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "\"Hello\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use stringizing operator inside sample code", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a) System.out.println(#a)",
            "testMacro(Hello)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "System.out.println(\"Hello\")");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Stringization does not expand macros", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define TEST WRONG",
            "#define TESTTWO(b) WRONG WITH ARG b",
            "#define STR(a) #a",
            "STR(TEST)",
            "STR(TESTTWO(testArg))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "\"TEST\"");
        ExpectLine(&proxy, 5, "\"TESTTWO(testArg)\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator with identifier", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a) Hello##a",
            "testMacro(World)",
            "testMacro(5)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "HelloWorld");
        ExpectLine(&proxy, 3, "Hello5");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator with string", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a) \"Hello\"##a",
            "testMacro(\"World\")",
            "testMacro(\"5\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "\"HelloWorld\"");
        ExpectLine(&proxy, 3, "\"Hello5\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can token-join symbols", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define GLUE(a, b) a ## b",
            "GLUE(+, =)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "+=");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can token-join symbols and identifiers", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define GLUE(a, b) a ## b",
            "GLUE(+, hello)",
            "GLUE(world, =)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "+hello");
        ExpectLine(&proxy, 3, "world=");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can token-join strings", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define GLUE(a, b) a ## b",
            "GLUE(\"Hello\", \"World\")",
            "GLUE(\"\", \"Cat\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "\"HelloWorld\"");
        ExpectLine(&proxy, 3, "\"Cat\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Combined string tokens keep escape sequences", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define GLUE(a, b) a ## b",
            "GLUE(\"He\\\"llo\", \"W\\\\orld\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "\"He\\\"lloW\\\\orld\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator in arguments of nested macros", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define s(t) #t",
            "#define tag(id) s(id##_tag)",
            "#define outer(list) tag(list##_member0)",
            "outer(party)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "\"party_member0_tag\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can chain token-pasting operators", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define member(list, i) list##_member##i",
            "member(party, 0)",
            "#define glue(a, b, c) a ## b ## c",
            "glue(\"Hello\", \" \", \"World\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "party_member0");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "\"Hello World\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator with string and stringization outside macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define s(t) #t",
            "#define testMacro(a) \"Hello\" ## a",
            "testMacro(s(World))",
            "testMacro(s(5))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"HelloWorld\"");
        ExpectLine(&proxy, 4, "\"Hello5\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator with string and stringization inside macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define s(t) #t",
            "#define testMacro(a) \"Hello\" ## s(a)",
            "testMacro(World)",
            "testMacro(5)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"HelloWorld\"");
        ExpectLine(&proxy, 4, "\"Hello5\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can omit whitespace when using token-pasting operator in combination with stringization macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define s(t) #t",
            "#define testMacro(a) \"Hello\"##s(a)",
            "testMacro(World)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"HelloWorld\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can omit whitespace when using token-pasting operator and stringization on same macro parameter", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define testMacro(a) \"Hello\"###a",
            "testMacro(World)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "\"HelloWorld\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator after length deflating macros", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define VERY_LONG_MACRO \"T\"",
            "#define testMacro(a) VERY_LONG_MACRO VERY_LONG_MACRO \"Hello\"##a VERY_LONG_MACRO",
            "testMacro(\"World\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"T\" \"T\" \"HelloWorld\" \"T\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Can use token-pasting operator after length inflating macros", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define BLA \"This is very long\"",
            "#define testMacro(a) BLA BLA \"Hello\"##a BLA",
            "testMacro(\"World\")",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"This is very long\" \"This is very long\" \"HelloWorld\" \"This is very long\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Interprets nested macros in context of top-level macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define TEST HELLO",
            "TEST",
            "#define HELLO ONE",
            "TEST",
            "#undef HELLO",
            "TEST",
            "#define HELLO TWO",
            "TEST",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "HELLO");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "ONE");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "HELLO");
        ExpectLine(&proxy, 7, "");
        ExpectLine(&proxy, 8, "TWO");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Recursive macro usages stops upon first reuse of same macro", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ONE TWO",
            "#define TWO THREE",
            "#define THREE ONE",
            "ONE",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "ONE");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Macro arguments are expanded before substitution", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define PICK(a, b, c) ((a > b) ? c : 0)",
            "#define PICK_1(i) PICK(i, 1, 10)",
            "#define PICK_2(i) PICK(i, 2, PICK_1(i))",
            "PICK_2(x)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "((x > 2) ? ((x > 1) ? 10 : 0) : 0)");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Stringized macro arguments are not expanded", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define VALUE 5",
            "#define STR(a) #a a",
            "STR(VALUE)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"VALUE\" 5");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Arguments that are only stringized are not expanded", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define JOIN(a) a##_x",
            "#define STR(a) #a",
            "STR(JOIN(1))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "\"JOIN(1)\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Arguments that are not pasted are expanded in macros using token pasting", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define WRAP(p, x) p##_fn(x)",
            "WRAP(a, WRAP(b, 1))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "a_fn(b_fn(1))");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Function-like macro names without parameters are not expanded", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ID(x) x",
            "#define CALL(f, x) f(x)",
            "CALL(ID, zz)",
            "ID + 1",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "zz");
        ExpectLine(&proxy, 4, "ID + 1");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Self-referencing macros in arguments are only expanded once", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define SELF SELF plus",
            "#define ID(x) x",
            "ID(SELF)",
            "ID(ID(SELF))",
            "#define STR(a) #a",
            "#define XSTR(a) STR(a)",
            "XSTR(SELF)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "SELF plus");
        ExpectLine(&proxy, 4, "SELF plus");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "");
        ExpectLine(&proxy, 7, "\"SELF plus\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Only macros with args parse parenthesis", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ONE result",
            "#define TWO() result",
            "#define THREE(f) result",
            "ONE()",
            "TWO()",
            "THREE(f)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "result()");
        ExpectLine(&proxy, 5, "result");
        ExpectLine(&proxy, 6, "result");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Parameters next to a token pasted parameter are expanded", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define WRAP(p, x) x p ## _fn",
            "#define F(a, b) a b ## _x",
            "#define G(a, b) x ## a b",
            "WRAP(a, WRAP(b, 1))",
            "F(F(1, y), z)",
            "G(y, G(z, 1))",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "1 b_fn a_fn");
        ExpectLine(&proxy, 5, "1 y_x z_x");
        ExpectLine(&proxy, 6, "xy xz 1");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Token pasting keeps recursive macros of other tokens disabled", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define SELF SELF plus",
            "#define ID(x) x",
            "#define MIX(x, y) x + y ## _fn",
            "#define PASTE_SELF(a) a ## _x OTHER",
            "#define OTHER PASTE_SELF(foo)",
            "ID(MIX(SELF, a))",
            "ID(OTHER)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "SELF plus + a_fn");
        ExpectLine(&proxy, 7, "foo_x OTHER");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics substitute arguments before expanding them", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define FOO 3",
            "#define INNER(i) \"x\"#i",
            "#define OUTER(i) INNER(i)",
            "#define STR(x) #x",
            "#define CAT(a, b) a##b",
            "#define NAME foo",
            "OUTER(FOO)",
            "STR(a  b + \"c d\")",
            "CAT(NAME, 2)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        for (auto i = 1; i <= 6; i++)
            ExpectLine(&proxy, i, "");
        // The games keep the tokens of a substituted argument apart from the tokens around it
        ExpectLine(&proxy, 7, "\"x\" \"FOO\"");
        ExpectLine(&proxy, 8, "\"ab+\\\"c d\\\"\"");
        ExpectLine(&proxy, 9, "NAME2");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics read expansions again with the following text", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define f(x) x+1",
            "#define g f",
            "#define PICK(a, b, c) ((a > b) ? c : 0)",
            "#define PICK_1(i) PICK(i, 1, 10)",
            "#define PICK_2(i) PICK(i, 2, PICK_1(i))",
            "#define F(a, b) a b ## _x",
            "g(2)",
            "PICK_2(x)",
            "F(F(1, y), z)",
            "end g",
            "(3)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        for (auto i = 1; i <= 6; i++)
            ExpectLine(&proxy, i, "");
        ExpectLine(&proxy, 7, "2 +1");
        ExpectLine(&proxy, 8, "(( x  > 2 ) ? (( x   > 1 ) ? 10 : 0) : 0)");
        ExpectLine(&proxy, 9, "1 y_x z_x");
        // Like the games, the parameters of an expanded macro can start on the next line
        ExpectLine(&proxy, 10, "end ");
        ExpectLine(&proxy, 11, "3 +1");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics do not expand inside of quotes", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define NAME foo",
            "#define Q(x) 'x' \"x\" x",
            "exec 'NAME' \"NAME\" NAME Q(1)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "exec 'NAME' \"NAME\" foo 'x' \"x\" 1");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics expand macro parameters over several lines", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define ADD(a, b) a + b",
            "#define V 1",
            "ADD(1,",
            "2) ADD(3, 4)",
            "#if V",
            "yes",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "1 + 2 3 + 4");
        ExpectLine(&proxy, 5, "");
        ExpectLine(&proxy, 6, "yes");
        ExpectLine(&proxy, 7, "");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on macros that expand into themselves", "[parsing][parsingstream]")
    {
        const auto lines = GENERATE(std::vector<std::string>{"#define SELF OTHER plus", "#define OTHER SELF", "SELF"},
                                    std::vector<std::string>{"#define A B", "#define B A", "A"},
                                    std::vector<std::string>{"#define A B(1)", "#define B(x) A", "A"});

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        for (auto i = 1uz; i < lines.size(); i++)
            ExpectLine(&proxy, static_cast<int>(i), "");

        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("does not stop expanding into itself")));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on function-like macros without parameters", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define f(x) x",
            "f + 1",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("is used without parameters")));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics drop backslashes inside of macro definitions", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define A first \\ second \"a\\\\b\" \\",
            "    third",
            "A",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "first   second \"a\\\\b\"      third");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Macros are not expanded inside of numbers", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define x10 2",
            "#define F 5",
            "0x10 1.5e10 x10",
        };

        SECTION("C")
        {
            MockParserLineStream mockStream(lines);
            DefinesStreamProxy proxy(&mockStream);

            ExpectLine(&proxy, 1, "");
            ExpectLine(&proxy, 2, "");
            ExpectLine(&proxy, 3, "0x10 1.5e10 2");
            REQUIRE(proxy.Eof());
        }

        SECTION("Game precompiler")
        {
            // Like PS_ReadNumber: a number ends where the games stop reading it, hexadecimal numbers at upper case letters other than "A"
            const std::vector<std::string> gameLines{
                "#define x10 2",
                "#define F 5",
                "0x10 0x1F 1x10",
            };
            MockParserLineStream mockStream(gameLines);
            DefinesStreamProxy proxy(&mockStream);
            proxy.SetGamePrecompilerSemantics(true);

            ExpectLine(&proxy, 1, "");
            ExpectLine(&proxy, 2, "");
            ExpectLine(&proxy, 3, "0x10 0x1 5 1 2");
            REQUIRE(proxy.Eof());
        }
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics keep tokens apart", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define SUB(a, b) (a-b)",
            "#define NEG -100",
            "#define POS 5",
            "#define F(x) x\\",
            "y",
            "#define ITEM(body) { body }",
            "SUB(1, -2) (10-NEG) 2POS",
            "F(1)",
            "ITEM(decoration",
            "visible 1)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        for (auto i = 1; i <= 6; i++)
            ExpectLine(&proxy, i, "");
        ExpectLine(&proxy, 7, "( 1 - -2 ) (10- -100 ) 2 5");
        ExpectLine(&proxy, 8, "1 y");
        ExpectLine(&proxy, 9, "");
        ExpectLine(&proxy, 10, "{ decoration visible 1 }");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics merge tokens like the games", "[parsing][parsingstream]")
    {
        const auto [usage, expected] = GENERATE(std::pair<std::string, std::string>{"CAT(a, 1)", "a1"},
                                                std::pair<std::string, std::string>{"CAT(a, b)", "ab"},
                                                std::pair<std::string, std::string>{"CAT(\"a\", \"b\")", "\"ab\""},
                                                std::pair<std::string, std::string>{"ID('a##b')", "'a##b'"});

        const std::vector<std::string> lines{
            "#define CAT(a, b) a##b",
            "#define ID(x) x",
            usage,
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        const auto line = proxy.NextLine();
        CHECK(line.m_line.substr(line.m_line.find_first_not_of(' '), line.m_line.find_last_not_of(' ') + 1 - line.m_line.find_first_not_of(' ')) == expected);
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on merges the games reject", "[parsing][parsingstream]")
    {
        const auto usage = GENERATE(std::string("CAT(1, 2)"), std::string("CAT(1, a)"), std::string("CAT('a', b)"), std::string("CAT(a, \"b\")"));

        const std::vector<std::string> lines{
            "#define CAT(a, b) a##b",
            usage,
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        REQUIRE_THROWS_AS(proxy.NextLine(), ParsingException);
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics read parameters that start on a later line", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define F(x) x + 1",
            "a F",
            "",
            "(2) b",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "a ");
        ExpectLine(&proxy, 3, "");
        ExpectLine(&proxy, 4, "2 + 1 b");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail when the parameters on a later line are missing", "[parsing][parsingstream]")
    {
        const auto lines = GENERATE(std::vector<std::string>{"#define F(x) x", "name F", "}"}, std::vector<std::string>{"#define F(x) x", "name F"});

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "name ");
        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("is used without parameters")));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics check the parameter count", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define EMPTY() x",
            "#define TWO(a, b) a|b",
            "EMPTY() TWO(1) TWO({1, 2}) TWO(\"x\", {)",
            "TWO(1, 2, 3)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        // A macro defined with empty parentheses reads none, missing parameters are empty and only parentheses nest
        ExpectLine(&proxy, 3, "x () 1 | {1 | 2} \"x\" | {");
        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("takes 2 parameters but is used with 3")));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics end conditional blocks with their file", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "first",
            "after",
        };

        MockParserLineStream mockStream(lines);
        mockStream.AddIncludeLines("inc", {"#ifdef NOT_DEFINED", "#define X"});
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "first");
        REQUIRE(proxy.IncludeFile("inc"));
        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 2, "after");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics handle directives like the games", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#pragma once",
            "#if 0",
            "#error not reached",
            "#eval 1",
            "#endif",
            "exec \"say #define X\" #\"hash\"",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        for (auto i = 1; i <= 5; i++)
            ExpectLine(&proxy, i, "");
        ExpectLine(&proxy, 6, "exec \"say #define X\" #\"hash\"");

        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on directives the games fail on", "[parsing][parsingstream]")
    {
        const auto [directive, message] = GENERATE(std::pair<std::string, std::string>{"#error stop", "#error directive: stop"},
                                                   std::pair<std::string, std::string>{"#line 5", "#line"},
                                                   std::pair<std::string, std::string>{"#eval 1", "#eval is not supported"},
                                                   std::pair<std::string, std::string>{"#unknown", "Unknown precompiler directive #unknown"},
                                                   std::pair<std::string, std::string>{"text #define X", "Text before a precompiler directive"},
                                                   std::pair<std::string, std::string>{"#define SELF SELF plus", "refers to itself"});

        const std::vector<std::string> lines{directive};
        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring(message)));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics evaluate conditions with integer values", "[parsing][parsingstream]")
    {
        // Like PC_Directive_if, which uses the integer value of number tokens
        const auto [condition, expected] = GENERATE(std::pair<std::string, std::string>{"#if 0.5", ""},
                                                    std::pair<std::string, std::string>{"#if 1.9 == 1", "yes"},
                                                    std::pair<std::string, std::string>{"#if 0b10 == 2", "yes"},
                                                    std::pair<std::string, std::string>{"#if 0x1A == 26", "yes"},
                                                    std::pair<std::string, std::string>{"#if 3 / 2 == 1", "yes"},
                                                    std::pair<std::string, std::string>{"#if(1)", "yes"},
                                                    std::pair<std::string, std::string>{"#  if 1", "yes"});

        const std::vector<std::string> lines{
            condition,
            "yes",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, expected);
        ExpectLine(&proxy, 3, "");
        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics allow whitespace after the hash of a directive", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "# define X 1",
            "\t#\tifdef X",
            "X",
            "# endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "1");
        ExpectLine(&proxy, 4, "");
        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics do not keep number suffixes when merging", "[parsing][parsingstream]")
    {
        // PS_ReadNumber does not keep the suffixes in the text of the number token that PC_MergeTokens joins
        const std::vector<std::string> lines{
            "#define CAT(a, b) a##b",
            "CAT(mode, 1u) CAT(x, 2L)",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        const auto line = proxy.NextLine();
        CHECK(line.m_line.find("mode1 ") != std::string::npos);
        CHECK(line.m_line.find("x2") != std::string::npos);
        CHECK(line.m_line.find('u') == std::string::npos);
        CHECK(line.m_line.find('L') == std::string::npos);
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on unsupported or misplaced usages", "[parsing][parsingstream]")
    {
        const auto [lines, message] = GENERATE(
            std::pair<std::vector<std::string>, std::string>{
                {"#define M(x) x", "name M(", "a"},
                "are not closed"
        },
            std::pair<std::vector<std::string>, std::string>{{"#define CHAR 'a'", "CHAR 'b'"}, "literal next to another literal"},
            std::pair<std::vector<std::string>, std::string>{{"#define CHAR 'a'", "'b' CHAR"}, "literal next to another literal"});

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        REQUIRE_THROWS_MATCHES(
            [&proxy]
            {
                while (!proxy.Eof())
                    proxy.NextLine();
                proxy.NextLine();
            }(),
            ParsingException,
            MessageMatches(ContainsSubstring(message)));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on ending the conditional block of another file", "[parsing][parsingstream]")
    {
        const auto directive = GENERATE(std::string("#endif"), std::string("#else"), std::string("#elif 1"));

        const std::vector<std::string> lines{
            "#if 1",
            "after",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        mockStream.AddIncludeLines("inc", {directive});
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        REQUIRE(proxy.IncludeFile("inc"));
        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("Misplaced #")));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics accept defined without parentheses", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{
            "#define YES",
            "#if defined YES && !defined NO",
            "yes",
            "#endif",
        };

        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        ExpectLine(&proxy, 3, "yes");
        ExpectLine(&proxy, 4, "");
        REQUIRE(proxy.Eof());
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on conditions the games cannot evaluate", "[parsing][parsingstream]")
    {
        const auto [condition, message] = GENERATE(std::pair<std::string, std::string>{"#if NOPE", "\"NOPE\" in a condition, it is not defined"},
                                                   std::pair<std::string, std::string>{"#if \"abc\"", "Strings and literals cannot be evaluated"},
                                                   std::pair<std::string, std::string>{"#if 'a'", "Strings and literals cannot be evaluated"},
                                                   std::pair<std::string, std::string>{"#if 1 ? 0 : 1", "conditional operator is not supported"});

        const std::vector<std::string> lines{condition, "x", "#endif"};
        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring(message)));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on misplaced else and elif", "[parsing][parsingstream]")
    {
        const auto [directive, message] =
            GENERATE(std::pair<std::string, std::string>{"#else", "#else after #else"}, std::pair<std::string, std::string>{"#elif 1", "Misplaced #elif"});

        const std::vector<std::string> lines{"#if 0", "#else", directive, "#endif"};
        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        ExpectLine(&proxy, 1, "");
        ExpectLine(&proxy, 2, "");
        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring(message)));
    }

    TEST_CASE("DefinesStreamProxy: Game precompiler semantics fail on macro parameters with the same name", "[parsing][parsingstream]")
    {
        const std::vector<std::string> lines{"#define S(x, x) x"};
        MockParserLineStream mockStream(lines);
        DefinesStreamProxy proxy(&mockStream);
        proxy.SetGamePrecompilerSemantics(true);

        REQUIRE_THROWS_MATCHES(proxy.NextLine(), ParsingException, MessageMatches(ContainsSubstring("Two parameters of the macro are called \"x\"")));
    }
} // namespace test::parsing::impl::defines_stream_proxy
