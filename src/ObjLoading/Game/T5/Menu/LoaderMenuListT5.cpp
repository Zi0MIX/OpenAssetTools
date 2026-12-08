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

#include <format>
#include <sstream>
#include <unordered_map>
#include <vector>

using namespace T5;

namespace
{
    class MenuZoneStateT5 final : public IZoneAssetCreationState
    {
    public:
        // Menus of every menu file that was already loaded for this zone, by normalized file name
        std::unordered_map<std::string, std::vector<XAssetInfo<menuDef_t>*>> m_menus_by_file;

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
            m_streams.emplace_back(std::make_unique<ParserMultiInputStream>(stream, fileName, *this));
            m_streams.emplace_back(std::make_unique<CommentRemovingStreamProxy>(m_streams.back().get()));
            auto including = std::make_unique<IncludingStreamProxy>(m_streams.back().get());
            auto* includingPtr = including.get();
            m_streams.emplace_back(std::move(including));

            auto defines = std::make_unique<DefinesStreamProxy>(m_streams.back().get());
            defines->AddDefine(DefinesStreamProxy::Define("PC", "1"));

            // Includes in inactive conditional blocks (like "#ifndef PC") must not be resolved
            const auto* definesPtr = defines.get();
            includingPtr->SetConditionalBlockState(
                [definesPtr]
                {
                    return definesPtr->IsInActiveBlock();
                });
            m_streams.emplace_back(std::move(defines));
        }

        [[nodiscard]] IParserLineStream& Get() const
        {
            return *m_streams.back();
        }

    private:
        std::vector<std::unique_ptr<IParserLineStream>> m_streams;
    };

    /**
     * \brief Reads the menu files a menu list (.txt) loads, like the engine does:
     * all strings inside of "loadMenu { ... }" blocks are menu files, everything else is ignored.
     */
    std::vector<std::string> ReadMenuListFile(std::istream& stream)
    {
        const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());

        std::vector<std::string> tokens;
        auto pos = 0uz;
        while (pos < text.size())
        {
            const auto c = text[pos];
            if (static_cast<signed char>(c) <= ' ')
            {
                pos++;
                continue;
            }

            if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '/')
            {
                while (pos < text.size() && text[pos] != '\n')
                    pos++;
                continue;
            }

            if (c == '/' && pos + 1 < text.size() && text[pos + 1] == '*')
            {
                pos += 2;
                while (pos + 1 < text.size() && (text[pos] != '*' || text[pos + 1] != '/'))
                    pos++;
                pos += 2;
                continue;
            }

            if (c == '"')
            {
                const auto end = text.find('"', pos + 1);
                tokens.emplace_back(text.substr(pos + 1, end == std::string::npos ? std::string::npos : end - pos - 1));
                pos = end == std::string::npos ? text.size() : end + 1;
                continue;
            }

            if (c == '{' || c == '}')
            {
                tokens.emplace_back(1, c);
                pos++;
                continue;
            }

            const auto start = pos;
            while (pos < text.size() && static_cast<signed char>(text[pos]) > ' ' && text[pos] != '{' && text[pos] != '}' && text[pos] != '"')
                pos++;
            tokens.emplace_back(text.substr(start, pos - start));
        }

        std::vector<std::string> menuFiles;
        for (auto i = 0uz; i < tokens.size(); i++)
        {
            if (tokens[i] == "}")
                break;

            if (!utils::StringEqualsIgnoreCase(tokens[i], "loadmenu"))
                continue;

            if (++i >= tokens.size() || tokens[i] != "{")
                break;

            for (i++; i < tokens.size() && tokens[i] != "}"; i++)
                menuFiles.emplace_back(tokens[i]);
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
            zoneState.m_load_state.m_fade_clamp = 0.0f;
            zoneState.m_load_state.m_fade_cycle = 0;
            zoneState.m_load_state.m_fade_amount = 0.0f;
            zoneState.m_load_state.m_fade_in_amount = 0.0f;

            AssetRegistration<AssetMenuList> registration(assetName);
            std::vector<XAssetInfo<menuDef_t>*> menus;

            if (IsMenuListFile(assetName))
            {
                const auto menuFiles = ReadMenuListFile(*file.m_stream);
                for (const auto& menuFile : menuFiles)
                {
                    if (!LoadMenuFile(menuFile, nullptr, context, zoneState, menus))
                        return AssetCreationResult::Failure();
                }
            }
            else if (!LoadMenuFile(assetName, file.m_stream.get(), context, zoneState, menus))
                return AssetCreationResult::Failure();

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
                          std::vector<XAssetInfo<menuDef_t>*>& menus) const
        {
            const auto normalizedFileName = NormalizeFileName(fileName);
            if (const auto existing = zoneState.m_menus_by_file.find(normalizedFileName); existing != zoneState.m_menus_by_file.end())
            {
                con::debug("Already loaded menu file \"{}\", reusing its menus", fileName);
                menus.insert(menus.end(), existing->second.begin(), existing->second.end());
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

            MenuFileStream stream(*openStream, fileName, m_search_path);
            menu::t5::MenuParser parser(m_memory, context, zoneState.m_load_state);

            std::vector<menu::t5::ParsedMenu> parsedMenus;
            if (!parser.ParseMenuFile(stream.Get(), parsedMenus))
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

            menus.insert(menus.end(), menusOfFile.begin(), menusOfFile.end());
            zoneState.m_menus_by_file.emplace(normalizedFileName, std::move(menusOfFile));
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
