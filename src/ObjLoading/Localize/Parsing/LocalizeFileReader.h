#pragma once

#include "Game/GameLanguage.h"
#include "ILocalizeFileDuplicationChecker.h"
#include "Localize/CommonLocalizeEntry.h"
#include "Parsing/IParserLineStream.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

class LocalizeFileReader
{
    std::string m_file_name;
    IParserLineStream* m_stream;
    std::vector<std::unique_ptr<IParserLineStream>> m_open_streams;
    GameLanguage m_language;
    ILocalizeFileDuplicationChecker& m_duplication_checker;
    std::string m_key_prefix;

    bool OpenBaseStream(std::istream& stream);
    void SetupStreamProxies();

public:
    LocalizeFileReader(std::istream& stream, std::string fileName, GameLanguage language, ILocalizeFileDuplicationChecker& duplicationChecker);

    /**
     * \brief Sets a prefix that is prepended to the key of every entry, like the original linkers prepend the name of the file.
     */
    void SetKeyPrefix(std::string keyPrefix);

    bool ReadLocalizeFile(std::vector<CommonLocalizeEntry>& entries);
};
