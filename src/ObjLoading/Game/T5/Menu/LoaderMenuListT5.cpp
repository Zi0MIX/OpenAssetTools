#include "LoaderMenuListT5.h"

#include "Asset/IZoneAssetCreationState.h"
#include "MenuParserT5.h"
#include "Parsing/Impl/CommentRemovingStreamProxy.h"
#include "Parsing/Impl/DefinesStreamProxy.h"
#include "Parsing/Impl/IncludingStreamProxy.h"
#include "Parsing/Impl/ParserMultiInputStream.h"
#include "SearchPath/SearchPathMultiInputStream.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <sstream>
#include <unordered_map>
#include <vector>

using namespace T5;

namespace
{
    // The game fails to load larger menu list files (UI_LoadMenus_LoadObj) and lists with more menus (Menu_New)
    constexpr auto MAX_MENU_LIST_FILE_SIZE = 0x8000uz;
    constexpr auto MAX_MENUS_PER_LIST = 512uz;

    struct LoadedMenuFile
    {
        std::vector<XAssetInfo<menuDef_t>*> m_menus;

        // The number of menus the game parses from the file, including menus with the names of earlier ones
        size_t m_parsed_menu_count;

        // The global asset values the menus of the file started with
        menu::t5::MenuGlobalAssetValues m_global_values_before;

        // The global asset values the file sets for the menu files that follow it
        menu::t5::MenuGlobalAssetOverrides m_global_overrides;
    };

    class MenuZoneStateT5 final : public IZoneAssetCreationState
    {
    public:
        // Every menu file that was already loaded for this zone, by normalized file name
        std::unordered_map<std::string, LoadedMenuFile> m_loaded_files;

        // All menus of this zone by lower case name
        std::unordered_map<std::string, XAssetInfo<menuDef_t>*> m_menus_by_name;

        menu::t5::MenuLoadState m_load_state;
    };

    std::string NormalizeFileName(std::string fileName)
    {
        utils::MakeStringLowerCase(fileName);
        for (auto& c : fileName)
        {
            if (c == '\\')
                c = '/';
        }

        return fileName;
    }

    bool IsMenuListFile(const std::string& fileName)
    {
        return fileName.size() >= 4 && utils::StringEqualsIgnoreCase(std::string_view(fileName).substr(fileName.size() - 4), ".txt");
    }

    // Preprocesses a menu file like the engine's precompiler: comments, includes and defines
    class MenuFileStream final : public SearchPathMultiInputStream
    {
    public:
        MenuFileStream(std::istream& stream, const std::string& fileName, ISearchPath& searchPath)
            : SearchPathMultiInputStream(searchPath)
        {
            auto input = std::make_unique<ParserMultiInputStream>(stream, fileName, *this);
            input->SetRejectRecursiveIncludes(true);
            m_streams.emplace_back(std::move(input));
            m_streams.emplace_back(std::make_unique<CommentRemovingStreamProxy>(m_streams.back().get(), CommentSyntax::GAME_SCRIPT));
            auto including = std::make_unique<IncludingStreamProxy>(m_streams.back().get());
            including->SetGamePrecompilerSemantics(true);
            auto* includingPtr = including.get();
            m_streams.emplace_back(std::move(including));

            auto defines = std::make_unique<DefinesStreamProxy>(m_streams.back().get());
            defines->SetGamePrecompilerSemantics(true);
            defines->AddDefine(DefinesStreamProxy::Define("PC", "1"));

            // Includes in inactive conditional blocks (like "#ifndef PC") must not be resolved.
            // Neither are includes on a line that continues a macro definition or the parameters of a macro: the game reads the line as part of them,
            // which happens when the last line of an included file ends with "\\" and the next line of the including file is an include.
            // The conditional blocks of an included file end with it, so a line of the including file may make the blocks active again.
            auto* definesPtr = defines.get();
            includingPtr->SetConditionalBlockState(
                [definesPtr](const ParserLine& line)
                {
                    definesPtr->PrepareForLine(line);
                    return definesPtr->IsInActiveBlock() && !definesPtr->IsInDefine() && !definesPtr->IsInMacroUsage();
                });
            m_streams.emplace_back(std::move(defines));
        }

        [[nodiscard]] IParserLineStream& Get() const
        {
            return *m_streams.back();
        }

