#include "Game/T5/GameT5.h"
#include "Game/T5/Menu/LoaderMenuListT5.h"
#include "Game/T5/Menu/MenuFileParserT5.h"
#include "SearchPath/MockSearchPath.h"
#include "Utils/MemoryManager.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <cstring>
#include <functional>
#include <set>
#include <string>
#include <vector>

using namespace T5;
using namespace std::literals;

namespace
{
    class KeywordTestContext
    {
    public:
        KeywordTestContext()
            : m_zone("MockZone", 0, GameId::T5, GamePlatform::PC),
              m_creators(m_zone),
              m_context(m_zone, &m_creators, &m_ignored_assets),
              m_loader(menu::CreateMenuListLoaderT5(m_memory, m_search_path))
        {
            m_material = m_memory.Alloc<Material>();
            m_material->info.name = m_memory.Dup("white");
            m_context.AddAsset<AssetMaterial>("white", m_material);
            m_search_path.AddFileData("ui/keyword.txt", "file text");
        }

        const menuDef_t* LoadMenu(const std::string& menuBody)
        {
            m_search_path.AddFileData("ui/keyword.menu", "{\nmenuDef\n{\nname \"keyword\"\n" + menuBody + "\n}\n}\n");
            const auto result = m_loader->CreateAsset("ui/keyword.menu", m_context);
            if (!result.HasBeenSuccessful())
                return nullptr;

            const auto* menuList = static_cast<XAssetInfo<MenuList>*>(result.GetAssetInfo())->Asset();
            return menuList->menuCount == 1 ? menuList->menus[0] : nullptr;
        }

        const itemDef_s* LoadItem(const std::string& itemBody)
        {
            const auto* menu = LoadMenu("itemDef\n{\n" + itemBody + "\n}");
            return menu && menu->itemCount == 1 ? menu->items[0] : nullptr;
        }

        MockSearchPath m_search_path;
        Zone m_zone;
        MemoryManager m_memory;
        AssetCreatorCollection m_creators;
        IgnoredAssetLookup m_ignored_assets;
        AssetCreationContext m_context;
        std::unique_ptr<AssetCreator<AssetMenuList>> m_loader;
        Material* m_material;
    };

    bool HasHandler(const GenericEventHandler* handler, const char* name)
    {
        for (; handler; handler = handler->next)
        {
            if (handler->name && std::strcmp(handler->name, name) == 0 && handler->eventScript)
                return true;
        }

        return false;
    }

    bool IsColor(const float (&color)[4])
    {
        return color[0] == Catch::Approx(0.1f) && color[1] == Catch::Approx(0.2f) && color[2] == Catch::Approx(0.3f) && color[3] == Catch::Approx(0.4f);
    }

    const textDef_s* Text(const itemDef_s& item)
    {
        return item.typeData.textDef;
    }

    const focusItemDef_s* Focus(const itemDef_s& item)
    {
        return item.typeData.textDef ? item.typeData.textDef->textTypeData.focusItemDef : nullptr;
    }

    const listBoxDef_s* ListBox(const itemDef_s& item)
    {
        const auto* focus = Focus(item);
        return focus ? focus->focusTypeData.listBox : nullptr;
    }

    const editFieldDef_s* EditField(const itemDef_s& item)
    {
        const auto* focus = Focus(item);
        return focus ? focus->focusTypeData.editField : nullptr;
    }

    const multiDef_s* Multi(const itemDef_s& item)
    {
        const auto* focus = Focus(item);
        return focus ? focus->focusTypeData.multi : nullptr;
    }

    constexpr auto COLOR = " 0.1 0.2 0.3 0.4";

    struct MenuKeywordCase
    {
        std::string m_keyword;
        std::string m_text;
        std::function<bool(const menuDef_t& menu)> m_check;
    };

    struct ItemKeywordCase
    {
        std::string m_keyword;
        std::string m_text;
        std::function<bool(const itemDef_s& item)> m_check;
    };

