#include "LoaderMenuListT5.h"

#include "Game/T5/Menu/MenuConversionZoneStateT5.h"
#include "Game/T5/Menu/MenuParserT5.h"
#include "Game/T5/Menu/MenuPrecompilerT5.h"
#include "Game/T5/Menu/MenuScriptT5.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <format>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace T5;

namespace
{
    // The game fails to load larger menu list files (UI_LoadMenus_LoadObj) and lists with more menus (Menu_New)
    constexpr auto MAX_MENU_LIST_FILE_SIZE = 0x8000uz;
    constexpr auto MAX_MENUS_PER_LIST = 512uz;

    // The game copies the path of a menu file into a buffer of 64 characters before it opens it (LoadScriptFile)
    constexpr auto MAX_MENU_FILE_PATH_LENGTH = 63uz;

    std::string NormalizeFileName(std::string fileName)
    {
        utils::MakeStringLowerCase(fileName);
        std::ranges::replace(fileName, '\\', '/');
        return fileName;
    }

    // Like the Mod Tools linker: a menufile entry is a menu file when it ends with ".menu", anything else is a menu list.
    // Mods list .inc files as menufile entries, which the linker reads as menu lists that load nothing.
    bool IsMenuListFile(const std::string& fileName)
    {
        constexpr std::string_view menuFileExtension = ".menu";
        return fileName.size() < menuFileExtension.size()
               || !utils::StringEqualsIgnoreCase(std::string_view(fileName).substr(fileName.size() - menuFileExtension.size()), menuFileExtension);
    }

    std::string ReadAll(std::istream& stream)
    {
        return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    }

