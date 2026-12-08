#include "Game/T5/Menu/LoaderMenuListT5.h"

#include "Game/T5/GameT5.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <string>

using namespace T5;
using namespace std::literals;

namespace
{
    constexpr auto DVAR_BOOL_OPERATOR = 31;

    class MenuTestContext
    {
    public:
        MenuTestContext()
            : m_zone("MockZone", 0, GameId::T5, GamePlatform::PC),
              m_creators(m_zone),
              m_context(m_zone, &m_creators, &m_ignored_assets),
              m_loader(menu::CreateMenuListLoaderT5(m_memory, m_search_path))
        {
        }

        XAssetInfo<MenuList>* Load(const std::string& assetName)
        {
            const auto result = m_loader->CreateAsset(assetName, m_context);
            if (!result.HasBeenSuccessful())
                return nullptr;

            return static_cast<XAssetInfo<MenuList>*>(result.GetAssetInfo());
        }

        MockSearchPath m_search_path;
        Zone m_zone;
        MemoryManager m_memory;
        AssetCreatorCollection m_creators;
        IgnoredAssetLookup m_ignored_assets;
        AssetCreationContext m_context;
        std::unique_ptr<AssetCreator<AssetMenuList>> m_loader;
    };

    const GenericEventScript* GetScript(const GenericEventHandler* handler, const unsigned index)
    {
        const auto* script = handler ? handler->eventScript : nullptr;
        for (auto i = 0u; script && i < index; i++)
            script = script->next;

        return script;
    }

    TEST_CASE("LoaderMenuListT5: Can load menu list with preprocessed menu file", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/test.txt",
                                       "{\n"
                                       "    loadMenu { \"ui/test.menu\" }\n"
                                       "}\n");
        test.m_search_path.AddFileData("ui/macros.inc",
                                       "#define PICK(a, b, c) ((a > b) ? c : 0)\n"
                                       "#define PICK_1(i) PICK(i, 1, 10)\n"
                                       "#define PICK_2(i) PICK(i, 2, PICK_1(i))\n");
        test.m_search_path.AddFileData("ui/test.menu",
                                       "#include \"ui/macros.inc\"\n"
                                       "#ifndef PC\n"
                                       "#include \"ui/console_only.inc\"\n"
                                       "#endif\n"
                                       "{\n"
                                       "    menuDef\n"
                                       "    {\n"
                                       "        name \"Test_Menu\"\n"
                                       "        rect 0 0 640 480\n"
                                       "        onOpen\n"
                                       "        {\n"
                                       "            if( dvarBool( test_dvar ) )\n"
                                       "            {\n"
                                       "                play \"a\";\n"
                                       "            }\n"
                                       "            else\n"
                                       "            {\n"
                                       "                play \"b\";\n"
                                       "            }\n"
                                       "        }\n"
                                       "        itemDef\n"
                                       "        {\n"
                                       "            type 1\n"
                                       "            text \"@MENU_TEST\"\n"
                                       "            rect (PICK_2(3)) (7.5 % 2) 100 20\n"
                                       "            visible when( dvarBool( test_dvar ) )\n"
                                       "        }\n"
                                       "    }\n"
                                       "}\n");

        const auto* menuListInfo = test.Load("ui/test.txt");
        REQUIRE(menuListInfo);

        const auto* menuList = menuListInfo->Asset();
        CHECK(menuList->name == "ui/test.txt"s);
        REQUIRE(menuList->menuCount == 1);

        const auto* menuInfo = test.m_zone.m_pools.GetAsset(AssetMenu::EnumEntry, "test_menu");
        REQUIRE(menuInfo);
        CHECK(menuInfo->m_ptr == menuList->menus[0]);

        const auto* menu = menuList->menus[0];
        // Like the engine, menu names are lower case
        CHECK(menu->window.name == "test_menu"s);
        REQUIRE(menu->itemCount == 1);

