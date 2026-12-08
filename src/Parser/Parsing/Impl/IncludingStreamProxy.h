#pragma once

#include "AbstractDirectiveStreamProxy.h"
#include "Parsing/IParserLineStream.h"

#include <functional>
#include <optional>
#include <set>
#include <vector>

class IncludingStreamProxy final : public AbstractDirectiveStreamProxy
{
    static constexpr const char* INCLUDE_QUOTES_ERROR = "Invalid include directive. Expected \"\" or <>";
    static constexpr const char* INCLUDE_DIRECTIVE = "include";
    static constexpr const char* PRAGMA_DIRECTIVE = "pragma";
    static constexpr const char* ONCE_PRAGMA_COMMAND = "once";

    IParserLineStream* const m_stream;
    std::set<std::string> m_included_files;
    std::function<bool(const ParserLine& line)> m_is_in_active_block;
    bool m_game_precompiler_semantics;

    // With game precompiler semantics: the text after include directives, which is read after the included file
    std::vector<ParserLine> m_text_after_includes;
    std::optional<ParserLine> m_next_line;

    [[nodiscard]] static bool
        ExtractIncludeFilename(const ParserLine& line, size_t includeDirectivePosition, size_t& filenameStartPosition, size_t& filenameEndPosition);
    [[nodiscard]] bool MatchIncludeDirective(const ParserLine& line, size_t directiveStartPos, size_t directiveEndPos);
    [[nodiscard]] bool MatchPragmaOnceDirective(const ParserLine& line, size_t directiveStartPos, size_t directiveEndPos);
    [[nodiscard]] bool MatchDirectives(const ParserLine& line);

public:
    explicit IncludingStreamProxy(IParserLineStream* stream);

    /**
     * \brief Makes directives only apply in active conditional blocks, like an include inside of a false #ifdef.
     * Conditional blocks are evaluated by a later proxy (usually \c DefinesStreamProxy) that asks this proxy for lines one by one,
     * so its state always matches the line that is read next.
     * The same callback can also suppress directives of lines that continue a macro definition.
     * \param isInActiveBlock Returns whether the directives of the given line, which is read next, apply, for example because it is in an
     * active conditional block
     */
    void SetConditionalBlockState(std::function<bool(const ParserLine& line)> isInActiveBlock);

    /**
     * \brief Handles directives like the precompiler of the games: text after an include directive is read after the included file
     * and "#pragma once" is not supported (the line is passed on).
     */
    void SetGamePrecompilerSemantics(bool value);

    ParserLine NextLine() override;
    bool IncludeFile(const std::string& filename) override;
    void PopCurrentFile() override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] bool Eof() const override;
};