    /**
     * \brief Reads the menu files a menu list (.txt) loads, like the game does (UI_LoadMenus_LoadObj):
     * all strings inside of "loadMenu { ... }" blocks are menu files, everything else is ignored.
     * The game silently stops reading at a malformed block, which is reported as an error here.
     */
    std::optional<std::vector<std::string>> ReadMenuListFile(std::istream& stream, const std::string& fileName)
    {
        const auto rawText = ReadAll(stream);
        if (rawText.size() >= MAX_MENU_LIST_FILE_SIZE)
        {
            con::error("{}: menu list files must be smaller than {} bytes, the game cannot load this one ({} bytes)",
                       fileName,
                       MAX_MENU_LIST_FILE_SIZE,
                       rawText.size());
            return std::nullopt;
        }

        if (rawText.find('\0') != std::string::npos)
        {
            con::error("{}: unexpected NUL character, the game stops reading the file there", fileName);
            return std::nullopt;
        }

        // Like the game's Com_Compress, comments are removed before the tokens are read.
        // An unclosed block comment hides the rest of the file, which is only an error when the game needs something from there.
        auto unclosedBlockComment = false;
        const auto text = menu::t5::RemoveComments(rawText, unclosedBlockComment);

        // Tokens are read one at a time like the game's Com_ParseExt in its default space delimited mode
        auto pos = 0uz;
        auto reachedEnd = false;
        auto unterminatedString = false;
        const auto readToken = [&]
        {
            // The game keeps at most this many characters of a token and drops the rest
            constexpr auto MAX_TOKEN_CHARS = 1023uz;

            std::string token;
            const auto append = [&token](const char c)
            {
                if (token.size() < MAX_TOKEN_CHARS)
                    token += c;
            };

            while (true)
            {
                while (pos < text.size() && static_cast<signed char>(text[pos]) <= ' ')
                    pos++;

                if (text.compare(pos, 2, "//") == 0)
                {
                    while (pos < text.size() && text[pos] != '\n')
                        pos++;
                    continue;
                }

                if (text.compare(pos, 2, "/*") == 0)
                {
                    const auto end = text.find("*/", pos);
                    pos = end == std::string::npos ? text.size() : end + 2;
                    continue;
                }

                break;
            }

            reachedEnd = pos >= text.size();
            if (reachedEnd)
                return token;

            // Bytes from 0x80 count as white space above, so the game's 0xFF hash strings never start here
            const auto c = text[pos++];
            if (c == '"')
            {
                // Only \" and \\ are escapes. At the end of the file the game steps past the terminating NUL
                // and continues with whatever its buffer holds from earlier files, so that is an error.
                auto closed = false;
                while (pos < text.size())
                {
                    auto sc = text[pos++];
                    if (sc == '\\' && pos < text.size() && (text[pos] == '"' || text[pos] == '\\'))
                        sc = text[pos++];
                    else if (sc == '"')
                    {
                        closed = true;
                        break;
                    }

                    append(sc);
                }

                // An empty token ends the list before the game reads any further
                if (!closed && !token.empty())
                {
                    con::error("{}: missing closing quote at the end of the file, the game continues reading past the end of the file there", fileName);
                    unterminatedString = true;
                }
            }
            else
            {
                // Without quotes everything up to the next white space is one token, including braces and quotes
                append(c);
                while (pos < text.size() && static_cast<signed char>(text[pos]) > ' ')
                    append(text[pos++]);
            }

            return token;
        };
        const auto hasMoreText = [&]
        {
            return unclosedBlockComment
                   || std::ranges::any_of(text.begin() + static_cast<std::ptrdiff_t>(pos),
                                          text.end(),
                                          [](const char rc)
                                          {
                                              return static_cast<signed char>(rc) > ' ';
                                          });
        };
        const auto reportUnexpectedEnd = [&](const char* expected)
        {
            if (unclosedBlockComment)
                con::error("{}: missing end of a block comment", fileName);
            else
                con::error("{}: {}", fileName, expected);
        };

        std::vector<std::string> menuFiles;
        while (true)
        {
            // Like UI_LoadMenus_LoadObj: the list ends at the end of the file, at an empty string and at a token starting with "}"
            auto token = readToken();
            if (unterminatedString)
                return std::nullopt;

            if (token.empty())
            {
                if (!reachedEnd && hasMoreText())
                    con::warn("{}: ignoring everything after an empty string like the game does", fileName);
                break;
            }

            if (token[0] == '}')
            {
                if (token.size() > 1 || hasMoreText())
                    con::warn("{}: ignoring everything after the closing '}}' like the game does", fileName);
                break;
            }

            if (!utils::StringEqualsIgnoreCase(token, "loadmenu"))
                continue;

            // Like Load_Menu, which only checks the first character of the token after loadMenu
            token = readToken();
            if (unterminatedString)
                return std::nullopt;

            if (token.empty() || token[0] != '{')
            {
                if (reachedEnd)
                    reportUnexpectedEnd("expected '{' after loadMenu");
                else
                    con::error("{}: expected '{{' after loadMenu, the game stops reading the menu list here", fileName);
                return std::nullopt;
            }

            while (true)
            {
                token = readToken();
                if (unterminatedString)
                    return std::nullopt;

                if (utils::StringEqualsIgnoreCase(token, "}"))
                    break;

                if (token.empty())
                {
                    if (reachedEnd)
                        reportUnexpectedEnd("missing '}' at the end of a loadMenu block");
                    else
                        con::error("{}: empty string in a loadMenu block, the game stops reading the menu list here", fileName);
                    return std::nullopt;
                }

                menuFiles.emplace_back(std::move(token));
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
            // The game opens menu lists and menu files through its file system like the files they load
            const auto openPath = menu::t5::SanitizeFileName(assetName);
            if (!openPath)
                return AssetCreationResult::NoAction();

            const auto file = m_search_path.Open(*openPath);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto& conversionState = context.GetZoneAssetCreationState<MenuConversionZoneState>();

            // Global asset values only apply to the menu list that sets them
            conversionState.m_load_state.m_global_values = {};

            AssetRegistration<AssetMenuList> registration(assetName);
            std::vector<XAssetInfo<menuDef_t>*> menus;

            if (IsMenuListFile(assetName))
            {
                const auto menuFiles = ReadMenuListFile(*file.m_stream, assetName);
                if (!menuFiles)
                    return AssetCreationResult::Failure();

                con::info("Successfully read menu file \"{}\" ({} loads, 0 menus, 0 items)", assetName, menuFiles->size());
                for (const auto& menuFile : *menuFiles)
                {
                    if (!LoadMenuFile(menuFile, nullptr, context, conversionState, menus))
                        return AssetCreationResult::Failure();
                }
            }
            else if (!LoadMenuFile(assetName, file.m_stream.get(), context, conversionState, menus))
                return AssetCreationResult::Failure();

            // The game adds every menu it parses to the list, even one with the name of an earlier menu (Menu_New)
            if (menus.size() > MAX_MENUS_PER_LIST)
            {
                con::error("Menu list \"{}\" has {} menus, the game supports at most {}", assetName, menus.size(), MAX_MENUS_PER_LIST);
                return AssetCreationResult::Failure();
            }

            auto* menuListAsset = m_memory.Alloc<MenuList>();
            menuListAsset->name = m_memory.Dup(assetName.c_str());
            registration.SetAsset(menuListAsset);

            CreateMenuListAsset(*menuListAsset, menus, registration);

            return AssetCreationResult::Success(context.AddAsset(std::move(registration)));
        }

    private:
        bool LoadMenuFile(const std::string& menuFilePath,
                          std::istream* openStream,
                          AssetCreationContext& context,
                          MenuConversionZoneState& conversionState,
                          std::vector<XAssetInfo<menuDef_t>*>& menus) const
        {
            if (menuFilePath.size() > MAX_MENU_FILE_PATH_LENGTH)
            {
                con::error("The path of menu file \"{}\" is longer than the {} characters the game supports", menuFilePath, MAX_MENU_FILE_PATH_LENGTH);
                return false;
            }

            auto& loadState = conversionState.m_load_state;
            const auto normalizedFileName = NormalizeFileName(menuFilePath);
            if (const auto alreadyLoadedMenuFile = conversionState.m_menus_by_filename.find(normalizedFileName);
                alreadyLoadedMenuFile != conversionState.m_menus_by_filename.end())
            {
                const auto& loadedFile = alreadyLoadedMenuFile->second;
                con::debug("Already loaded \"{}\", skipping", menuFilePath);

                // Like the Mod Tools linker, which reads each file once: the list references the menus of the first load again,
                // also when the global asset values changed in between, which only affects fade values
                if (!loadedFile.m_menus.empty() && loadedFile.m_global_values_before != loadState.m_global_values)
                {
                    con::debug("Menu file \"{}\" is loaded again after different assetGlobalDef values, its menus keep the values of the first load",
                               menuFilePath);
                }

                loadedFile.m_global_overrides.ApplyTo(loadState.m_global_values);
                menus.insert(menus.end(), loadedFile.m_menus.begin(), loadedFile.m_menus.end());
                return true;
            }

            SearchPathOpenFile file;
            if (!openStream)
            {
                // The name goes through the game's file system like every file the game opens
                const auto openPath = menu::t5::SanitizeFileName(menuFilePath);
                if (openPath)
                    file = m_search_path.Open(*openPath);

                if (!file.IsOpen())
                {
                    con::error("Could not open menu file \"{}\"", menuFilePath);
                    return false;
                }

                openStream = file.m_stream.get();
            }

            const auto globalValuesBefore = loadState.m_global_values;
            loadState.m_file_overrides = {};

            std::vector<menu::t5::ParsedMenu> parsedMenus;
            if (!ParseMenuFile(*openStream, menuFilePath, context, loadState, parsedMenus))
            {
                con::error("Could not read menu file \"{}\"", menuFilePath);
                return false;
            }

            std::vector<XAssetInfo<menuDef_t>*> allMenusOfFile;
            if (!ProcessParsedResults(menuFilePath, context, parsedMenus, conversionState, allMenusOfFile))
                return false;

            menus.insert(menus.end(), allMenusOfFile.begin(), allMenusOfFile.end());

            // Register this file with all of its menus, other lists that load it reuse them
            conversionState.AddLoadedFile(normalizedFileName,
                                          LoadedMenuFile{
                                              .m_menus = std::move(allMenusOfFile),
                                              .m_global_values_before = globalValuesBefore,
                                              .m_global_overrides = loadState.m_file_overrides,
                                          });
            return true;
        }

        static bool ProcessParsedResults(const std::string& fileName,
                                         AssetCreationContext& context,
                                         std::vector<menu::t5::ParsedMenu>& parsedMenus,
                                         MenuConversionZoneState& conversionState,
                                         std::vector<XAssetInfo<menuDef_t>*>& allMenusOfFile)
        {
            auto totalItemCount = 0;
            for (const auto& parsedMenu : parsedMenus)
                totalItemCount += parsedMenu.m_menu->itemCount;

            con::info("Successfully read menu file \"{}\" (0 loads, {} menus, {} items)", fileName, parsedMenus.size(), totalItemCount);

            for (auto& parsedMenu : parsedMenus)
            {
                auto* menu = parsedMenu.m_menu;
                std::string menuName(menu->window.name);
                utils::MakeStringLowerCase(menuName);

                // The game adds every menu it parses to the list (Menu_New) and finds menus by name, so the first one of a name is used.
                // The list keeps an entry for each definition, like the game's own ui_mp has a menu_lb_filter for each leaderboard.
                // The Mod Tools linker fails with "duplicate menu name" here unless the same file defines it again in the same way.
                if (const auto existingMenu = conversionState.m_menus_by_name.find(menuName); existingMenu != conversionState.m_menus_by_name.end())
                {
                    con::warn("Menu \"{}\" of \"{}\" was already defined, using the first definition", menuName, fileName);
                    allMenusOfFile.emplace_back(existingMenu->second);
                    continue;
                }

                AssetRegistration<AssetMenu> menuRegistration(menuName, menu);
                for (auto* dependency : parsedMenu.m_dependencies)
                    menuRegistration.AddDependency(dependency);

                auto* menuAssetInfo = context.AddAsset(std::move(menuRegistration));
                if (!menuAssetInfo)
                    return false;

                conversionState.m_menus_by_name.emplace(std::move(menuName), menuAssetInfo);
                allMenusOfFile.emplace_back(menuAssetInfo);
            }

            return true;
        }

        void CreateMenuListAsset(MenuList& menuList, const std::vector<XAssetInfo<menuDef_t>*>& menus, AssetRegistration<AssetMenuList>& registration) const
        {
            menuList.menuCount = static_cast<int>(menus.size());

            if (menuList.menuCount > 0)
            {
                menuList.menus = m_memory.Alloc<menuDef_t*>(menus.size());
                for (auto i = 0uz; i < menus.size(); i++)
                {
                    menuList.menus[i] = menus[i]->Asset();
                    registration.AddDependency(menus[i]);
                }
            }
            else
                menuList.menus = nullptr;
        }

        bool ParseMenuFile(std::istream& stream,
                           const std::string& menuFileName,
                           AssetCreationContext& context,
                           menu::t5::MenuLoadState& loadState,
                           std::vector<menu::t5::ParsedMenu>& parsedMenus) const
        {
            // Included files are looked up from the root of the search path like the game's file system does
            menu::t5::MenuPrecompiler precompiler(menuFileName,
                                                  ReadAll(stream),
                                                  [this](const std::string& path) -> std::optional<std::string>
                                                  {
                                                      const auto includedFile = m_search_path.Open(path);
                                                      if (!includedFile.IsOpen())
                                                          return std::nullopt;

                                                      return ReadAll(*includedFile.m_stream);
                                                  });

            // The game defines "PC" without a value for menus (UI_ParseMenuInternal)
            precompiler.AddDefine("PC");

            menu::t5::MenuParser parser(m_memory, context, loadState);
            return parser.ParseMenuFile(precompiler, parsedMenus);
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
