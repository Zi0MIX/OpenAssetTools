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

    std::string NormalizeFileName(std::string fileName)
    {
        utils::MakeStringLowerCase(fileName);
        std::ranges::replace(fileName, '\\', '/');
        return fileName;
    }

    bool IsMenuListFile(const std::string& fileName)
    {
        return fileName.size() >= 4 && utils::StringEqualsIgnoreCase(std::string_view(fileName).substr(fileName.size() - 4), ".txt");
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

        // Tokens are read one at a time like the game's Com_ParseExt in its default space delimited mode,
        // which never reads past the end of the list
        auto pos = 0uz;
        auto reachedEnd = false;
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

            const auto c = text[pos++];
            if (c == '"')
            {
                // A string ends at the closing quote or the end of the file. Only \" and \\ are escapes.
                while (pos < text.size())
                {
                    auto sc = text[pos++];
                    if (sc == '\\' && pos < text.size() && (text[pos] == '"' || text[pos] == '\\'))
                        sc = text[pos++];
                    else if (sc == '"')
                        break;

                    append(sc);
                }
            }
            else if (c == '\xFF')
            {
                while (pos < text.size())
                {
                    const auto hc = text[pos++];
                    if (hc == '\xFF')
                        break;

                    append(hc);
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
            const auto file = m_search_path.Open(assetName);
            if (!file.IsOpen())
                return AssetCreationResult::NoAction();

            auto& conversionState = context.GetZoneAssetCreationState<MenuConversionZoneState>();

            // Global asset values only apply to the menu list that sets them
            conversionState.m_load_state.m_global_values = {};

            AssetRegistration<AssetMenuList> registration(assetName);
            std::vector<XAssetInfo<menuDef_t>*> menus;
            auto parsedMenuCount = 0uz;

            if (IsMenuListFile(assetName))
            {
                const auto menuFiles = ReadMenuListFile(*file.m_stream, assetName);
                if (!menuFiles)
                    return AssetCreationResult::Failure();

                con::info("Successfully read menu file \"{}\" ({} loads, 0 menus, 0 items)", assetName, menuFiles->size());
                for (const auto& menuFile : *menuFiles)
                {
                    if (!LoadMenuFile(menuFile, nullptr, context, conversionState, menus, parsedMenuCount))
                        return AssetCreationResult::Failure();
                }
            }
            else if (!LoadMenuFile(assetName, file.m_stream.get(), context, conversionState, menus, parsedMenuCount))
                return AssetCreationResult::Failure();

            // The game adds every menu it parses to the list, even one with the name of an earlier menu (Menu_New)
            if (parsedMenuCount > MAX_MENUS_PER_LIST)
            {
                con::error("Menu list \"{}\" has {} menus, the game supports at most {}", assetName, parsedMenuCount, MAX_MENUS_PER_LIST);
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
                          std::vector<XAssetInfo<menuDef_t>*>& menus,
                          size_t& parsedMenuCount) const
        {
            auto& loadState = conversionState.m_load_state;
            const auto normalizedFileName = NormalizeFileName(menuFilePath);
            if (const auto alreadyLoadedMenuFile = conversionState.m_menus_by_filename.find(normalizedFileName);
                alreadyLoadedMenuFile != conversionState.m_menus_by_filename.end())
            {
                const auto& loadedFile = alreadyLoadedMenuFile->second;
                con::debug("Already loaded \"{}\", skipping", menuFilePath);

                // The game would parse the file again, so its menus would start with the current global asset values.
                // Menu names are unique, so the menus cannot be compiled again. Only fade values differ, which is common in mods.
                if (!loadedFile.m_menus.empty() && loadedFile.m_global_values_before != loadState.m_global_values)
                {
                    con::debug("Menu file \"{}\" is loaded again after different assetGlobalDef values, its menus keep the values of the first load",
                               menuFilePath);
                }

                loadedFile.m_global_overrides.ApplyTo(loadState.m_global_values);
                parsedMenuCount += loadedFile.m_parsed_menu_count;
                AddMenus(menus, loadedFile.m_menus);
                return true;
            }

            SearchPathOpenFile file;
            if (!openStream)
            {
                // The game's file system accepts either slash
                std::string openPath(menuFilePath);
                std::ranges::replace(openPath, '\\', '/');
                file = m_search_path.Open(openPath);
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

            AddMenus(menus, allMenusOfFile);
            parsedMenuCount += parsedMenus.size();

            // Register this file with all of its menus, other lists that load it reuse them
            conversionState.AddLoadedFile(normalizedFileName,
                                          LoadedMenuFile{
                                              .m_menus = std::move(allMenusOfFile),
                                              .m_parsed_menu_count = parsedMenus.size(),
                                              .m_global_values_before = globalValuesBefore,
                                              .m_global_overrides = loadState.m_file_overrides,
                                          });
            return true;
        }

        static void AddMenus(std::vector<XAssetInfo<menuDef_t>*>& menus, const std::vector<XAssetInfo<menuDef_t>*>& menusToAdd)
        {
            // A list references each menu only once
            for (auto* menu : menusToAdd)
            {
                if (std::ranges::find(menus, menu) == menus.end())
                    menus.emplace_back(menu);
            }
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

                // The game keeps the first menu of a name. The file still references it.
                if (const auto existingMenu = conversionState.m_menus_by_name.find(menuName); existingMenu != conversionState.m_menus_by_name.end())
                {
                    con::warn("Menu \"{}\" of \"{}\" was already defined, using the first definition", menuName, fileName);
                    if (std::ranges::find(allMenusOfFile, existingMenu->second) == allMenusOfFile.end())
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