    const std::vector<MenuKeywordCase>& MenuCases()
    {
        static const std::vector<MenuKeywordCase> CASES{
            {"name",
             "name \"Mixed_Case\"",             [](const menuDef_t& m)
             {
                 return m.window.name == "mixed_case"s;
             }            },
            {"fullscreen",
             "fullscreen 1",                    [](const menuDef_t& m)
             {
                 return m.fullScreen == 1;
             }                   },
            {"rect",
             "rect 10 20 30 40",                [](const menuDef_t& m)
             {
                 return m.initialRectInfo.x == 10.0f && m.initialRectInfo.h == 40.0f;
             }               },
            {"style",
             "style 1",                         [](const menuDef_t& m)
             {
                 return m.window.style == 1;
             }                        },
            {"visible",
             "visible 1",                       [](const menuDef_t& m)
             {
                 return (m.window.dynamicFlags[0] & 0x4) != 0;
             }                      },
            {"visibilitybits",
             "visibilityBits bits( 3 )",        [](const menuDef_t& m)
             {
                 return m.showBits == 8u;
             }       },
            {"onopen",
             "onOpen { play \"a\"; }",          [](const menuDef_t& m)
             {
                 return HasHandler(m.onEvent, "onOpen");
             }         },
            {"onfocus",
             "onFocus { play \"a\"; }",         [](const menuDef_t& m)
             {
                 return HasHandler(m.onEvent, "onFocus");
             }        },
            {"leavefocus",
             "leaveFocus { play \"a\"; }",      [](const menuDef_t& m)
             {
                 return HasHandler(m.onEvent, "leaveFocus");
             }     },
            {"onclose",
             "onClose { play \"a\"; }",         [](const menuDef_t& m)
             {
                 return HasHandler(m.onEvent, "onClose");
             }        },
            {"onesc",
             "onEsc { play \"a\"; }",           [](const menuDef_t& m)
             {
                 return HasHandler(m.onEvent, "onESC");
             }          },
            {"border",
             "border 1",                        [](const menuDef_t& m)
             {
                 return m.window.border == 1;
             }                       },
            {"bordersize",
             "borderSize 2.5",                  [](const menuDef_t& m)
             {
                 return m.window.borderSize == 2.5f;
             }                 },
            {"backcolor",
             "backColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.window.backColor);
             }                                               },
            {"forecolor",
             "foreColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.window.foreColor) && (m.window.dynamicFlags[0] & 0x10000);
             }                                               },
            {"bordercolor",
             "borderColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.window.borderColor);
             }                                               },
            {"focuscolor",
             "focusColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.focusColor);
             }                                               },
            {"disablecolor",
             "disableColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.disableColor);
             }                                               },
            {"outlinecolor",
             "outlineColor"s + COLOR,
             [](const menuDef_t& m)
             {
                 return IsColor(m.window.outlineColor);
             }                                               },
            {"background",
             "background \"white\"",            [](const menuDef_t& m)
             {
                 return m.window.background != nullptr;
             }           },
            {"ownerdraw",
             "ownerDraw 5",                     [](const menuDef_t& m)
             {
                 return m.window.ownerDraw == 5;
             }                    },
            {"ownerdrawflag",
             "ownerDrawFlag 4 ownerDrawFlag 1", [](const menuDef_t& m)
             {
                 return m.window.ownerDrawFlags == 5;
             }},
            {"outofboundsclick",
             "outOfBoundsClick",                [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x2000000) != 0;
             }               },
            {"soundloop",
             "soundLoop \"music\"",             [](const menuDef_t& m)
             {
                 return m.soundName == "music"s;
             }            },
            {"itemdef",
             "itemDef { type 1 }",              [](const menuDef_t& m)
             {
                 return m.itemCount == 1;
             }             },
            {"exp",
             "exp rect X ( 1 + 2 )",            [](const menuDef_t& m)
             {
                 return m.rectXExp.numRpn > 0;
             }           },
            {"popup",
             "popup",                           [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x1000000) != 0;
             }                          },
            {"fadeclamp",
             "fadeClamp 0.5",                   [](const menuDef_t& m)
             {
                 return m.fadeClamp == 0.5f;
             }                  },
            {"fadecycle",
             "fadeCycle 3",                     [](const menuDef_t& m)
             {
                 return m.fadeCycle == 3;
             }                    },
            {"fadeamount",
             "fadeAmount 0.25",                 [](const menuDef_t& m)
             {
                 return m.fadeAmount == 0.25f;
             }                },
            {"fadeinamount",
             "fadeInAmount 0.75",               [](const menuDef_t& m)
             {
                 return m.fadeInAmount == 0.75f;
             }              },
            {"execkey",
             "execKey \"b\" { play \"a\"; }",   [](const menuDef_t& m)
             {
                 return m.onKey && m.onKey->key == 'b' && m.onKey->keyScript;
             }  },
            {"execkeyint",
             "execKeyInt 13 { play \"a\"; }",   [](const menuDef_t& m)
             {
                 return m.onKey && m.onKey->key == 13 && m.onKey->keyScript;
             }  },
            {"blurworld",
             "blurWorld 2",                     [](const menuDef_t& m)
             {
                 return m.blurRadius == 2.0f;
             }                    },
            {"legacysplitscreenscale",
             "legacySplitScreenScale",          [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x4000000) != 0;
             }         },
            {"hiddenduringscope",
             "hiddenDuringScope",               [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x20000000) != 0;
             }              },
            {"hiddenduringflashbang",
             "hiddenDuringFlashbang",           [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x10000000) != 0;
             }          },
            {"hiddenduringui",
             "hiddenDuringUi",                  [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x40000000) != 0;
             }                 },
            {"allowedbinding",
             "allowedBinding \"+attack\"",      [](const menuDef_t& m)
             {
                 return m.allowedBinding == "+attack"s;
             }     },
            {"allowsignin",
             "allowSignIn",                     [](const menuDef_t& m)
             {
                 return (m.window.staticFlags & 0x8000000) != 0;
             }                    },
            {"ui3dwindowid",
             "ui3dWindowId 2",                  [](const menuDef_t& m)
             {
                 return m.ui3dWindowId == 2;
             }                 },
            {"priority",
             "priority 3",                      [](const menuDef_t& m)
             {
                 return m.priority == 3;
             }                     },
            {"openslidespeed",
             "openSlideSpeed 100",              [](const menuDef_t& m)
             {
                 return m.openSlideSpeed == 100;
             }             },
            {"closeslidespeed",
             "closeSlideSpeed 150",             [](const menuDef_t& m)
             {
                 return m.closeSlideSpeed == 150;
             }            },
            {"openslidedirection",
             "openSlideDirection 2",            [](const menuDef_t& m)
             {
                 return m.openSlideDirection == 2;
             }           },
            {"closeslidedirection",
             "closeSlideDirection 3",           [](const menuDef_t& m)
             {
                 return m.closeSlideDirection == 3;
             }          },
            {"openfadingtime",
             "openFadingTime 200",              [](const menuDef_t& m)
             {
                 return m.openFadingTime == 200;
             }             },
            {"closefadingtime",
             "closeFadingTime 250",             [](const menuDef_t& m)
             {
                 return m.closeFadingTime == 250;
             }            },
            {"control",
             "control 1",                       [](const menuDef_t& m)
             {
                 return m.control == 1;
             }                      },
            {"frame",
             "frame 4 0.5",                     [](const menuDef_t& m)
             {
                 return m.window.frameSize == 4.0f && m.window.frameTexSize == 0.5f && m.window.frameSides == -1;
             }                    },
        };

        return CASES;
    }

    const std::vector<ItemKeywordCase>& ItemCases()
    {
        static const std::vector<ItemKeywordCase> CASES{
            {"name",
             "name \"Item\"",                                                                    [](const itemDef_s& i)
             {
                 return i.window.name == "Item"s;
             }                                                                   },
            {"text",
             "type 1\ntext \"@MENU_TEXT\"",                                                      [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->text == "@MENU_TEXT"s;
             }                                                     },
            {"textfile",
             "type 1\ntextfile \"ui/keyword.txt\"",                                              [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->text == "file text"s;
             }                                             },
            {"textsavegame",
             "type 1\ntextSaveGame",                                                             [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->text == "savegameinfo"s && (Text(i)->itemFlags & 1);
             }                                                            },
            {"textcinematicsubtitle",
             "type 1\ntextCinematicSubtitle",                                                    [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->text == "cinematicsubtitle"s && (Text(i)->itemFlags & 2);
             }                                                   },
            {"group",
             "group \"grp\"",                                                                    [](const itemDef_s& i)
             {
                 return i.window.group == "grp"s;
             }                                                                   },
            {"rect",
             "rect 1 2 3 4 1 2",                                                                 [](const itemDef_s& i)
             {
                 return i.window.rectClient.y == 2.0f && i.window.rectClient.horzAlign == 1 && i.window.rectClient.vertAlign == 2;
             }                                                                },
            {"origin",
             "rect 1 2 3 4\norigin 10 20",                                                       [](const itemDef_s& i)
             {
                 return i.window.rectClient.x == 11.0f && i.window.rectClient.y == 22.0f;
             }                                                      },
            {"style",
             "style 2",                                                                          [](const itemDef_s& i)
             {
                 return i.window.style == 2;
             }                                                                         },
            {"decoration",
             "decoration",                                                                       [](const itemDef_s& i)
             {
                 return (i.window.staticFlags & 0x100000) != 0;
             }                                                                      },
            {"notselectable",
             "type 4\nnotSelectable",                                                            [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->notselectable == 1;
             }                                                           },
            {"noscrollbars",
             "type 4\nnoScrollBars",                                                             [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->noScrollBars == 1;
             }                                                            },
            {"modal",
             "modal",                                                                            [](const itemDef_s& i)
             {
                 return i.window.modal == 1;
             }                                                                           },
            {"frame",
             "frame 2 0.25 1 4",                                                                 [](const itemDef_s& i)
             {
                 return i.window.frameSize == 2.0f && i.window.frameSides == 5;
             }                                                                },
            {"noblinkinghighlight",
             "type 4\nnoBlinkingHighlight",                                                      [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->noBlinkingHighlight == 1;
             }                                                     },
            {"usepaging",
             "type 4\nusePaging",                                                                [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->usePaging == 1;
             }                                                               },
            {"autowrapped",
             "autoWrapped",                                                                      [](const itemDef_s& i)
             {
                 return (i.window.staticFlags & 0x800000) != 0;
             }                                                                     },
            {"horizontalscroll",
             "horizontalScroll",                                                                 [](const itemDef_s& i)
             {
                 return (i.window.staticFlags & 0x200000) != 0;
             }                                                                },
            {"type",
             "type 3",                                                                           [](const itemDef_s& i)
             {
                 return i.type == 3 && i.dataType == 3 && Focus(i);
             }                                                                          },
            {"elementwidth",
             "type 4\nelementWidth 12",                                                          [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->elementWidth == 12.0f;
             }                                                         },
            {"elementheight",
             "type 4\nelementHeight 14",                                                         [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->elementHeight == 14.0f;
             }                                                        },
            {"feeder",
             "type 4\nfeeder 7",                                                                 [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->special == 7.0f;
             }                                                                },
            {"elementtype",
             "type 4\nelementType 1",                                                            [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->columnInfo[0].elementStyle == 1;
             }                                                           },
            {"columns",
             "type 4\ncolumns 1 5 40 10",                                                        [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->numColumns == 1 && ListBox(i)->columnInfo[0].rect.x == 5.0f;
             }                                                       },
            {"userarea",
             "type 4\nuserArea 1 1 2 3 4 5",                                                     [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->numColumns == 1 && ListBox(i)->columnInfo[0].rect.w == 3.0f && ListBox(i)->columnInfo[0].maxChars == 5;
             }                                                    },
            {"menuarea",
             "type 4\nmenuArea 3 1 0 0 10 10 8 0 0 0",                                           [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->maxRows == 3 && ListBox(i)->numColumns == 1 && ListBox(i)->rows;
             }                                          },
            {"menuitemsdef",
             "type 4\nmenuItemsDef { maxRows 2 menuColDef { type 0 rect 0 0 1 1 maxChars 4 } }", [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->maxRows == 2 && ListBox(i)->rows;
             }},
            {"border",
             "border 1",                                                                         [](const itemDef_s& i)
             {
                 return i.window.border == 1;
             }                                                                        },
            {"bordersize",
             "borderSize 1.5",                                                                   [](const itemDef_s& i)
             {
                 return i.window.borderSize == 1.5f;
             }                                                                  },
            {"visible",
             "visible when ( 1 )",                                                               [](const itemDef_s& i)
             {
                 return (i.window.dynamicFlags[0] & 0x4) && i.visibleExp.numRpn > 0;
             }                                                              },
            {"visibilitybits",
             "visibilityBits bits( !1 )",                                                        [](const itemDef_s& i)
             {
                 return i.hideBits == ~2ull;
             }                                                       },
            {"ownerdraw",
             "type 6\nownerDraw 9",                                                              [](const itemDef_s& i)
             {
                 return i.window.ownerDraw == 9;
             }                                                             },
            {"align",
             "type 1\nalign 2",                                                                  [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->alignment == 2;
             }                                                                 },
            {"textalign",
             "type 1\ntextAlign 6",                                                              [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textAlignMode == 6;
             }                                                             },
            {"textalignx",
             "type 1\ntextAlignX 3",                                                             [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textalignx == 3.0f;
             }                                                            },
            {"textaligny",
             "type 1\ntextAlignY 4",                                                             [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textaligny == 4.0f;
             }                                                            },
            {"textscale",
             "type 1\ntextScale 0.4",                                                            [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textscale == Catch::Approx(0.4f);
             }                                                           },
            {"textstyle",
             "type 1\ntextStyle 3",                                                              [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textStyle == 3;
             }                                                             },
            {"textfont",
             "type 1\ntextFont 2",                                                               [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->fontEnum == 2;
             }                                                              },
            {"backcolor",
             "backColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return IsColor(i.window.backColor);
             }                                                                                                },
            {"forecolor",
             "foreColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return IsColor(i.window.foreColor) && (i.window.dynamicFlags[0] & 0x10000);
             }                                                                                                },
            {"bordercolor",
             "borderColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return IsColor(i.window.borderColor);
             }                                                                                                },
            {"outlinecolor",
             "outlineColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return IsColor(i.window.outlineColor);
             }                                                                                                },
            {"rotation",
             "rotation 45",                                                                      [](const itemDef_s& i)
             {
                 return i.window.rotation == 45.0f;
             }                                                                     },
            {"background",
             "background \"white\"",                                                             [](const itemDef_s& i)
             {
                 return i.window.background != nullptr;
             }                                                            },
            {"onfocus",
             "onFocus { play \"a\"; }",                                                          [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "onFocus");
             }                                                         },
            {"leavefocus",
             "leaveFocus { play \"a\"; }",                                                       [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "leaveFocus");
             }                                                      },
            {"mouseenter",
             "type 3\nmouseEnter { play \"a\"; }",                                               [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->mouseEnter;
             }                                              },
            {"mouseexit",
             "type 3\nmouseExit { play \"a\"; }",                                                [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->mouseExit;
             }                                               },
            {"mouseentertext",
             "type 3\nmouseEnterText { play \"a\"; }",                                           [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->mouseEnterText;
             }                                          },
            {"mouseexittext",
             "type 3\nmouseExitText { play \"a\"; }",                                            [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->mouseExitText;
             }                                           },
            {"action",
             "action { play \"a\"; }",                                                           [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "action");
             }                                                          },
            {"accept",
             "accept { play \"a\"; }",                                                           [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "onAccept");
             }                                                          },
            {"special",
             "type 4\nspecial 6",                                                                [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->special == 6.0f;
             }                                                               },
            {"dvar",
             "type 5\ndvar \"test_dvar\"",                                                       [](const itemDef_s& i)
             {
                 return i.dvar == "test_dvar"s && EditField(i) && EditField(i)->minVal == -1.0f;
             }                                                      },
            {"maxchars",
             "type 5\nmaxChars 12",                                                              [](const itemDef_s& i)
             {
                 return EditField(i) && EditField(i)->maxChars == 12;
             }                                                             },
            {"maxcharsgotonext",
             "type 5\nmaxCharsGotoNext",                                                         [](const itemDef_s& i)
             {
                 return EditField(i) && EditField(i)->maxCharsGotoNext == 1;
             }                                                        },
            {"maxpaintchars",
             "type 5\nmaxPaintChars 20",                                                         [](const itemDef_s& i)
             {
                 return EditField(i) && EditField(i)->maxPaintChars == 20;
             }                                                        },
            {"focussound",
             "focusSound { play \"a\"; }",                                                       [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "focusSound");
             }                                                      },
            {"dvarfloat",
             "type 8\ndvarFloat \"test\" 1 0 2",                                                 [](const itemDef_s& i)
             {
                 return i.dvar == "test"s && EditField(i) && EditField(i)->defVal == 1.0f && EditField(i)->maxVal == 2.0f;
             }                                                },
            {"dvarstrlist",
             "type 10\ndvarStrList { \"A\"; \"a\" }",                                            [](const itemDef_s& i)
             {
                 return Multi(i) && Multi(i)->count == 1 && Multi(i)->strDef == 1 && Multi(i)->dvarStr[0] == "a"s;
             }                                           },
            {"dvarfloatlist",
             "type 10\ndvarFloatList { \"A\" 1 }",                                               [](const itemDef_s& i)
             {
                 return Multi(i) && Multi(i)->count == 1 && Multi(i)->strDef == 0;
             }                                              },
            {"dvarenumlist",
             "type 11\ndvarEnumList \"test_enum\"",                                              [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->focusTypeData.enumDvar && Focus(i)->focusTypeData.enumDvar->enumDvarName == "test_enum"s;
             }                                             },
            {"actiononenterpressonly",
             "type 10\nactionOnEnterPressOnly",                                                  [](const itemDef_s& i)
             {
                 return Multi(i) && Multi(i)->actionOnEnterPressOnly == 1;
             }                                                 },
            {"ownerdrawflag",
             "ownerDrawFlag 2 ownerDrawFlag 8",                                                  [](const itemDef_s& i)
             {
                 return i.window.ownerDrawFlags == 10;
             }                                                 },
            {"enabledvar",
             "enableDvar { \"a\" }",                                                             [](const itemDef_s& i)
             {
                 return i.enableDvar && (i.dvarFlags & 0x1);
             }                                                            },
            {"dvartest",
             "dvarTest \"test\"",                                                                [](const itemDef_s& i)
             {
                 return i.dvarTest == "test"s;
             }                                                               },
            {"disabledvar",
             "disableDvar { \"a\" }",                                                            [](const itemDef_s& i)
             {
                 return i.enableDvar && (i.dvarFlags & 0x2);
             }                                                           },
            {"showdvar",
             "showDvar { \"a\" }",                                                               [](const itemDef_s& i)
             {
                 return i.enableDvar && (i.dvarFlags & 0x4);
             }                                                              },
            {"hidedvar",
             "hideDvar { \"a\" }",                                                               [](const itemDef_s& i)
             {
                 return i.enableDvar && (i.dvarFlags & 0x8);
             }                                                              },
            {"focusdvar",
             "focusDvar { \"a\" }",                                                              [](const itemDef_s& i)
             {
                 return i.enableDvar && (i.dvarFlags & 0x10);
             }                                                             },
            {"doubleclick",
             "type 4\ndoubleClick { play \"a\"; }",                                              [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "doubleClick");
             }                                             },
            {"rightclick",
             "type 4\nrightClick { play \"a\"; }",                                               [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "RightClick");
             }                                              },
            {"execkey",
             "type 3\nexecKey \"c\" { play \"a\"; }",                                            [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->onKey && Focus(i)->onKey->key == 'c';
             }                                           },
            {"execkeyint",
             "type 3\nexecKeyInt 27 { play \"a\"; }",                                            [](const itemDef_s& i)
             {
                 return Focus(i) && Focus(i)->onKey && Focus(i)->onKey->key == 27;
             }                                           },
            {"onevent",
             "onEvent \"custom\" { play \"a\"; }",                                               [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "custom");
             }                                              },
            {"exp",
             "type 1\nexp text ( \"a\" )",                                                       [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textExpData && Text(i)->textExpData->textExp.numRpn > 0;
             }                                                      },
            {"gamemsgwindowindex",
             "type 15\ngameMsgWindowIndex 2",                                                    [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textTypeData.gameMsgDef && Text(i)->textTypeData.gameMsgDef->gameMsgWindowIndex == 2;
             }                                                   },
            {"gamemsgwindowmode",
             "type 15\ngameMsgWindowMode 1",                                                     [](const itemDef_s& i)
             {
                 return Text(i) && Text(i)->textTypeData.gameMsgDef && Text(i)->textTypeData.gameMsgDef->gameMsgWindowMode == 1;
             }                                                    },
            {"selectborder",
             "type 4\nselectBorder"s + COLOR,
             [](const itemDef_s& i)
             {
                 return ListBox(i) && IsColor(ListBox(i)->selectBorder);
             }                                                                                                },
            {"elementhighlightcolor",
             "type 4\nelementHighlightColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return ListBox(i) && IsColor(ListBox(i)->elementHighlightColor);
             }                                                                                                },
            {"elementbackgroundcolor",
             "type 4\nelementBackgroundColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return ListBox(i) && IsColor(ListBox(i)->elementBackgroundColor);
             }                                                                                                },
            {"disablecolor",
             "type 4\ndisableColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return ListBox(i) && IsColor(ListBox(i)->disableColor);
             }                                                                                                },
            {"focuscolor",
             "type 4\nfocusColor"s + COLOR,
             [](const itemDef_s& i)
             {
                 return ListBox(i) && IsColor(ListBox(i)->focusColor);
             }                                                                                                },
            // The engine reads the material name of selectIcon but never assigns it
            {"selecticon",
             "type 4\nselectIcon \"white\"",                                                     [](const itemDef_s& i)
             {
                 return ListBox(i) && !ListBox(i)->selectIcon;
             }                                                    },
            {"backgrounditemlistbox",
             "type 4\nbackgroundItemListbox \"white\"",                                          [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->backgroundItemListbox;
             }                                         },
            {"highlighttexture",
             "type 4\nhighlightTexture \"white\"",                                               [](const itemDef_s& i)
             {
                 return ListBox(i) && ListBox(i)->highlightTexture;
             }                                              },
            {"onlistboxselectionchange",
             "type 4\nonListboxSelectionChange { play \"a\"; }",                                 [](const itemDef_s& i)
             {
                 return HasHandler(i.onEvent, "onListboxSelectionChange");
             }                                },
            {"ui3dwindowid",
             "ui3dWindowId 4",                                                                   [](const itemDef_s& i)
             {
                 return i.ui3dWindowId == 4;
             }                                                                  },
            // The first state is the default state the game adds
            {"state",
             "type 1\nstate { name \"big\" rect 0 0 5 5 }",                                      [](const itemDef_s& i)
             {
                 return i.animInfo && i.animInfo->animStateCount == 2 && i.animInfo->animStates[1]->rectClient.w == 5.0f;
             }                                     },
            {"onenter",
             "type 1\nstate { name \"big\" onEnter { play \"a\"; } }",                           [](const itemDef_s& i)
             {
                 return i.animInfo && i.animInfo->animStateCount == 2 && HasHandler(i.animInfo->animStates[1]->onEvent, "onEnter");
             }                          },
        };

        return CASES;
    }
} // namespace

