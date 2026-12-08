#include "Parsing/Impl/IncludingStreamProxy.h"
#include "Parsing/Impl/ParserMultiInputStream.h"
#include "Parsing/ParsingException.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <sstream>
#include <string>
#include <unordered_map>

namespace
{
    class MockInclusionCallback final : public IInclusionCallback
    {
    public:
        std::unordered_map<std::string, std::string> m_files;

        std::unique_ptr<std::istream> OpenIncludedFile(const std::string& filename, const std::string& sourceFile) override
        {
            const auto foundFile = m_files.find(filename);
            if (foundFile == m_files.end())
                return nullptr;

            return std::make_unique<std::istringstream>(foundFile->second);
        }
    };

    std::vector<std::string> ReadAllLines(IParserLineStream& stream)
    {
        std::vector<std::string> lines;
        while (!stream.Eof())
        {
            auto line = stream.NextLine();
            if (!stream.Eof() || !line.m_line.empty())
                lines.emplace_back(std::move(line.m_line));
        }

        return lines;
    }
} // namespace

namespace test::parsing::impl::parser_multi_input_stream
{
    TEST_CASE("ParserMultiInputStream: Can include the same file several times in sequence", "[parsing][parsingstream]")
    {
        MockInclusionCallback callback;
        callback.m_files["ui/b.inc"] = "b";
        std::istringstream root("#include \"ui/b.inc\"\n#include \"ui/b.inc\"\nend\n");

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        IncludingStreamProxy proxy(&stream);

        const auto lines = ReadAllLines(proxy);
        // The include directive lines are consumed by the proxy
        REQUIRE(lines == std::vector<std::string>{"b", "b", "end"});
    }

    TEST_CASE("ParserMultiInputStream: Reports a file including itself", "[parsing][parsingstream]")
    {
        MockInclusionCallback callback;
        std::istringstream root("first\n#include \"UI\\/A.menu\"\n");

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        stream.SetRejectRecursiveIncludes(true);
        IncludingStreamProxy proxy(&stream);

        REQUIRE(proxy.NextLine().m_line == "first");
        try
        {
            proxy.NextLine();
            FAIL("Expected a ParsingException");
        }
        catch (const ParsingException& e)
        {
            CHECK(e.Position().m_filename.get() == "ui/a.menu");
            CHECK(e.Position().m_line == 2);
            CHECK_THAT(e.Message(), Catch::Matchers::ContainsSubstring("recursively included (ui/a.menu -> UI\\/A.menu)"));
        }
    }

    TEST_CASE("ParserMultiInputStream: Reports an include cycle over several files", "[parsing][parsingstream]")
    {
        MockInclusionCallback callback;
        callback.m_files["ui/b.inc"] = "#include \"ui/c.inc\"\n";
        callback.m_files["ui/c.inc"] = "\n\n#include \"ui/b.inc\"\n";
        std::istringstream root("#include \"ui/b.inc\"\n");

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        stream.SetRejectRecursiveIncludes(true);
        IncludingStreamProxy proxy(&stream);

        try
        {
            ReadAllLines(proxy);
            FAIL("Expected a ParsingException");
        }
        catch (const ParsingException& e)
        {
            CHECK(e.Position().m_filename.get() == "ui/c.inc");
            CHECK(e.Position().m_line == 3);
            CHECK_THAT(e.Message(), Catch::Matchers::ContainsSubstring("(ui/b.inc -> ui/c.inc -> ui/b.inc)"));
        }
    }

    TEST_CASE("ParserMultiInputStream: Recursive includes are only rejected when enabled", "[parsing][parsingstream]")
    {
        // Without the check, "#pragma once" stops the recursion like before
        MockInclusionCallback callback;
        callback.m_files["ui/a.menu"] = "#pragma once\nfirst\n#include \"ui/a.menu\"\nend\n";
        std::istringstream root(callback.m_files["ui/a.menu"]);

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        IncludingStreamProxy proxy(&stream);

        const auto lines = ReadAllLines(proxy);
        REQUIRE(lines == std::vector<std::string>{"first", "end"});
    }

    TEST_CASE("ParserMultiInputStream: Text after an include is read after the included file with game precompiler semantics", "[parsing][parsingstream]")
    {
        MockInclusionCallback callback;
        callback.m_files["ui/b.inc"] = "b\n";
        std::istringstream root("#include \"ui/b.inc\" ; after\nend\n");

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        IncludingStreamProxy proxy(&stream);
        proxy.SetGamePrecompilerSemantics(true);

        // The emptied include directive comes first, so the following streams know which file included the others
        const auto lines = ReadAllLines(proxy);
        REQUIRE(lines.size() == 4u);
        CHECK(lines[0].empty());
        CHECK(lines[1] == "b");
        CHECK(lines[2].substr(lines[2].find_first_not_of(' ')) == "; after");
        CHECK(lines[3] == "end");
    }

    TEST_CASE("ParserMultiInputStream: Pragmas are passed on with game precompiler semantics", "[parsing][parsingstream]")
    {
        MockInclusionCallback callback;
        std::istringstream root("#pragma once\nx\n");

        ParserMultiInputStream stream(root, "ui/a.menu", callback);
        IncludingStreamProxy proxy(&stream);
        proxy.SetGamePrecompilerSemantics(true);

        const auto lines = ReadAllLines(proxy);
        REQUIRE(lines == std::vector<std::string>{"#pragma once", "x"});
    }
} // namespace test::parsing::impl::parser_multi_input_stream
