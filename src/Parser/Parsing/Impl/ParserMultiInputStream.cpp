#include "ParserMultiInputStream.h"

#include "Parsing/ParsingException.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <format>
#include <sstream>

ParserMultiInputStream::FileInfo::FileInfo(std::unique_ptr<std::istream> stream, std::string filePath)
    : m_owned_stream(std::move(stream)),
      m_stream(*m_owned_stream),
      m_file_path(std::make_shared<std::string>(std::move(filePath))),
      m_line_number(1),
      m_last_line_number(1)
{
}

ParserMultiInputStream::FileInfo::FileInfo(std::istream& stream, std::string filePath)
    : m_stream(stream),
      m_file_path(std::make_shared<std::string>(std::move(filePath))),
      m_line_number(1),
      m_last_line_number(1)
{
}

ParserMultiInputStream::ParserMultiInputStream(std::unique_ptr<std::istream> stream, std::string fileName, IInclusionCallback& includeCallback)
    : m_include_callback(includeCallback),
      m_reject_recursive_includes(false)
{
    m_files.emplace_back(std::move(stream), std::move(fileName));
}

ParserMultiInputStream::ParserMultiInputStream(std::istream& stream, std::string fileName, IInclusionCallback& includeCallback)
    : m_include_callback(includeCallback),
      m_reject_recursive_includes(false)
{
    m_files.emplace_back(stream, std::move(fileName));
}

void ParserMultiInputStream::SetRejectRecursiveIncludes(const bool value)
{
    m_reject_recursive_includes = value;
}

ParserLine ParserMultiInputStream::NextLine()
{
    std::ostringstream str;
    auto hasLength = false;

    if (m_files.empty())
        return ParserLine();

    while (!m_files.empty())
    {
        auto& fileInfo = m_files.back();

        auto c = fileInfo.m_stream.get();
        while (c != EOF)
        {
            switch (c)
            {
            case '\r':
                c = fileInfo.m_stream.get();
                if (c == '\n')
                {
                    fileInfo.m_last_line_number = fileInfo.m_line_number;
                    return ParserLine(fileInfo.m_file_path, fileInfo.m_line_number++, str.str());
                }
                str << '\r';
                hasLength = true;
                continue;

            case '\n':
                fileInfo.m_last_line_number = fileInfo.m_line_number;
                return ParserLine(fileInfo.m_file_path, fileInfo.m_line_number++, str.str());

            default:
                str << static_cast<char>(c);
                hasLength = true;
                break;
            }

            c = fileInfo.m_stream.get();
        }

        if (hasLength)
        {
            fileInfo.m_last_line_number = fileInfo.m_line_number;
            return ParserLine(fileInfo.m_file_path, fileInfo.m_line_number, str.str());
        }
        m_files.pop_back();
    }

    return ParserLine();
}

namespace
{
    // Like the games' PC_ConvertPath: both slashes separate directories and repeated separators count as one
    std::string NormalizeIncludePath(const std::string& path)
    {
        std::string normalized;
        normalized.reserve(path.size());
        for (const auto c : path)
        {
            const auto isSeparator = c == '/' || c == '\\';
            if (isSeparator && !normalized.empty() && normalized.back() == '/')
                continue;
            normalized += isSeparator ? '/' : c;
        }

        utils::MakeStringLowerCase(normalized);
        return normalized;
    }
} // namespace

bool ParserMultiInputStream::IncludeFile(const std::string& filename)
{
    // Like the game's PC_PushScript, a file that is already on the include stack cannot be included again
    const auto normalizedFilename = NormalizeIncludePath(filename);
    const auto recursion = std::ranges::find_if(m_files,
                                                [&normalizedFilename](const FileInfo& fileInfo)
                                                {
                                                    return NormalizeIncludePath(*fileInfo.m_file_path) == normalizedFilename;
                                                });
    if (m_reject_recursive_includes && recursion != m_files.end())
    {
        std::ostringstream chain;
        for (auto it = recursion; it != m_files.end(); ++it)
            chain << *it->m_file_path << " -> ";
        chain << filename;

        const auto& currentFile = m_files.back();
        throw ParsingException(TokenPos(*currentFile.m_file_path, currentFile.m_last_line_number, 1),
                               std::format("\"{}\" is recursively included ({})", filename, chain.str()));
    }

    auto newFile = m_include_callback.OpenIncludedFile(filename, m_files.empty() ? "" : *m_files.back().m_file_path);
    if (!newFile)
        return false;

    m_files.emplace_back(std::move(newFile), filename);
    return true;
}

void ParserMultiInputStream::PopCurrentFile()
{
    if (!m_files.empty())
        m_files.pop_back();
}

bool ParserMultiInputStream::IsOpen() const
{
    return !m_files.empty();
}

bool ParserMultiInputStream::Eof() const
{
    return m_files.empty();
}
