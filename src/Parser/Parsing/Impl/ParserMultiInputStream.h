#pragma once

#include "Parsing/IParserLineStream.h"

#include <deque>
#include <functional>
#include <istream>
#include <memory>

class IInclusionCallback
{
public:
    virtual ~IInclusionCallback() = default;

    virtual std::unique_ptr<std::istream> OpenIncludedFile(const std::string& filename, const std::string& sourceFile) = 0;
};

class ParserMultiInputStream final : public IParserLineStream
{
public:
    ParserMultiInputStream(std::unique_ptr<std::istream> stream, std::string fileName, IInclusionCallback& includeCallback);
    ParserMultiInputStream(std::istream& stream, std::string fileName, IInclusionCallback& includeCallback);

    /**
     * \brief Makes including a file that is already being read an error, like in the precompiler of the games.
     * Without it, a recursive include is only stopped by "#pragma once".
     */
    void SetRejectRecursiveIncludes(bool value);

    ParserLine NextLine() override;
    bool IncludeFile(const std::string& filename) override;
    void PopCurrentFile() override;
    [[nodiscard]] bool IsOpen() const override;
    [[nodiscard]] bool Eof() const override;

private:
    class FileInfo
    {
    public:
        std::unique_ptr<std::istream> m_owned_stream;
        std::istream& m_stream;
        std::shared_ptr<std::string> m_file_path;
        int m_line_number;
        int m_last_line_number;

        FileInfo(std::unique_ptr<std::istream> stream, std::string filePath);
        FileInfo(std::istream& stream, std::string filePath);
    };

    IInclusionCallback& m_include_callback;
    std::deque<FileInfo> m_files;
    bool m_reject_recursive_includes;
};