        const auto* item = menu->items[0];
        CHECK(item->parent == menu);
        CHECK(item->type == 1);
        REQUIRE(item->typeData.textDef);
        CHECK(item->typeData.textDef->text == "@MENU_TEST"s);

        // Nested macro arguments are expanded and float modulo works like the engine
        CHECK(item->window.rectClient.x == Catch::Approx(10.0f));
        CHECK(item->window.rectClient.y == Catch::Approx(1.5f));
        CHECK(item->window.rectClient.w == Catch::Approx(100.0f));
        CHECK(item->window.rectClient.h == Catch::Approx(20.0f));

        const auto& visibleExp = item->visibleExp;
        REQUIRE(visibleExp.numRpn == 3);
        CHECK(visibleExp.rpn[0].type == RPN_CONSTANT);
        CHECK(visibleExp.rpn[0].data.constant.dataType == VAL_STRING);
        CHECK(visibleExp.rpn[0].data.constant.internals.string == "test_dvar"s);
        CHECK(visibleExp.rpn[1].type == RPN_CMD_IDX);
        CHECK(visibleExp.rpn[1].data.cmdIdx == DVAR_BOOL_OPERATOR);
        CHECK(visibleExp.rpn[2].type == RPN_END);

        const auto* onOpen = menu->onEvent;
        REQUIRE(onOpen);
        CHECK(onOpen->name == "onOpen"s);

        // Scripts are split at conditions: an unconditional part, the if and else blocks and an unconditional part after them
        const auto* ifScript = GetScript(onOpen, 1);
        REQUIRE(ifScript);
        CHECK(ifScript->type == 1);
        CHECK(ifScript->fireOnTrue);
        CHECK(ifScript->action == "play \"a\" ;"s);
        REQUIRE(ifScript->condition.numRpn == 3);
        CHECK(ifScript->condition.rpn[1].data.cmdIdx == DVAR_BOOL_OPERATOR);

        const auto* elseScript = GetScript(onOpen, 2);
        REQUIRE(elseScript);
        CHECK(elseScript->type == 3);
        CHECK(elseScript->action == "play \"b\" ;"s);
        CHECK(elseScript->blockID != ifScript->blockID);
        CHECK(elseScript->constructID == ifScript->constructID);
    }

    TEST_CASE("LoaderMenuListT5: Menu files shared by menu lists are only loaded once", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/hud.txt",
                                       "{\n"
                                       "    loadMenu { \"ui/hud.menu\" }\n"
                                       "}\n");
        test.m_search_path.AddFileData("ui/hud.menu",
                                       "{\n"
                                       "    menuDef { name \"hud_a\" rect 0 0 640 480 }\n"
                                       "    menuDef { name \"hud_b\" rect 0 0 640 480 }\n"
                                       "}\n");

        const auto* menuFileList = test.Load("ui/hud.menu");
        REQUIRE(menuFileList);
        REQUIRE(menuFileList->Asset()->menuCount == 2);

        const auto* menuList = test.Load("ui/hud.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 2);

        CHECK(menuList->Asset()->menus[0] == menuFileList->Asset()->menus[0]);
        CHECK(menuList->Asset()->menus[1] == menuFileList->Asset()->menus[1]);

        auto menuAssetCount = 0;
        for ([[maybe_unused]] const auto* menu : test.m_zone.m_pools.PoolAssets<AssetMenu>())
            menuAssetCount++;
        CHECK(menuAssetCount == 2);
    }

    TEST_CASE("LoaderMenuListT5: Fails on invalid menu file", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/broken.menu",
                                       "{\n"
                                       "    menuDef\n"
                                       "    {\n"
                                       "        name \"broken\"\n"
                                       "        background \"missing_material\"\n"
                                       "    }\n"
                                       "}\n");

        CHECK_FALSE(test.Load("ui/broken.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Does nothing when menu list does not exist", "[t5][menu][assetloader]")
    {
        MenuTestContext test;

        const auto result = test.m_loader->CreateAsset("ui/missing.txt", test.m_context);
        CHECK_FALSE(result.HasTakenAction());
    }
} // namespace
