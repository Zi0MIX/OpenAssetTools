#include "Game/T5/Menu/LoaderMenuListT5.h"

#include "Asset/IDefaultAssetCreator.h"
#include "Game/T5/GameT5.h"
#include "Localize/LocalizeReferenceZoneState.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/Logging/Log.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <format>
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

        // Loads a menu file with a single menu and returns that menu
        const menuDef_t* LoadSingleMenu(const std::string& menuText)
        {
            m_search_path.AddFileData("ui/single.menu", "{\n" + menuText + "\n}\n");
            const auto* menuList = Load("ui/single.menu");
            if (!menuList || menuList->Asset()->menuCount != 1)
                return nullptr;

            return menuList->Asset()->menus[0];
        }

        // Loads a menu with a single item and returns that item
        const itemDef_s* LoadSingleItem(const std::string& itemText)
        {
            const auto* menu = LoadSingleMenu("menuDef\n{\nname \"single\"\nitemDef\n{\n" + itemText + "\n}\n}");
            if (!menu || menu->itemCount != 1)
                return nullptr;

            return menu->items[0];
        }

        Material* AddMaterial(const std::string& name)
        {
            auto* material = m_memory.Alloc<Material>();
            material->info.name = m_memory.Dup(name.c_str());
            m_context.AddAsset<AssetMaterial>(name, material);

            return material;
        }

        void AddDefaultMaterialCreator()
        {
            m_creators.AddDefaultAssetCreator(std::make_unique<DefaultAssetCreator<AssetMaterial>>(m_memory));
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

    const GenericEventScript* FindScript(const GenericEventHandler* handler, const std::string& action)
    {
        for (const auto* script = handler ? handler->eventScript : nullptr; script; script = script->next)
        {
            if (script->action && script->action == action)
                return script;
        }

        return nullptr;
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
        // The game sets the parent when it loads the menu
        CHECK_FALSE(item->parent);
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

    TEST_CASE("LoaderMenuListT5: Constant expressions bind like the game's evaluator", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        // "&&" gives an integer, which float fields only take as part of a float result
        const auto* item = test.LoadSingleItem("rect (1 ? 2 : 3 ? 4 : 5) ((1 ? 2 : 3 && 5) + 0) (-(2 + 3) * 2) (7 / 2)\n"
                                               "style (1 || 0 ? 0 : 0)\n"
                                               "border (0x10 | 010)");
        REQUIRE(item);

        // The conditional operator is left associative, binds tighter than "||" and less tight than "&&"
        CHECK(item->window.rectClient.x == Catch::Approx(4.0f));
        CHECK(item->window.rectClient.y == Catch::Approx(1.0f));
        CHECK(item->window.rectClient.w == Catch::Approx(-10.0f));
        // Expressions of floats divide as floats
        CHECK(item->window.rectClient.h == Catch::Approx(3.5f));
        CHECK(item->window.style == 1);
        // Hexadecimal and octal numbers
        CHECK(item->window.border == 24);
    }

    TEST_CASE("LoaderMenuListT5: Fails on constant expressions the game cannot evaluate", "[t5][menu][assetloader]")
    {
        const std::string expression =
            GENERATE("((-2147483647 - 1) / -1)", "((-2147483647 - 1) % -1)", "(1 / 0)", "(1 ? 2)", "(1 : 2)", "(1 ? 2 || 3 : 4)", "(5 (3))", "(1 +)", "(1 2)");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem("style " + expression));
    }

    TEST_CASE("LoaderMenuListT5: Compiles nested conditions and elseif blocks of event scripts", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("menuDef\n"
                                               "{\n"
                                               "    name \"events\"\n"
                                               "    onOpen\n"
                                               "    {\n"
                                               "        if (dvarBool(a))\n"
                                               "        {\n"
                                               "            play \"a\";\n"
                                               "            if (dvarBool(b))\n"
                                               "            {\n"
                                               "                play \"b\";\n"
                                               "            }\n"
                                               "        }\n"
                                               "        elseif (dvarBool(c))\n"
                                               "        {\n"
                                               "            play \"c\";\n"
                                               "        }\n"
                                               "        else\n"
                                               "        {\n"
                                               "            play \"d\";\n"
                                               "        }\n"
                                               "        play \"e\";\n"
                                               "    }\n"
                                               "}");
        REQUIRE(menu);

        const auto* a = FindScript(menu->onEvent, "play \"a\" ;");
        const auto* b = FindScript(menu->onEvent, "play \"b\" ;");
        const auto* c = FindScript(menu->onEvent, "play \"c\" ;");
        const auto* d = FindScript(menu->onEvent, "play \"d\" ;");
        const auto* e = FindScript(menu->onEvent, "play \"e\" ;");
        REQUIRE(a);
        REQUIRE(b);
        REQUIRE(c);
        REQUIRE(d);
        REQUIRE(e);

        CHECK(a->type == 1);
        CHECK(a->fireOnTrue);
        REQUIRE(a->condition.numRpn == 3);
        CHECK(a->condition.rpn[0].data.constant.internals.string == "a"s);

        // The nested condition is its own construct
        CHECK(b->type == 1);
        REQUIRE(b->condition.numRpn == 3);
        CHECK(b->condition.rpn[0].data.constant.internals.string == "b"s);
        CHECK(b->constructID != a->constructID);
        CHECK(b->blockID != a->blockID);

        CHECK(c->type == 2);
        REQUIRE(c->condition.numRpn == 3);
        CHECK(c->condition.rpn[0].data.constant.internals.string == "c"s);
        CHECK(c->constructID == a->constructID);
        CHECK(c->blockID != a->blockID);

        CHECK(d->type == 3);
        CHECK(d->constructID == a->constructID);
        CHECK(d->blockID != c->blockID);

        // Actions after the construct are unconditional again
        CHECK(e->type == 0);
    }

    TEST_CASE("LoaderMenuListT5: Compiles item states", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* item = test.LoadSingleItem("type 1\n"
                                               "name \"item\"\n"
                                               "rect 0 0 10 10\n"
                                               "state\n"
                                               "{\n"
                                               "    name \"big\"\n"
                                               "    rect 0 0 20 20\n"
                                               "    onEnter { play \"grow\"; }\n"
                                               "}");
        REQUIRE(item);

        // The properties set inside of a state belong to the state only
        CHECK(item->window.name == "item"s);
        CHECK(item->window.rectClient.w == Catch::Approx(10.0f));

        REQUIRE(item->animInfo);
        REQUIRE(item->animInfo->animStateCount == 2);
        REQUIRE(item->animInfo->animStates);
        REQUIRE(item->animInfo->animStates[0]);
        REQUIRE(item->animInfo->animStates[1]);
        CHECK(item->animInfo->animStates[0]->name == "Default"s);
        CHECK(item->animInfo->animStates[0]->rectClient.w == Catch::Approx(10.0f));

        const auto* state = item->animInfo->animStates[1];
        CHECK(state->name == "big"s);
        CHECK(state->rectClient.w == Catch::Approx(20.0f));
        REQUIRE(state->onEvent);
        CHECK(state->onEvent->name == "onEnter"s);
        CHECK(FindScript(state->onEvent, "play \"grow\" ;"));
    }

    TEST_CASE("LoaderMenuListT5: Fails on misplaced states and onEnter", "[t5][menu][assetloader]")
    {
        const std::string itemText = GENERATE("type 1\nstate { state { rect 0 0 1 1 } }", "type 1\nonEnter { play \"a\"; }");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem(itemText));
    }

    TEST_CASE("LoaderMenuListT5: Compiles list box and multi items", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("menuDef\n"
                                               "{\n"
                                               "    name \"lists\"\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 4\n"
                                               "        elementheight 20\n"
                                               "        feeder 5\n"
                                               // Like in vanilla menus, the optional alignment ends each column's line
                                               "        columns 2 0 40 10\n"
                                               "                  50 40 12 2\n"
                                               "    }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 4\n"
                                               "        menuitemsdef\n"
                                               "        {\n"
                                               "            maxRows 3\n"
                                               "            menuColDef { type 0 rect 0 0 10 10 maxChars 8 }\n"
                                               "            menuColDef { type 1 rect 10 0 10 10 maxChars 4 }\n"
                                               "        }\n"
                                               "    }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 10\n"
                                               // Directly following strings would be concatenated like in the engine
                                               "        dvar \"test_multi\"\n"
                                               "        dvarStrList { \"Low\"; \"low\"; \"High\"; \"high\" }\n"
                                               "    }\n"
                                               "}");
        REQUIRE(menu);
        REQUIRE(menu->itemCount == 3);

        for (auto i = 0; i < 3; i++)
        {
            REQUIRE(menu->items[i]->typeData.textDef);
            REQUIRE(menu->items[i]->typeData.textDef->textTypeData.focusItemDef);
        }

        const auto* listBox = menu->items[0]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox;
        REQUIRE(listBox);
        CHECK(listBox->elementHeight == Catch::Approx(20.0f));
        CHECK(listBox->special == Catch::Approx(5.0f));
        REQUIRE(listBox->numColumns == 2);
        CHECK(listBox->columnInfo[0].rect.h == Catch::Approx(20.0f));
        CHECK(listBox->columnInfo[1].rect.x == Catch::Approx(50.0f));
        CHECK(listBox->columnInfo[1].rect.w == Catch::Approx(40.0f));
        CHECK(listBox->columnInfo[1].maxChars == 12);
        CHECK(listBox->columnInfo[1].rect.horzAlign == 2);
        CHECK_FALSE(listBox->rows);

        const auto* rowListBox = menu->items[1]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox;
        REQUIRE(rowListBox);
        REQUIRE(rowListBox->maxRows == 3);
        REQUIRE(rowListBox->numColumns == 2);
        REQUIRE(rowListBox->rows);
        CHECK(rowListBox->columnInfo[1].rect.x == Catch::Approx(10.0f));
        for (auto row = 0; row < 3; row++)
        {
            REQUIRE(rowListBox->rows[row].cells);
            CHECK(rowListBox->rows[row].eventName);
            CHECK(rowListBox->rows[row].cells[0].maxChars == 8);
            CHECK(rowListBox->rows[row].cells[1].maxChars == 4);
            CHECK(rowListBox->rows[row].cells[1].type == 1);
            CHECK(rowListBox->rows[row].cells[1].stringValue);
        }

        const auto* multi = menu->items[2]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
        REQUIRE(multi);
        REQUIRE(multi->count == 2);
        CHECK(multi->strDef == 1);
        CHECK(multi->dvarList[0] == "Low"s);
        CHECK(multi->dvarStr[0] == "low"s);
        CHECK(multi->dvarList[1] == "High"s);
        CHECK(multi->dvarStr[1] == "high"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on item data that cannot be written", "[t5][menu][assetloader]")
    {
        const std::string itemText = GENERATE(
            // Type data that exists would be written as the data of a different type
            "type 4\nelementheight 20\ntype 2",
            // The cells of the rows were created for a different number of columns
            "type 4\nmenuitemsdef { maxRows 2 menuColDef { type 0 rect 0 0 10 10 maxChars 8 } }\ncolumns 2 0 40 10\n50 40 12",
            "type 4\ncolumns -1",
            "type 4\nmenuarea 2 1 0 0 10 10 -5 0 0 0",
            "type 4\nmenuarea 1000000 1 0 0 10 10 100000 0 0 0",
            "type 4\nmenuarea 2 1 0 0 10 10",
            "type 4\nmenuitemsdef { maxRows 100000000 menuColDef { type 0 rect 0 0 10 10 maxChars 8 } }");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem(itemText));
    }

    TEST_CASE("LoaderMenuListT5: Materials starting with $ are references to runtime materials", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.AddDefaultMaterialCreator();
        const auto* white = test.AddMaterial("white");

        const auto* menu = test.LoadSingleMenu("menuDef\n"
                                               "{\n"
                                               "    name \"materials\"\n"
                                               "    background \"white\"\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 2\n"
                                               "        background \"$levelbriefing\"\n"
                                               "    }\n"
                                               "}");
        REQUIRE(menu);
        CHECK(menu->window.background == white);

        REQUIRE(menu->itemCount == 1);
        const auto* background = menu->items[0]->window.background;
        REQUIRE(background);
        CHECK(background->info.name == ",$levelbriefing"s);
        CHECK_FALSE(test.m_zone.m_pools.GetAsset(AssetMaterial::EnumEntry, "$levelbriefing"));
        CHECK(test.m_zone.m_pools.GetAssetOrAssetReference(AssetMaterial::EnumEntry, "$levelbriefing"));
    }

    TEST_CASE("LoaderMenuListT5: Menu lists only load the files of loadMenu blocks", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt",
                                       "// \"ui/commented.menu\"\n"
                                       "{\n"
                                       "    \"ui/ignored.menu\"\n"
                                       "    loadMenu { \"ui/a.menu\" }\n"
                                       "    /* loadMenu { \"ui/commented.menu\" } */\n"
                                       "    LOADMENU { \"ui/b.menu\" }\n"
                                       "}\n"
                                       "loadMenu { \"ui/after_end.menu\" }\n");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"b\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 2);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);
        CHECK(menuList->Asset()->menus[1]->window.name == "b"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on malformed menu lists", "[t5][menu][assetloader]")
    {
        // At the end of an unclosed string the game continues reading past the end of the file
        const std::string listText = GENERATE("{ loadMenu \"ui/a.menu\" }",
                                              "{ loadMenu { \"ui/a.menu\"",
                                              "{ loadMenu { \"ui/a.menu }",
                                              "{ loadMenu { \"ui/missing.menu\" } }",
                                              "{ loadMenu { \"ui/a.menu\" } \"unclosed\n",
                                              "/* comment */ { loadMenu { \"ui/a.menu\" } \"unclosed");

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", listText);
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        CHECK_FALSE(test.Load("ui/list.txt"));
    }

    TEST_CASE("LoaderMenuListT5: Only menufile entries ending with .menu are menu files like in the Mod Tools linker", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/list.inc", "{ loadMenu { \"ui/a.menu\" } }");
        test.m_search_path.AddFileData("ui/macros.inc", "#define MACRO 1\n{ menuDef { name \"ignored\" } }\n");
        test.m_search_path.AddFileData("ui/LIST.MENU", "{ loadMenu { \"ui/a.menu\" } }");

        // Other extensions are menu lists, a file with only macros or menus loads nothing
        const auto* list = test.Load("ui/list.inc");
        REQUIRE(list);
        REQUIRE(list->Asset()->menuCount == 1);
        CHECK(list->Asset()->menus[0]->window.name == "a"s);

        const auto* macros = test.Load("ui/macros.inc");
        REQUIRE(macros);
        CHECK(macros->Asset()->menuCount == 0);

        // In a menu file loadMenu is an unknown token
        CHECK_FALSE(test.Load("ui/LIST.MENU"));
    }

    TEST_CASE("LoaderMenuListT5: Fails on menu file paths longer than the game supports", "[t5][menu][assetloader]")
    {
        // LoadScriptFile copies the path into a buffer of 64 characters
        const auto longestPath = "ui/" + std::string(55, 'a') + ".menu";
        REQUIRE(longestPath.size() == 63u);
        const auto tooLongPath = "ui/" + std::string(56, 'a') + ".menu";

        MenuTestContext test;
        test.m_search_path.AddFileData(longestPath, "{ menuDef { name \"longest\" } }");
        test.m_search_path.AddFileData(tooLongPath, "{ menuDef { name \"too_long\" } }");
        test.m_search_path.AddFileData("ui/longest.txt", "{ loadMenu { \"" + longestPath + "\" } }");
        test.m_search_path.AddFileData("ui/too_long.txt", "{ loadMenu { \"" + tooLongPath + "\" } }");

        CHECK(test.Load("ui/longest.txt"));
        CHECK_FALSE(test.Load("ui/too_long.txt"));
        CHECK_FALSE(test.Load(tooLongPath));
    }

    TEST_CASE("LoaderMenuListT5: Fails on errors the game reports and continues after", "[t5][menu][assetloader]")
    {
        // The game reports them and continues, the Mod Tools linker reports a menu load error for each of them
        const std::string menuText = GENERATE("unknownToken menuDef { name \"top\" }",
                                              "; menuDef { name \"semicolon\" }",
                                              "menuDef { name \"menu\" unknownKeyword }",
                                              "menuDef { name \"item\" itemDef { unknownKeyword } }",
                                              "assetGlobalDef { unknownKeyword } menuDef { name \"global\" }",
                                              "assetGlobalDef fadeCycle menuDef { name \"brace\" }",
                                              "menuDef { name \"binding\" allowedBinding \"a\" allowedBinding \"b\" }",
                                              "menuDef { name \"horizontal\" rect 0 0 10 10 0 0 3 }",
                                              "menuDef { name \"vertical\" rect 0 0 10 10 0 0 0 3 }",
                                              "menuDef { name \"ownerdraw\" itemDef { ownerdraw 1 } }");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu(menuText));
    }

    TEST_CASE("LoaderMenuListT5: Fails on macros that repeat themselves after closing the menu", "[t5][menu][assetloader]")
    {
        // The game skips braces outside of menus and reads the file up to its end, so it never finishes
        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu("#define A } B\n#define B A\nmenuDef { name \"loop\" itemDef { A"));
    }

    size_t ErrorsWhileLoading(const std::string& menuText)
    {
        MenuTestContext test;
        const size_t before = con::_errorCount;
        CHECK_FALSE(test.LoadSingleMenu(menuText));
        return con::_errorCount - before;
    }

    TEST_CASE("LoaderMenuListT5: Changing the type of an item is an error the game continues after", "[t5][menu][assetloader]")
    {
        const auto oneError = ErrorsWhileLoading("menuDef { name \"one\" unknownB }");
        CHECK(ErrorsWhileLoading("menuDef { name \"type\" itemDef { type 4 type 1 unknownA } unknownB }") == oneError + 2);
    }

    TEST_CASE("LoaderMenuListT5: Reports at most 100 errors the game continues after for each file", "[t5][menu][assetloader]")
    {
        const auto oneError = ErrorsWhileLoading("menuDef { name \"one\" unknownB }");

        std::string menuText = "menuDef { name \"many\"";
        for (auto i = 0; i < 150; i++)
            menuText += " unknownB";
        menuText += " }";

        // 100 errors and a note about the rest
        CHECK(ErrorsWhileLoading(menuText) == oneError + 100);
    }

    TEST_CASE("LoaderMenuListT5: Fails on integer expressions in float fields", "[t5][menu][assetloader]")
    {
        // The game reads the memory of the integer result as a float
        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu("menuDef { name \"int\" fadeClamp (2 < 3) }"));

        MenuTestContext floatTest;
        const auto* menu = floatTest.LoadSingleMenu("menuDef { name \"float\" fadeClamp ((2 < 3) + 0.5) fadeAmount (1) }");
        REQUIRE(menu);
        CHECK(menu->fadeClamp == Catch::Approx(1.5f));
        CHECK(menu->fadeAmount == Catch::Approx(1.0f));
    }

    TEST_CASE("LoaderMenuListT5: textfile reads the text of an item from a file like the game", "[t5][menu][assetloader]")
    {
        const auto [contents, expected] =
            GENERATE(std::pair<std::string, std::string>{"Hello from file\r\nsecond \"line\"", "Hello from file\r\nsecond \"line\""},
                     std::pair<std::string, std::string>{"", ""},
                     std::pair<std::string, std::string>{"before\0after"s, "before"},
                     std::pair<std::string, std::string>{std::string(4095, 'a'), std::string(4095, 'a')});

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/text.txt", contents);
        const auto* item = test.LoadSingleItem("type 1\ntextfile \"ui\\\\text.txt\"");
        REQUIRE(item);
        REQUIRE(item->typeData.textDef);
        REQUIRE(item->typeData.textDef->text);
        CHECK(item->typeData.textDef->text == expected);
    }

    TEST_CASE("LoaderMenuListT5: textfile opens files with the names the game's file system opens", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/text.txt", "text");
        const auto* item = test.LoadSingleItem("type 1\ntextfile \"/ui/text.txt\"");
        REQUIRE(item);
        REQUIRE(item->typeData.textDef);
        REQUIRE(item->typeData.textDef->text);
        CHECK(item->typeData.textDef->text == "text"s);

        // The game never opens names with ".." or a drive
        const std::string path = GENERATE("ui/sub/../text.txt", "C:/ui/text.txt");
        MenuTestContext failing;
        failing.m_search_path.AddFileData("ui/text.txt", "text");
        failing.m_search_path.AddFileData(path, "text");
        CHECK_FALSE(failing.LoadSingleItem("type 1\ntextfile \"" + path + "\""));
    }

    TEST_CASE("LoaderMenuListT5: Fails on text files the game cannot read", "[t5][menu][assetloader]")
    {
        // The game leaves the text empty for files that do not exist and for files of 4096 bytes or more
        const auto exists = GENERATE(false, true);

        MenuTestContext test;
        if (exists)
            test.m_search_path.AddFileData("ui/text.txt", std::string(4096, 'a'));

        CHECK_FALSE(test.LoadSingleItem("type 1\ntextfile \"ui/text.txt\""));
    }

    TEST_CASE("LoaderMenuListT5: Fails on numbers that end with a dot", "[t5][menu][assetloader]")
    {
        // The game gives "100." the value 95.2, the Mod Tools linker wrote that as fadeClamp
        const std::string menuText = GENERATE("menuDef { name \"dot\" fadeClamp 100. }", "#if 100. == 100\n#endif\nmenuDef { name \"condition\" }");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu(menuText));
    }

    TEST_CASE("LoaderMenuListT5: Global asset values apply to the following menus of the menu list", "[t5][menu][assetloader]")
    {
        const auto globalsFirst = GENERATE(true, false);

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/globals.menu", "{ assetGlobalDef { fadeClamp 0.5 fadeCycle 3 fadeAmount 0.25 fadeInAmount 0.125 } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"b\" } }");
        test.m_search_path.AddFileData("ui/list_a.txt", "{ loadMenu { \"ui/globals.menu\" \"ui/a.menu\" } }");
        test.m_search_path.AddFileData("ui/list_b.txt", "{ loadMenu { \"ui/globals.menu\" \"ui/b.menu\" } }");
        test.m_search_path.AddFileData("ui/list_plain.txt", "{ loadMenu { \"ui/plain.menu\" } }");
        test.m_search_path.AddFileData("ui/plain.menu", "{ menuDef { name \"plain\" } }");

        // The second list reuses the already loaded file with the global asset values
        REQUIRE(test.Load(globalsFirst ? "ui/list_a.txt" : "ui/list_b.txt"));
        REQUIRE(test.Load(globalsFirst ? "ui/list_b.txt" : "ui/list_a.txt"));
        REQUIRE(test.Load("ui/list_plain.txt"));

        for (const auto* name : {"a", "b"})
        {
            const auto* menuInfo = test.m_zone.m_pools.GetAsset(AssetMenu::EnumEntry, name);
            REQUIRE(menuInfo);
            const auto* menu = static_cast<const menuDef_t*>(menuInfo->m_ptr);
            CHECK(menu->fadeClamp == Catch::Approx(0.5f));
            CHECK(menu->fadeCycle == 3);
            CHECK(menu->fadeAmount == Catch::Approx(0.25f));
            CHECK(menu->fadeInAmount == Catch::Approx(0.125f));
        }

        // Global asset values do not carry over to other menu lists
        const auto* plainInfo = test.m_zone.m_pools.GetAsset(AssetMenu::EnumEntry, "plain");
        REQUIRE(plainInfo);
        const auto* plain = static_cast<const menuDef_t*>(plainInfo->m_ptr);
        CHECK(plain->fadeClamp == Catch::Approx(0.0f));
        CHECK(plain->fadeCycle == 0);
    }

    TEST_CASE("LoaderMenuListT5: Comments are removed inside of quotes like the game does", "[t5][menu][assetloader]")
    {
        // The game removes comments before it reads tokens (Com_Compress), so quotes do not protect them
        MenuTestContext test;
        const auto* item = test.LoadSingleItem("type 1\n"
                                               "text \"a/* comment */b\"");
        REQUIRE(item);
        REQUIRE(item->typeData.textDef);
        CHECK(item->typeData.textDef->text == "ab"s);

        // A line comment inside of a string leaves the string unterminated
        MenuTestContext unterminated;
        CHECK_FALSE(unterminated.LoadSingleMenu("menuDef { name \"http://example\" }"));
    }

    TEST_CASE("LoaderMenuListT5: A block comment ends with its file", "[t5][menu][assetloader]")
    {
        // Like Com_Compress, which removes comments from each file on its own before it is read
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/unclosed.inc", "/* the game ignores the rest of this file\n");
        test.m_search_path.AddFileData("ui/unclosed.menu",
                                       "#include \"ui/unclosed.inc\"\n"
                                       "{ menuDef { name \"after\" } }\n");

        const auto* menuList = test.Load("ui/unclosed.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "after"s);
    }

    TEST_CASE("LoaderMenuListT5: Expressions of included files keep the file name like the game", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/inc/item.inc", "itemDef { type 1 visible when ( 1 ) }\n");
        test.m_search_path.AddFileData("ui/names.menu",
                                       "{\n"
                                       "menuDef\n"
                                       "{\n"
                                       "    name \"names\"\n"
                                       "    itemDef { type 1 visible when ( 1 ) }\n"
                                       "    #include \"ui\\\\inc/item.inc\"\n"
                                       "}\n"
                                       "}\n");

        const auto* menuList = test.Load("ui/names.menu");
        REQUIRE(menuList);
        const auto* menu = menuList->Asset()->menus[0];
        REQUIRE(menu->itemCount == 2);

        CHECK(menu->items[0]->visibleExp.filename == "ui/names.menu"s);
        CHECK(menu->items[1]->visibleExp.filename == "ui\\inc\\item.inc"s);
    }

    TEST_CASE("LoaderMenuListT5: Line comments end at the end of the line even after a backslash", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("// comment ending with a backslash \\\n"
                                               "menuDef { name \"after_comment\" }");
        REQUIRE(menu);
        CHECK(menu->window.name == "after_comment"s);
    }

    TEST_CASE("LoaderMenuListT5: Evaluates dollar directives like the game's precompiler", "[t5][menu][assetloader]")
    {
        // Like PC_DollarDirective_evalint and PC_DollarDirective_evalfloat, which put a minus token before negative values
        // without removing the sign of the value, so that PC_Int_Parse and PC_Float_Parse negate it again
        const auto [itemText, x] = GENERATE(std::pair<std::string, float>{"rect $evalint(1 + 2 * 3) 0 10 10", 7.0f},
                                            std::pair<std::string, float>{"rect $evalint(7 / 2) 0 10 10", 3.0f},
                                            std::pair<std::string, float>{"rect $evalint(1 - 3) 0 10 10", 2.0f},
                                            std::pair<std::string, float>{"rect $evalfloat(1.5) 0 10 10", 1.5f},
                                            std::pair<std::string, float>{"rect $evalfloat(7 / 2) 0 10 10", 3.5f},
                                            std::pair<std::string, float>{"rect $evalfloat(0.5 - 2) 0 10 10", 1.5f});

        MenuTestContext test;
        const auto* item = test.LoadSingleItem(itemText);
        REQUIRE(item);
        CHECK(item->window.rectClient.x == Catch::Approx(x));
        CHECK(item->window.rectClient.w == Catch::Approx(10.0f));
    }

    TEST_CASE("LoaderMenuListT5: Fails on unknown dollar directives", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem("rect $unknown 0 10 10"));
    }

    TEST_CASE("LoaderMenuListT5: Compiles expressions to the engine's operator order", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* item = test.LoadSingleItem("type 1\n"
                                               "visible when(dvarInt(\"x\") + 2 * 3 == 7)");
        REQUIRE(item);

        constexpr auto DVAR_INT_OPERATOR = 30;
        constexpr auto OP_MULTIPLY = 2;
        constexpr auto OP_ADD = 5;
        constexpr auto OP_EQUALS = 13;

        const auto& exp = item->visibleExp;
        REQUIRE(exp.numRpn == 9);
        CHECK(exp.rpn[0].type == RPN_CONSTANT);
        CHECK(exp.rpn[0].data.constant.internals.string == "x"s);
        CHECK(exp.rpn[1].type == RPN_CMD_IDX);
        CHECK(exp.rpn[1].data.cmdIdx == DVAR_INT_OPERATOR);
        CHECK(exp.rpn[2].type == RPN_CONSTANT);
        CHECK(exp.rpn[2].data.constant.internals.intVal == 2);
        CHECK(exp.rpn[3].type == RPN_CONSTANT);
        CHECK(exp.rpn[3].data.constant.internals.intVal == 3);
        CHECK(exp.rpn[4].data.cmdIdx == OP_MULTIPLY);
        CHECK(exp.rpn[5].data.cmdIdx == OP_ADD);
        CHECK(exp.rpn[6].data.constant.internals.intVal == 7);
        CHECK(exp.rpn[7].data.cmdIdx == OP_EQUALS);
        CHECK(exp.rpn[8].type == RPN_END);
    }

    TEST_CASE("LoaderMenuListT5: Fails on list boxes with rows larger than the game can allocate", "[t5][menu][assetloader]")
    {
        // The sizes of the two columns add up to more than 4 GiB, which wraps around in 32 bit arithmetic
        const std::string itemText = GENERATE("type 4\n"
                                              "menuarea 1 2 0 0 10 10 2147483647 0 0 0\n"
                                              "0 0 10 10 2147483647 0 0 0",
                                              "type 4\n"
                                              "menuitemsdef\n"
                                              "{\n"
                                              "    maxRows 1\n"
                                              "    menuColDef { type 0 rect 0 0 10 10 maxChars 2147483647 }\n"
                                              "    menuColDef { type 0 rect 0 0 10 10 maxChars 2147483647 }\n"
                                              "}",
                                              "type 4\nmenuarea 2147483647 1 0 0 10 10 2147483647 0 0 0");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem(itemText));
    }

    TEST_CASE("LoaderMenuListT5: Fails on end of file inside of menuitemsdef", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/eof.menu", "{ menuDef { name \"eof\" itemDef { type 4 menuitemsdef { maxRows 100000000");

        CHECK_FALSE(test.Load("ui/eof.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Compiles visibility bits", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* item = test.LoadSingleItem("type 1\n"
                                               "visibilityBits bits( 1 !2 63 )");
        REQUIRE(item);

        CHECK(item->showBits == ((1ull << 1) | (1ull << 63)));
        CHECK(item->hideBits == ~(1ull << 2));
    }

    TEST_CASE("LoaderMenuListT5: Fails on visibility bits out of range", "[t5][menu][assetloader]")
    {
        const std::string itemText = GENERATE("type 1\nvisibilityBits bits( 64 )", "type 1\nvisibilityBits bits( !64 )", "type 1\nvisibilityBits bits( 256 )");

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleItem(itemText));
    }

    TEST_CASE("LoaderMenuListT5: Values the game ignores when it cannot parse them are warnings", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("menuDef\n"
                                               "{\n"
                                               "    name \"tolerated\"\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 1\n"
                                               "        visible when ( foo( 1 ) )\n"
                                               "    }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 4\n"
                                               "        elementtype notanumber\n"
                                               "        columns 1 1 2 3 bogus\n"
                                               "    }\n"
                                               "}");
        REQUIRE(menu);
        REQUIRE(menu->itemCount == 2);

        // The game sets the visible flag before the expression fails and keeps it
        constexpr auto WINDOW_FLAG_VISIBLE = 0x4;
        CHECK(menu->items[0]->window.dynamicFlags[0] & WINDOW_FLAG_VISIBLE);
        CHECK(menu->items[0]->visibleExp.numRpn == 0);

        const auto* listBox = menu->items[1]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox;
        REQUIRE(listBox);
        CHECK(listBox->columnInfo[0].elementStyle == 0);
        REQUIRE(listBox->numColumns == 1);
        CHECK(listBox->columnInfo[0].maxChars == 3);
        CHECK(listBox->columnInfo[0].rect.horzAlign == 0);
    }

    TEST_CASE("LoaderMenuListT5: Compiles malformed expressions like the game", "[t5][menu][assetloader]")
    {
        const std::string expression = GENERATE("( 1 + )", "( 1 2 )", "( * )", "( )", "( 1 + ( ) )");

        MenuTestContext test;
        const auto* item = test.LoadSingleItem("type 1\nvisible when " + expression);
        REQUIRE(item);
        CHECK(item->visibleExp.numRpn > 0);
    }

    TEST_CASE("LoaderMenuListT5: Compiles other item keywords", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("menuDef\n"
                                               "{\n"
                                               "    name \"keywords\"\n"
                                               "    execKey \"a\" { play \"key\"; }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 1\n"
                                               "        frame 2 0.25\n"
                                               "        exp rect x ( 10 + 5 )\n"
                                               "    }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 10\n"
                                               "        dvar \"test_float\"\n"
                                               "        dvarFloatList { \"Low\" 0.5 \"High\" 2 }\n"
                                               "    }\n"
                                               "    itemDef\n"
                                               "    {\n"
                                               "        type 11\n"
                                               "        dvarEnumList \"test_enum\"\n"
                                               "    }\n"
                                               "}");
        REQUIRE(menu);
        REQUIRE(menu->itemCount == 3);

        REQUIRE(menu->onKey);
        CHECK(menu->onKey->key == 'a');
        REQUIRE(menu->onKey->keyScript);
        REQUIRE(menu->onKey->keyScript->action);
        CHECK(std::string(menu->onKey->keyScript->action).starts_with("play"));

        const auto* item = menu->items[0];
        CHECK(item->window.frameSize == Catch::Approx(2.0f));
        CHECK(item->window.frameTexSize == Catch::Approx(0.25f));
        REQUIRE(item->rectExpData);
        CHECK(item->rectExpData->rectXExp.numRpn > 0);

        const auto* multi = menu->items[1]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;
        REQUIRE(multi);
        REQUIRE(multi->count == 2);
        CHECK(multi->strDef == 0);
        CHECK(multi->dvarList[1] == "High"s);
        CHECK(multi->dvarValue[0] == Catch::Approx(0.5f));
        CHECK(multi->dvarValue[1] == Catch::Approx(2.0f));

        const auto* enumDvar = menu->items[2]->typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar;
        REQUIRE(enumDvar);
        CHECK(enumDvar->enumDvarName == "test_enum"s);
    }

    TEST_CASE("LoaderMenuListT5: Menu lists remove comments before reading tokens and keep every menu they load", "[t5][menu][assetloader]")
    {
        // Like Com_Compress, a block comment does not separate the text around it
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt",
                                       "{\n"
                                       "    loadMenu { ui/a/* joined */.menu ui/dup.menu// comment\n"
                                       "    \"ui/a.menu\" }\n"
                                       "}\n");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/dup.menu", "{ menuDef { name \"Dup\" } menuDef { name \"dup\" } }");

        // The game adds every menu it parses (Menu_New), a menu with the name of an earlier one is that earlier menu
        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 4);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);
        CHECK(menuList->Asset()->menus[1]->window.name == "dup"s);
        CHECK(menuList->Asset()->menus[2] == menuList->Asset()->menus[1]);
        CHECK(menuList->Asset()->menus[3] == menuList->Asset()->menus[0]);
    }

    TEST_CASE("LoaderMenuListT5: Menu lists keep repeated menu files like the Mod Tools linker", "[t5][menu][assetloader]")
    {
        // The linker writes "a a b b" for this list, the repeated entries are the menus of the first load
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/a.menu\" \"ui/a.menu\" \"ui/b.menu\" \"ui/b.menu\" } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"b\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 4);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);
        CHECK(menuList->Asset()->menus[1] == menuList->Asset()->menus[0]);
        CHECK(menuList->Asset()->menus[2]->window.name == "b"s);
        CHECK(menuList->Asset()->menus[3] == menuList->Asset()->menus[2]);
    }

    TEST_CASE("LoaderMenuListT5: Repeated menus count towards the menu limit of a list", "[t5][menu][assetloader]")
    {
        std::string menuText = "{\n";
        for (auto i = 0; i < 257; i++)
            menuText += std::format("menuDef {{ name \"m{}\" }}\n", i);
        menuText += "}\n";

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/many.menu\" \"ui/many.menu\" } }");
        test.m_search_path.AddFileData("ui/many.menu", menuText);

        CHECK_FALSE(test.Load("ui/list.txt"));
    }

    TEST_CASE("LoaderMenuListT5: A reused menu file keeps all of its menus for other lists", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/first.txt", "{ loadMenu { \"ui/a.menu\" \"ui/b.menu\" } }");
        test.m_search_path.AddFileData("ui/second.txt", "{ loadMenu { \"ui/b.menu\" } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"shared\" } }");
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"shared\" } menuDef { name \"extra\" } }");

        const auto* first = test.Load("ui/first.txt");
        REQUIRE(first);
        REQUIRE(first->Asset()->menuCount == 3);
        CHECK(first->Asset()->menus[0]->window.name == "shared"s);
        CHECK(first->Asset()->menus[1] == first->Asset()->menus[0]);
        CHECK(first->Asset()->menus[2]->window.name == "extra"s);

        const auto* second = test.Load("ui/second.txt");
        REQUIRE(second);
        REQUIRE(second->Asset()->menuCount == 2);
        CHECK(second->Asset()->menus[0]->window.name == "shared"s);
        CHECK(second->Asset()->menus[1]->window.name == "extra"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on menu lists the game cannot load", "[t5][menu][assetloader]")
    {
        const auto variant = GENERATE(0, 1, 2);

        MenuTestContext test;
        if (variant == 0)
        {
            // The unclosed comment hides the end of the loadMenu block
            test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/a.menu\" /* unterminated } }");
            test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        }
        else if (variant == 1)
        {
            test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/a.menu\" } }" + std::string(0x8000, ' '));
            test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        }
        else
        {
            std::string menuText = "{\n";
            for (auto i = 0; i < 513; i++)
                menuText += std::format("menuDef {{ name \"m{}\" }}\n", i);
            menuText += "}\n";

            test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/many.menu\" } }");
            test.m_search_path.AddFileData("ui/many.menu", menuText);
        }

        CHECK_FALSE(test.Load("ui/list.txt"));
    }

    TEST_CASE("LoaderMenuListT5: Fails on menu files that include themselves", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/self.menu", "#include \"ui/self.inc\"\n{ menuDef { name \"self\" } }");
        test.m_search_path.AddFileData("ui/self.inc", "#include \"UI\\\\self.inc\"\n");

        CHECK_FALSE(test.Load("ui/self.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Expands macros like the game's precompiler", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("#define LABEL changed\n"
                                               "#define STR(x) #x\n"
                                               "#define QUOTED(x) 'x'\n"
                                               "#define FOO 3\n"
                                               "#define INNER(i) #i\n"
                                               "#define OUTER(i) INNER(i)\n"
                                               "menuDef\n"
                                               "{\n"
                                               "    name \"macros\"\n"
                                               "    itemDef { type 1 text 'LABEL' }\n"
                                               "    itemDef { type 1 text STR(a  b) }\n"
                                               "    itemDef { type 1 text QUOTED(1) }\n"
                                               "    itemDef { type 1 text OUTER(FOO) }\n"
                                               "}");
        REQUIRE(menu);
        REQUIRE(menu->itemCount == 4);

        CHECK(menu->items[0]->typeData.textDef->text == "'LABEL'"s);
        CHECK(menu->items[1]->typeData.textDef->text == "ab"s);
        CHECK(menu->items[2]->typeData.textDef->text == "'x'"s);
        CHECK(menu->items[3]->typeData.textDef->text == "FOO"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on macros that expand into themselves", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu("#define SELF SELF\n"
                                        "menuDef { name SELF }"));
    }

    TEST_CASE("LoaderMenuListT5: Fails on NUL characters in menu files", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/nul.menu", "{ menuDef { name \"nul\" }"s + '\0' + " menuDef { name \"after\" } }");

        CHECK_FALSE(test.Load("ui/nul.menu"));

        // The game stops reading at a NUL character inside of a comment as well
        MenuTestContext inComment;
        inComment.m_search_path.AddFileData("ui/nul.menu", "{ menuDef { name \"nul\" } // "s + '\0' + "\n menuDef { name \"after\" } }");
        CHECK_FALSE(inComment.Load("ui/nul.menu"));
    }

    TEST_CASE("LoaderMenuListT5: An include continuing a macro definition of the previous file is part of the macro", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        // The last line of the first include ends with a line continuation, so the game makes the next include part of the macro
        test.m_search_path.AddFileData("ui/continued.inc", "#define CONTINUED 1 \\\n");
        test.m_search_path.AddFileData("ui/skipped.inc", "#define SKIPPED_WAS_INCLUDED\n");
        test.m_search_path.AddFileData("ui/continued.menu",
                                       "#include \"ui/continued.inc\"\n"
                                       "#include \"ui/skipped.inc\"\n"
                                       "#ifdef SKIPPED_WAS_INCLUDED\n"
                                       "{ menuDef { name \"included\" } }\n"
                                       "#else\n"
                                       "{ menuDef { name \"continued\" } }\n"
                                       "#endif\n");

        const auto* menuList = test.Load("ui/continued.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "continued"s);
    }

    TEST_CASE("LoaderMenuListT5: Text after an include is read after the included file", "[t5][menu][assetloader]")
    {
        // Like vanilla menus that end include directives inside of a menu with a semicolon, which the menu skips
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/names.inc", "#define MENU_NAME \"included\"\n#undef UNUSED\n");
        test.m_search_path.AddFileData("ui/after.menu", "{ menuDef { #include \"ui/names.inc\"; name MENU_NAME } }\n");

        const auto* menuList = test.Load("ui/after.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "included"s);
    }

    TEST_CASE("LoaderMenuListT5: A definition at the end of an included file continues on the line of the include", "[t5][menu][assetloader]")
    {
        // Like PC_ReadSourceToken, which returns to the including file without counting a line break
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/names.inc", "#define MENU_BODY name\n");
        test.m_search_path.AddFileData("ui/after.menu",
                                       "#include \"ui/names.inc\" continued\n"
                                       "{ menuDef { MENU_BODY } }\n");

        const auto* menuList = test.Load("ui/after.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "continued"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on a definition at the end of an included file that continues with its own name", "[t5][menu][assetloader]")
    {
        // The game reports "recursive define (removed recursion)" as an error
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/names.inc", "#define MENU_NAME \"included\"\n");
        test.m_search_path.AddFileData("ui/after.menu", "#include \"ui/names.inc\" { menuDef { name MENU_NAME } }\n");

        CHECK_FALSE(test.Load("ui/after.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Macro parameters can start on the next line", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        const auto* menu = test.LoadSingleMenu("#define NAME(x) name x\n"
                                               "menuDef { NAME\n"
                                               "(\"next_line\") }");
        REQUIRE(menu);
        CHECK(menu->window.name == "next_line"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on directives the game fails on", "[t5][menu][assetloader]")
    {
        const auto menuText = GENERATE(std::string("menuDef { name \"before\" }\n#error stop\nmenuDef { name \"after\" }"),
                                       std::string("menuDef { name \"m\" }\n#line 10\n"),
                                       std::string("#define TOO_MANY(a) name a\nmenuDef { TOO_MANY(\"m\", \"x\") }"));

        MenuTestContext test;
        CHECK_FALSE(test.LoadSingleMenu(menuText));
    }

    TEST_CASE("LoaderMenuListT5: Conditional blocks stay open when a file that starts with an include includes again", "[t5][menu][assetloader]")
    {
        // Like vanilla ui_mp/custom_game_options.inc, which includes files before and inside of conditional blocks
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/defs.inc", "#define MENU_NAME \"outer\"\n");
        test.m_search_path.AddFileData("ui/outer.menu",
                                       "#include \"ui/defs.inc\"\n"
                                       "{\n"
                                       "#ifndef NOT_DEFINED\n"
                                       "    #include \"ui/defs.inc\"\n"
                                       "#endif\n"
                                       "menuDef { name MENU_NAME }\n"
                                       "}\n");

        const auto* menuList = test.Load("ui/outer.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "outer"s);
    }

    TEST_CASE("LoaderMenuListT5: A conditional block opened by the last line of an included file belongs to the including file", "[t5][menu][assetloader]")
    {
        // PC_Evaluate reads past the end of open.inc before the block is pushed, so the block skips the rest of two.menu
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/open.inc", "#if 0\n");
        test.m_search_path.AddFileData("ui/valid.inc", "#define MENU_NAME \"valid\"\n");
        test.m_search_path.AddFileData("ui/two.menu",
                                       "#include \"ui/open.inc\"\n"
                                       "#include \"ui/valid.inc\"\n"
                                       "{ menuDef { name MENU_NAME } }\n");

        const auto* menuList = test.Load("ui/two.menu");
        REQUIRE(menuList);
        CHECK(menuList->Asset()->menuCount == 0);
    }

    TEST_CASE("LoaderMenuListT5: A conditional block an included file leaves open ends with it", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/open.inc", "#if 0\n#define UNUSED\n");
        test.m_search_path.AddFileData("ui/valid.inc", "#define MENU_NAME \"valid\"\n");
        test.m_search_path.AddFileData("ui/two.menu",
                                       "#include \"ui/open.inc\"\n"
                                       "#include \"ui/valid.inc\"\n"
                                       "{ menuDef { name MENU_NAME } }\n");

        const auto* menuList = test.Load("ui/two.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "valid"s);
    }

    TEST_CASE("LoaderMenuListT5: A conditional block an included file with comments leaves open applies to the including file", "[t5][menu][assetloader]")
    {
        // Like vanilla ui_mp/game_options.inc, which never closes its #ifndef A_BUTTON_OFFSET_X.
        // EndOfScript is false for files that contained comments, so the game does not close the block at the end of the file.
        const auto [condition, menuCount] =
            GENERATE(std::pair<std::string, unsigned>{"#ifndef NOT_DEFINED", 1u}, std::pair<std::string, unsigned>{"#if 0", 0u});

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/leak.inc", condition + " // comment\n#define MENU_NAME \"leaked\"\n");
        test.m_search_path.AddFileData("ui/leak.menu",
                                       "{\n"
                                       "#include \"ui/leak.inc\"\n"
                                       "menuDef { name MENU_NAME }\n"
                                       "}\n");

        const auto* menuList = test.Load("ui/leak.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == menuCount);
        if (menuCount > 0)
            CHECK(menuList->Asset()->menus[0]->window.name == "leaked"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on closing a conditional block an included file with comments left open", "[t5][menu][assetloader]")
    {
        // The block still belongs to the freed file, so the including file cannot close it.
        // Whether a file included later can close it depends on where the game puts that file in memory.
        const auto [menuText, otherText] =
            GENERATE(std::pair<std::string, std::string>{"#include \"ui/leak.inc\"\n#endif\n{ }\n", ""},
                     std::pair<std::string, std::string>{"#include \"ui/leak.inc\"\n#include \"ui/other.inc\"\n{ }\n", "#endif\n"},
                     std::pair<std::string, std::string>{"#include \"ui/leak.inc\"\n#include \"ui/other.inc\"\n{ }\n", "#define OTHER\n"});

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/leak.inc", "#ifndef NOT_DEFINED // comment\n");
        test.m_search_path.AddFileData("ui/other.inc", otherText);
        test.m_search_path.AddFileData("ui/leak.menu", menuText);

        CHECK_FALSE(test.Load("ui/leak.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Included files cannot end conditional blocks of the including file", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/endif.inc", "#endif\n");
        test.m_search_path.AddFileData("ui/misplaced.menu",
                                       "#if 1\n"
                                       "#include \"ui/endif.inc\"\n"
                                       "{ menuDef { name \"misplaced\" } }\n");

        CHECK_FALSE(test.Load("ui/misplaced.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Menu lists do not read past their closing brace", "[t5][menu][assetloader]")
    {
        // Like Com_Parse in UI_LoadMenus_LoadObj, malformed text after the list is never read
        const std::string tail = GENERATE("} \"stray", "} /* unclosed comment", "}");

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{\n    loadMenu { \"ui/a.menu\" }\n" + tail + "\n");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
    }

    TEST_CASE("LoaderMenuListT5: Fails on tokens longer than the game supports", "[t5][menu][assetloader]")
    {
        // Like PS_ReadString, PS_ReadName and PS_ReadNumber with their MAX_TOKEN of 1024
        const auto [menuText, loads] =
            GENERATE(std::pair<std::string, bool>{"menuDef { name \"" + std::string(1020, 'a') + "\" }", true},
                     std::pair<std::string, bool>{"menuDef { name \"" + std::string(1021, 'a') + "\" }", false},
                     std::pair<std::string, bool>{"menuDef { name \"" + std::string(600, 'a') + "\" \"" + std::string(600, 'a') + "\" }", false},
                     std::pair<std::string, bool>{"menuDef { name " + std::string(1023, 'a') + " }", true},
                     std::pair<std::string, bool>{"menuDef { name " + std::string(1024, 'a') + " }", false},
                     std::pair<std::string, bool>{"menuDef { name \"a\" rect " + std::string(1023, '1') + " 0 1 1 }", false});

        MenuTestContext test;
        CHECK((test.LoadSingleMenu(menuText) != nullptr) == loads);
    }

    TEST_CASE("LoaderMenuListT5: Text after includes is read in order even when it includes again", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/c.inc", "{ menuDef { name \"from_c\" } }\n");
        test.m_search_path.AddFileData("ui/b.inc", "#include \"ui/c.inc\" { menuDef { name \"from_b\" } }\n");
        test.m_search_path.AddFileData("ui/d.inc", "#define D_NAME \"from_d\"\n");
        test.m_search_path.AddFileData("ui/e.inc", "#define E_NAME \"from_e\"\n");
        test.m_search_path.AddFileData("ui/nested.menu",
                                       "#include \"ui/b.inc\" { menuDef { name \"from_a\" } }\n"
                                       "#include \"ui/d.inc\"\n#include \"ui/e.inc\"\n"
                                       "{ menuDef { name D_NAME } menuDef { name E_NAME } }");

        const auto* menuList = test.Load("ui/nested.menu");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 5);
        CHECK(menuList->Asset()->menus[0]->window.name == "from_c"s);
        CHECK(menuList->Asset()->menus[1]->window.name == "from_b"s);
        CHECK(menuList->Asset()->menus[2]->window.name == "from_a"s);
        CHECK(menuList->Asset()->menus[3]->window.name == "from_d"s);
        CHECK(menuList->Asset()->menus[4]->window.name == "from_e"s);
    }

    TEST_CASE("LoaderMenuListT5: Fails on definitions and macro usages that the end of the file cuts off", "[t5][menu][assetloader]")
    {
        // The files do not end with a newline, so the input ends right after the last line
        const auto [menuText, includeText] =
            GENERATE(std::pair<std::string, std::string>{"#define F(x) x\nmenuDef { name \"ok\" }\nF(1", ""},
                     std::pair<std::string, std::string>{"#define F(x) x\nmenuDef { name \"ok\" }\nF", ""},
                     std::pair<std::string, std::string>{"menuDef { name \"ok\" }\n#define F(a \\", ""},
                     std::pair<std::string, std::string>{"menuDef { name \"ok\" }\n#define SELF SELF \\", ""},
                     std::pair<std::string, std::string>{"#include \"ui/f.inc\" menuDef { name \"ok\" } F", "#define F(x) x\n"});

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/f.inc", includeText);
        test.m_search_path.AddFileData("ui/cut.menu", "{\n" + menuText);
        CHECK_FALSE(test.Load("ui/cut.menu"));
    }

    TEST_CASE("LoaderMenuListT5: Menu lists open menu files with the names the game's file system opens", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"/ui/a.menu\" } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);

        MenuTestContext failing;
        failing.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/../ui/a.menu\" } }");
        failing.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        failing.m_search_path.AddFileData("ui/../ui/a.menu", "{ menuDef { name \"a\" } }");
        CHECK_FALSE(failing.Load("ui/list.txt"));
    }

    TEST_CASE("LoaderMenuListT5: Menu lists and menu files of the zone are opened like the game's file system opens them", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/a.menu\" } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/direct.menu", "{ menuDef { name \"direct\" } }");

        const auto* menuList = test.Load("/ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 1);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);

        const auto* direct = test.Load("/ui/direct.menu");
        REQUIRE(direct);
        REQUIRE(direct->Asset()->menuCount == 1);
        CHECK(direct->Asset()->menus[0]->window.name == "direct"s);
    }

    TEST_CASE("LoaderMenuListT5: Menu lists read tokens like Com_Parse", "[t5][menu][assetloader]")
    {
        // Strings unescape \" and \\, and tokens without quotes end only at white space
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui\\\\a.menu\" ui/b.menu } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"b\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        REQUIRE(menuList->Asset()->menuCount == 2);
        CHECK(menuList->Asset()->menus[0]->window.name == "a"s);
        CHECK(menuList->Asset()->menus[1]->window.name == "b"s);
    }

    TEST_CASE("LoaderMenuListT5: Braces and quotes without white space are part of a menu list token", "[t5][menu][assetloader]")
    {
        // The token after loadMenu is {"ui/a.menu"}, which starts with "{" like Load_Menu expects. The following "}" ends the block.
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu {\"ui/a.menu\"} }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        CHECK(menuList->Asset()->menuCount == 0);
    }

    TEST_CASE("LoaderMenuListT5: Menu lists end at an empty string and at tokens starting with a closing brace", "[t5][menu][assetloader]")
    {
        const std::string listText = GENERATE("{ \"\" loadMenu { \"ui/b.menu\" } }", "{ }x loadMenu { \"ui/b.menu\" } }");

        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", listText);
        test.m_search_path.AddFileData("ui/b.menu", "{ menuDef { name \"b\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        CHECK(menuList->Asset()->menuCount == 0);
    }

    TEST_CASE("LoaderMenuListT5: Fails on an empty string inside of a loadMenu block", "[t5][menu][assetloader]")
    {
        // Load_Menu stops at the empty string, and with it the whole menu list
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{ loadMenu { \"ui/a.menu\" \"\" \"ui/a.menu\" } }");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        CHECK_FALSE(test.Load("ui/list.txt"));
    }

    TEST_CASE("LoaderMenuListT5: Block comments of menu lists keep their newlines", "[t5][menu][assetloader]")
    {
        // Like Com_Compress, "load/*\n*/Menu" stays two tokens, so nothing is loaded
        MenuTestContext test;
        test.m_search_path.AddFileData("ui/list.txt", "{\n    load/*\n*/Menu { \"ui/a.menu\" }\n}\n");
        test.m_search_path.AddFileData("ui/a.menu", "{ menuDef { name \"a\" } }");

        const auto* menuList = test.Load("ui/list.txt");
        REQUIRE(menuList);
        CHECK(menuList->Asset()->menuCount == 0);
    }

    TEST_CASE("LoaderMenuListT5: Remembers the localized strings that menus refer to", "[t5][menu][assetloader]")
    {
        MenuTestContext test;
        REQUIRE(test.LoadSingleItem("type 1\n"
                                    "text \"@MOD_HELLO\"\n"
                                    "action { setdvar ui_text \"@MOD_ACTION\"; setdvar ui_empty \"@\" }"));

        const auto& references = test.m_context.GetZoneAssetCreationState<LocalizeReferenceZoneState>().m_references;
        REQUIRE(references.contains("MOD_HELLO"));
        CHECK(references.at("MOD_HELLO").starts_with("ui/single.menu:"));
        CHECK(references.contains("MOD_ACTION"));

        // A lone '@' refers to nothing
        CHECK_FALSE(references.contains(""));
    }
} // namespace