namespace test::game::t5::menu
{
    TEST_CASE("MenuKeywordsT5: Every menu keyword of the parser is tested", "[t5][menu][keywords]")
    {
        std::set<std::string> tested;
        for (const auto& keywordCase : MenuCases())
            tested.emplace(keywordCase.m_keyword);

        for (const auto& [keyword, func] : ::menu::t5::parser::MenuFileParser::MenuKeywords())
        {
            INFO(keyword);
            CHECK(tested.contains(keyword));
        }

        CHECK(tested.size() == ::menu::t5::parser::MenuFileParser::MenuKeywords().size());
    }

    TEST_CASE("MenuKeywordsT5: Every item keyword of the parser is tested", "[t5][menu][keywords]")
    {
        std::set<std::string> tested;
        for (const auto& keywordCase : ItemCases())
            tested.emplace(keywordCase.m_keyword);

        for (const auto& [keyword, func] : ::menu::t5::parser::MenuFileParser::ItemKeywords())
        {
            INFO(keyword);
            CHECK(tested.contains(keyword));
        }

        CHECK(tested.size() == ::menu::t5::parser::MenuFileParser::ItemKeywords().size());
    }

    TEST_CASE("MenuKeywordsT5: Menu keywords set their values", "[t5][menu][keywords]")
    {
        for (const auto& keywordCase : MenuCases())
        {
            INFO(keywordCase.m_keyword);
            KeywordTestContext test;
            const auto* menu = test.LoadMenu(keywordCase.m_text);
            CHECK(menu);
            if (menu)
                CHECK(keywordCase.m_check(*menu));
        }
    }