        std::unique_ptr<std::istream> OpenIncludedFile(const std::string& filename, const std::string& sourceFile) override
        {
            // Like the game's PC_ConvertPath, both slashes separate directories and repeated separators count as one
            std::string path;
            path.reserve(filename.size());
            for (const auto c : filename)
            {
                const auto isSeparator = c == '/' || c == '\\';
                if (isSeparator && !path.empty() && path.back() == '/')
                    continue;
                path += isSeparator ? '/' : c;
            }

            return SearchPathMultiInputStream::OpenIncludedFile(path, sourceFile);
        }

    private:
        std::vector<std::unique_ptr<IParserLineStream>> m_streams;
    };

    /**
     * \brief Reads the menu files a menu list (.txt) loads, like the engine does:
     * all strings inside of "loadMenu { ... }" blocks are menu files, everything else is ignored.
     * The engine silently stops reading at a malformed block, which is reported as an error here.
     */
    std::optional<std::vector<std::string>> ReadMenuListFile(std::istream& stream, const std::string& fileName)
    {
        const std::string rawText((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        if (rawText.size() >= MAX_MENU_LIST_FILE_SIZE)
        {
            con::error("{}: menu list files must be smaller than {} bytes, the game cannot load this one ({} bytes)",
                       fileName,
                       MAX_MENU_LIST_FILE_SIZE,
                       rawText.size());
            return std::nullopt;
        }

        // Like the game's Com_Compress, comments are removed before the tokens are read: quotes do not protect them
        // and a block comment does not separate the text around it
        if (rawText.find('\0') != std::string::npos)
        {
            con::error("{}: unexpected NUL character, the game stops reading the file there", fileName);
            return std::nullopt;
        }

        // An unclosed block comment hides the rest of the file. That is only an error when the game needs something from there.
        std::string text;
        text.reserve(rawText.size());
        auto unclosedBlockComment = false;
        for (auto pos = 0uz; pos < rawText.size();)
        {
            if (rawText[pos] == '/' && pos + 1 < rawText.size() && rawText[pos + 1] == '/')
            {
                pos = std::min(rawText.find('\n', pos), rawText.size());
                continue;
            }

            if (rawText[pos] == '/' && pos + 1 < rawText.size() && rawText[pos + 1] == '*')
            {
                const auto commentEnd = rawText.find("*/", pos + 2);
                if (commentEnd == std::string::npos)
                {
                    unclosedBlockComment = true;
                    break;
                }

                // Com_Compress keeps the newlines of a block comment, so the text around it is only joined on the same line
                text.append(static_cast<size_t>(std::count(
                                rawText.begin() + static_cast<std::ptrdiff_t>(pos), rawText.begin() + static_cast<std::ptrdiff_t>(commentEnd), '\n')),
                            '\n');
                pos = commentEnd + 2;
                continue;
            }

            text += rawText[pos++];
        }

        // Tokens are read one at a time like the game's Com_Parse, which never reads past the closing "}" of the list
        enum class TokenResult : uint8_t
        {
            TOKEN,
            END,
            ERROR
        };
        auto pos = 0uz;
        const auto readToken = [&](std::string& token)
        {
            while (pos < text.size() && static_cast<signed char>(text[pos]) <= ' ')
                pos++;

            if (pos >= text.size())
                return TokenResult::END;

            const auto c = text[pos];
            if (c == '"')
            {
                const auto end = text.find('"', pos + 1);
                if (end == std::string::npos)
                {
                    con::error("{}: missing closing quote", fileName);
                    return TokenResult::ERROR;
                }

                token = text.substr(pos + 1, end - pos - 1);
                pos = end + 1;
                return TokenResult::TOKEN;
            }

            if (c == '{' || c == '}')
            {
                token = std::string(1, c);
                pos++;
                return TokenResult::TOKEN;
            }

            const auto start = pos;
            while (pos < text.size() && static_cast<signed char>(text[pos]) > ' ' && text[pos] != '{' && text[pos] != '}' && text[pos] != '"')
                pos++;
            token = text.substr(start, pos - start);
            return TokenResult::TOKEN;
        };
        const auto reportUnexpectedEnd = [&](const char* expected)
        {
            if (unclosedBlockComment)
                con::error("{}: missing end of a block comment", fileName);
            else
                con::error("{}: {}", fileName, expected);
        };

        std::vector<std::string> menuFiles;
        std::string token;
        while (true)
        {
            auto result = readToken(token);
            if (result == TokenResult::ERROR)
                return std::nullopt;
            if (result == TokenResult::END)
                break;

            if (token == "}")
            {
                const auto rest = std::ranges::find_if(text.begin() + static_cast<std::ptrdiff_t>(pos),
                                                       text.end(),
                                                       [](const char rc)
                                                       {
                                                           return static_cast<signed char>(rc) > ' ';
                                                       });
                if (rest != text.end() || unclosedBlockComment)
                    con::warn("{}: ignoring everything after the closing '}}' like the game does", fileName);
                break;
            }

            if (!utils::StringEqualsIgnoreCase(token, "loadmenu"))
                continue;

            result = readToken(token);
            if (result == TokenResult::ERROR)
                return std::nullopt;
            if (result == TokenResult::END || token != "{")
            {
                if (result == TokenResult::END)
                    reportUnexpectedEnd("expected '{' after loadMenu");
                else
                    con::error("{}: expected '{{' after loadMenu", fileName);
                return std::nullopt;
            }

            while (true)
            {
                result = readToken(token);
                if (result == TokenResult::ERROR)
                    return std::nullopt;
                if (result == TokenResult::END)
                {
                    reportUnexpectedEnd("missing '}' at the end of a loadMenu block");
                    return std::nullopt;
                }
                if (token == "}")
                    break;

                menuFiles.emplace_back(token);
            }
        }

        return menuFiles;
    }

    class MenuListLoader final : public AssetCreator<AssetMenuList>
    {
    public:
        MenuListLoader(MemoryManager& memory, ISearchPath& searchPath)
            : m_memory(memory),
              m_search_path(searchPath)
        {
        }

        AssetCreationResult CreateAsset(const std::string& assetName, AssetCreationContext& context) override
        {
            const auto file = m_search_path.Open(assetName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto& zoneState = context.GetZoneAssetCreationState<MenuZoneStateT5>();

            // Global asset values only apply to the menu list that sets them
            zoneState.m_load_state.m_global_values = {};

            AssetRegistration<AssetMenuList> registration(assetName);
            std::vector<XAssetInfo<menuDef_t>*> menus;
            auto parsedMenuCount = 0uz;

            if (IsMenuListFile(assetName))
            {
                const auto menuFiles = ReadMenuListFile(*file.m_stream, assetName);
                if (!menuFiles)
                    return AssetCreationResult::Failure();

                for (const auto& menuFile : *menuFiles)
                {
                    if (!LoadMenuFile(menuFile, nullptr, context, zoneState, menus, parsedMenuCount))
                        return AssetCreationResult::Failure();
                }
            }
            else if (!LoadMenuFile(assetName, file.m_stream.get(), context, zoneState, menus, parsedMenuCount))
                return AssetCreationResult::Failure();

            // The game adds every menu it parses to the list, even one with the name of an earlier menu (Menu_New)
            if (parsedMenuCount > MAX_MENUS_PER_LIST)
            {
                con::error("Menu list \"{}\" has {} menus, the game supports at most {}", assetName, parsedMenuCount, MAX_MENUS_PER_LIST);
                return AssetCreationResult::Failure();
            }

            auto* menuList = m_memory.Alloc<MenuList>();
            menuList->name = m_memory.Dup(assetName.c_str());
            menuList->menuCount = static_cast<int>(menus.size());
            if (!menus.empty())
            {
                menuList->menus = m_memory.Alloc<menuDef_t*>(menus.size());
                for (auto i = 0uz; i < menus.size(); i++)
                {
                    menuList->menus[i] = menus[i]->Asset();
                    registration.AddDependency(menus[i]);
                }
            }

            registration.SetAsset(menuList);
            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        bool LoadMenuFile(const std::string& fileName,
                          std::istream* openStream,
                          AssetCreationContext& context,
                          MenuZoneStateT5& zoneState,
                          std::vector<XAssetInfo<menuDef_t>*>& menus,
                          size_t& parsedMenuCount) const
        {
            const auto normalizedFileName = NormalizeFileName(fileName);
            auto& loadState = zoneState.m_load_state;
            if (const auto existing = zoneState.m_loaded_files.find(normalizedFileName); existing != zoneState.m_loaded_files.end())
            {
                const auto& loadedFile = existing->second;
                con::debug("Already loaded menu file \"{}\", reusing its menus", fileName);

                // The engine would parse the file again, so its menus would start with the current global asset values.
                // Menu names are unique, so the menus cannot be compiled again. Only fade values differ, which is common in mods.
                if (!loadedFile.m_menus.empty() && loadedFile.m_global_values_before != loadState.m_global_values)
                {
                    con::debug("Menu file \"{}\" is loaded again after different assetGlobalDef values, its menus keep the values of the first load", fileName);
                }

                loadedFile.m_global_overrides.ApplyTo(loadState.m_global_values);
                parsedMenuCount += loadedFile.m_parsed_menu_count;
                for (auto* menu : loadedFile.m_menus)
                {
                    // A list references each menu only once
                    if (std::ranges::find(menus, menu) == menus.end())
                        menus.emplace_back(menu);
                }
                return true;
            }

            SearchPathOpenFile file;
            if (!openStream)
            {
                file = m_search_path.Open(fileName);
                if (!file.IsOpen())
                {
                    con::error("Could not open menu file \"{}\"", fileName);
                    return false;
                }

                openStream = file.m_stream.get();
            }

            const auto globalValuesBefore = loadState.m_global_values;
            loadState.m_file_overrides = {};

            MenuFileStream stream(*openStream, fileName, m_search_path);
            menu::t5::MenuParser parser(m_memory, context, loadState);

            std::vector<menu::t5::ParsedMenu> parsedMenus;
            if (!parser.ParseMenuFile(stream.Get(), fileName, parsedMenus))
            {
                con::error("Failed to read menu file \"{}\"", fileName);
                return false;
            }

            std::vector<XAssetInfo<menuDef_t>*> menusOfFile;
            auto itemCount = 0;
            for (auto& parsedMenu : parsedMenus)
            {
                auto* menu = parsedMenu.m_menu;
                itemCount += menu->itemCount;

                std::string menuName(menu->window.name);
                utils::MakeStringLowerCase(menuName);

                if (const auto existingMenu = zoneState.m_menus_by_name.find(menuName); existingMenu != zoneState.m_menus_by_name.end())
                {
                    con::warn("Menu \"{}\" of \"{}\" was already defined, using the first definition", menuName, fileName);

                    if (std::ranges::find(menusOfFile, existingMenu->second) == menusOfFile.end())
                        menusOfFile.emplace_back(existingMenu->second);
                    continue;
                }

                AssetRegistration<AssetMenu> menuRegistration(menuName, menu);
                for (auto* dependency : parsedMenu.m_dependencies)
                    menuRegistration.AddDependency(dependency);

                auto* menuInfo = context.AddAsset(std::move(menuRegistration));
                if (!menuInfo)
                    return false;

                zoneState.m_menus_by_name.emplace(std::move(menuName), menuInfo);
                menusOfFile.emplace_back(menuInfo);
            }

            con::info("Successfully read menu file \"{}\" ({} menus, {} items)", fileName, parsedMenus.size(), itemCount);

            // A list references each menu only once, but the file keeps all of its menus for other lists that load it
            for (auto* menu : menusOfFile)
            {
                if (std::ranges::find(menus, menu) == menus.end())
                    menus.emplace_back(menu);
            }
            parsedMenuCount += parsedMenus.size();
            zoneState.m_loaded_files.emplace(normalizedFileName,
                                             LoadedMenuFile{
                                                 .m_menus = std::move(menusOfFile),
                                                 .m_parsed_menu_count = parsedMenus.size(),
                                                 .m_global_values_before = globalValuesBefore,
                                                 .m_global_overrides = loadState.m_file_overrides,
                                             });
            return true;
        }

        MemoryManager& m_memory;
        ISearchPath& m_search_path;
    };
} // namespace

namespace menu
{
    std::unique_ptr<AssetCreator<AssetMenuList>> CreateMenuListLoaderT5(MemoryManager& memory, ISearchPath& searchPath)
    {
        return std::make_unique<MenuListLoader>(memory, searchPath);
    }
} // namespace menu