    TEST_CASE("MenuKeywordsT5: Item keywords set their values", "[t5][menu][keywords]")
    {
        for (const auto& keywordCase : ItemCases())
        {
            INFO(keywordCase.m_keyword);
            KeywordTestContext test;
            const auto* item = test.LoadItem(keywordCase.m_text);
            CHECK(item);
            if (item)
                CHECK(keywordCase.m_check(*item));
        }
    }

    TEST_CASE("MenuKeywordsT5: Keywords are case insensitive", "[t5][menu][keywords]")
    {
        KeywordTestContext test;
        const auto* menu = test.LoadMenu("FULLSCREEN 1\nItemDef { TYPE 1 TextScale 0.25 }");
        REQUIRE(menu);
        CHECK(menu->fullScreen == 1);
        REQUIRE(menu->itemCount == 1);
        REQUIRE(menu->items[0]->typeData.textDef);
        CHECK(menu->items[0]->typeData.textDef->textscale == Catch::Approx(0.25f));
    }

    TEST_CASE("MenuKeywordsT5: Fails on keywords that do not fit the item type", "[t5][menu][keywords]")
    {
        const auto text = GENERATE(
            "type 1\nelementWidth 10", "type 3\nmaxChars 4", "type 1\ndvarStrList { \"a\" \"b\" }", "type 1\ngameMsgWindowIndex 1", "type 2\ntextScale 1");

        KeywordTestContext test;
        CHECK_FALSE(test.LoadItem(text));
    }
} // namespace test::game::t5::menu
