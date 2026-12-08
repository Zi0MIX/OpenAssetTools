#include "MenuFileParserT5.h"
#include "Utils/Logging/Log.h"
#include "Utils/StringUtils.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <format>
#include <limits>
#include <optional>
#include <string>

using namespace T5;

namespace menu::t5::parser
{
    void MenuFileParser::InitMenu(menuDef_t& menu) const
    {
        menu = {};
        menu.cursorItem[0] = -1;
        menu.fadeAmount = m_load_state.m_global_values.m_fade_amount;
        menu.fadeInAmount = m_load_state.m_global_values.m_fade_in_amount;
        menu.fadeClamp = m_load_state.m_global_values.m_fade_clamp;
        menu.fadeCycle = m_load_state.m_global_values.m_fade_cycle;
        menu.imageTrack = 0;
        menu.ui3dWindowId = -1;
        menu.priority = 2;
        menu.openSlideSpeed = -1;
        menu.closeSlideSpeed = -1;
        menu.openSlideDirection = -1;
        menu.closeSlideDirection = -1;
        menu.openFadingTime = -1;
        menu.closeFadingTime = -1;
        menu.slideTimeCounter = -1;
        menu.fadeTimeCounter = -1;
        menu.showBits = 0;
        menu.hideBits = std::numeric_limits<uint64_t>::max();
        WindowInit(menu.window);
    }

    bool MenuFileParser::ParseMenuDef(std::vector<ParsedMenu>& menus)
    {
        auto* menu = m_memory.Alloc<menuDef_t>();
        InitMenu(*menu);

        m_current_items.clear();
        m_current_dependencies.clear();
        m_current_dependency_set.clear();

        if (!ParseMenuBody(*menu))
            return false;

        if (!menu->window.name)
        {
            Error("menu has no name");
            return false;
        }

        // Menu_PostParse
        menu->itemCount = static_cast<int>(m_current_items.size());
        if (!m_current_items.empty())
        {
            menu->items = m_memory.Alloc<itemDef_s*>(m_current_items.size());
            std::ranges::copy(m_current_items, menu->items);
        }

        if (menu->fullScreen)
        {
            menu->window.rect.x = 0.0f;
            menu->window.rect.y = 0.0f;
            menu->window.rect.w = 640.0f;
            menu->window.rect.h = 480.0f;
        }

        UpdateMenuPosition(*menu);

        menus.emplace_back(ParsedMenu{.m_menu = menu, .m_dependencies = std::move(m_current_dependencies)});
        m_current_dependencies = {};
        m_current_dependency_set.clear();
        return true;
    }

    void MenuFileParser::UpdateMenuPosition(menuDef_t& menu)
    {
        auto x = menu.window.rect.x;
        auto y = menu.window.rect.y;
        if (menu.window.border)
        {
            x += menu.window.borderSize;
            y += menu.window.borderSize;
        }

        for (auto i = 0; i < menu.itemCount; i++)
        {
            auto& item = *menu.items[i];
            auto itemX = x;
            auto itemY = y;
            if (item.window.border)
            {
                itemX += item.window.borderSize;
                itemY += item.window.borderSize;
            }

            item.window.rect = item.window.rectClient;
            item.window.rect.x += itemX;
            item.window.rect.y += itemY;
            if (!item.window.rect.horzAlign && !item.window.rect.vertAlign)
            {
                item.window.rect.horzAlign = menu.window.rect.horzAlign;
                item.window.rect.vertAlign = menu.window.rect.vertAlign;
            }

            if (IsTextDefType(item.dataType) && item.typeData.textDef)
            {
                auto& textRect = item.typeData.textDef->textRect[0];
                textRect.w = 0.0f;
                textRect.h = 0.0f;
                textRect.horzAlign = 0;
                textRect.vertAlign = 0;
            }
        }
    }

    bool MenuFileParser::ParseMenuBody(menuDef_t& menu)
    {
        MenuToken token;
        if (!ReadToken(token) || FirstChar(token) != '{')
        {
            if (!m_precompiler.HasError())
                Error("expected '{' after menuDef");
            return false;
        }

        const auto& keywords = MenuKeywords();
        while (true)
        {
            if (!ReadToken(token))
            {
                Error("end of file inside menu");
                return false;
            }

            if (FirstChar(token) == '}')
                return true;

            if (FirstChar(token) == ';')
                continue;

            auto keyword = token.m_string;
            utils::MakeStringLowerCase(keyword);
            const auto foundKeyword = keywords.find(keyword);
            if (foundKeyword == keywords.end())
            {
                ErrorAndContinue(std::format("unknown menu keyword {}", token.m_string));
                continue;
            }

            if (!(this->*foundKeyword->second)(menu))
            {
                Error(std::format("couldn't parse menu keyword {}", token.m_string));
                return false;
            }
        }
    }

    bool MenuFileParser::MenuName(menuDef_t& menu)
    {
        if (!ParseString(menu.window.name))
            return false;

        auto* name = const_cast<char*>(menu.window.name);
        utils::MakeStringLowerCase(name);
        return true;
    }

    bool MenuFileParser::MenuFullscreen(menuDef_t& menu)
    {
        return ParseInt(menu.fullScreen);
    }

    bool MenuFileParser::MenuRect(menuDef_t& menu)
    {
        const auto result = ParseRect(menu.window.rect);
        menu.initialRectInfo = menu.window.rect;
        return result;
    }

    bool MenuFileParser::MenuStyle(menuDef_t& menu)
    {
        return ParseByte(menu.window.style);
    }

    bool MenuFileParser::MenuVisible(menuDef_t& menu)
    {
        return ParseVisible(menu.window, menu.visibleExp);
    }

    bool MenuFileParser::MenuVisibilityBits(menuDef_t& menu)
    {
        return ParseVisibilityBits(menu.window, menu.showBits, menu.hideBits);
    }

    bool MenuFileParser::MenuOnOpen(menuDef_t& menu)
    {
        return ParseEventHandler(menu.onEvent, "onOpen");
    }

    bool MenuFileParser::MenuOnFocus(menuDef_t& menu)
    {
        return ParseEventHandler(menu.onEvent, "onFocus");
    }

    bool MenuFileParser::MenuLeaveFocus(menuDef_t& menu)
    {
        return ParseEventHandler(menu.onEvent, "leaveFocus");
    }

    bool MenuFileParser::MenuOnClose(menuDef_t& menu)
    {
        return ParseEventHandler(menu.onEvent, "onClose");
    }

    bool MenuFileParser::MenuOnEsc(menuDef_t& menu)
    {
        return ParseEventHandler(menu.onEvent, "onESC");
    }

    bool MenuFileParser::MenuBorder(menuDef_t& menu)
    {
        return ParseByte(menu.window.border);
    }

    bool MenuFileParser::MenuBorderSize(menuDef_t& menu)
    {
        return ParseFloat(menu.window.borderSize);
    }

    bool MenuFileParser::MenuBackColor(menuDef_t& menu)
    {
        return ParseColor(menu.window.backColor);
    }

    bool MenuFileParser::MenuForeColor(menuDef_t& menu)
    {
        if (!ParseColor(menu.window.foreColor))
            return false;

        menu.window.dynamicFlags[0] |= WINDOW_FLAG_FORECOLOR_SET;
        return true;
    }

    bool MenuFileParser::MenuBorderColor(menuDef_t& menu)
    {
        return ParseColor(menu.window.borderColor);
    }

    bool MenuFileParser::MenuFocusColor(menuDef_t& menu)
    {
        return ParseColor(menu.focusColor);
    }

    bool MenuFileParser::MenuDisableColor(menuDef_t& menu)
    {
        return ParseColor(menu.disableColor);
    }

    bool MenuFileParser::MenuOutlineColor(menuDef_t& menu)
    {
        return ParseColor(menu.window.outlineColor);
    }

    bool MenuFileParser::MenuBackground(menuDef_t& menu)
    {
        return ParseMaterial(menu.window.background);
    }

    bool MenuFileParser::MenuOwnerDraw(menuDef_t& menu)
    {
        return ParseInt(menu.window.ownerDraw);
    }

    bool MenuFileParser::MenuOwnerDrawFlag(menuDef_t& menu)
    {
        auto flag = 0;
        if (!ParseInt(flag))
            return false;

        menu.window.ownerDrawFlags |= flag;
        return true;
    }

    bool MenuFileParser::MenuOutOfBoundsClick(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_OUT_OF_BOUNDS_CLICK;
        return true;
    }

    bool MenuFileParser::MenuSoundLoop(menuDef_t& menu)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        if (!token.m_string.empty())
            menu.soundName = Dup(token.m_string);

        return true;
    }

    bool MenuFileParser::MenuItemDef(menuDef_t& menu)
    {
        if (m_current_items.size() >= MAX_ITEMS_PER_MENU)
        {
            Error(std::format("Menu {} has too many items, the maximum is {}", menu.window.name ? menu.window.name : "", MAX_ITEMS_PER_MENU));
            return false;
        }

        auto* item = m_memory.Alloc<itemDef_s>();
        InitItem(*item, menu.imageTrack);
        ValidateTypeData(*item);

        std::vector<animParamsDef_t*> animStates;
        auto* previousAnimStates = m_current_anim_states;
        m_current_anim_states = &animStates;

        const auto success = ParseItemBody(*item);

        m_current_anim_states = previousAnimStates;

        if (!success)
            return false;

        // Item_PostParse
        if (item->animInfo)
        {
            const auto stateCount = static_cast<size_t>(item->animInfo->animStateCount);
            item->animInfo->animStates = m_memory.Alloc<animParamsDef_t*>(stateCount);
            for (auto i = 0uz; i < stateCount && i < animStates.size(); i++)
                item->animInfo->animStates[i] = animStates[i];
        }

        FinalizeItemTypeData(*item);

        // The parent is not set: the game sets it when loading the menu (Load_MenuAsset) and the zone writer would write
        // the address, which makes the output differ between runs
        m_current_items.emplace_back(item);
        return true;
    }

    bool MenuFileParser::MenuExp(menuDef_t& menu)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        if (token.IsCaseInsensitive("visible"))
        {
            if (!ReadToken(token))
            {
                Error("line ended early after \"visible\"");
                return false;
            }

            if (!token.IsCaseInsensitive("when"))
            {
                Error(std::format("Expected 'when' after \"visible\" but found \"{}\"", token.m_string));
                return false;
            }

            menu.window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
            return ReadExpression(menu.visibleExp);
        }

        if (token.IsCaseInsensitive("rect"))
        {
            if (!ReadToken(token))
            {
                Error("line ended early after \"exp rect\"");
                return false;
            }

            if (token.IsCaseInsensitive("X"))
                return ReadExpression(menu.rectXExp);
            if (token.IsCaseInsensitive("Y"))
                return ReadExpression(menu.rectYExp);

            Error(std::format("Expected 'X' or 'Y' after \"exp rect\" but found \"{}\"", token.m_string));
            return false;
        }

        return false;
    }

    bool MenuFileParser::MenuPopup(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_POPUP;
        return true;
    }

    bool MenuFileParser::MenuFadeClamp(menuDef_t& menu)
    {
        return ParseFloat(menu.fadeClamp);
    }

    bool MenuFileParser::MenuFadeCycle(menuDef_t& menu)
    {
        return ParseInt(menu.fadeCycle);
    }

    bool MenuFileParser::MenuFadeAmount(menuDef_t& menu)
    {
        return ParseFloat(menu.fadeAmount);
    }

    bool MenuFileParser::MenuFadeInAmount(menuDef_t& menu)
    {
        return ParseFloat(menu.fadeInAmount);
    }

    bool MenuFileParser::MenuExecKey(menuDef_t& menu)
    {
        auto key = 0;
        return ParseKeyChar(key) && ParseKeyHandler(menu.onKey, key);
    }

    bool MenuFileParser::MenuExecKeyInt(menuDef_t& menu)
    {
        auto key = 0;
        return ParseInt(key) && ParseKeyHandler(menu.onKey, key);
    }

    bool MenuFileParser::MenuBlurWorld(menuDef_t& menu)
    {
        if (!ParseFloat(menu.blurRadius))
            return false;

        if (menu.blurRadius >= 0.0f)
            return true;

        Error(std::format("blur must be >= 0; {} is invalid", menu.blurRadius));
        return false;
    }

    bool MenuFileParser::MenuLegacySplitScreenScale(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_LEGACY_SPLIT_SCREEN_SCALE;
        return true;
    }

    bool MenuFileParser::MenuHiddenDuringScope(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_SCOPE;
        return true;
    }

    bool MenuFileParser::MenuHiddenDuringFlashbang(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_FLASHBANG;
        return true;
    }

    bool MenuFileParser::MenuHiddenDuringUi(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_HIDDEN_DURING_UI;
        return true;
    }

    bool MenuFileParser::MenuAllowedBinding(menuDef_t& menu)
    {
        if (menu.allowedBinding)
            ErrorAndContinue("Only one 'allowedBinding' is supported");

        return ParseString(menu.allowedBinding);
    }

    bool MenuFileParser::MenuAllowSignIn(menuDef_t& menu)
    {
        menu.window.staticFlags |= WINDOW_FLAG_ALLOW_SIGN_IN;
        return true;
    }

    bool MenuFileParser::MenuUi3dWindowId(menuDef_t& menu)
    {
        return ParseInt(menu.ui3dWindowId);
    }

    bool MenuFileParser::MenuPriority(menuDef_t& menu)
    {
        return ParseInt(menu.priority);
    }

    bool MenuFileParser::ParsePositiveInt(int& out, const char* name)
    {
        auto value = 0;
        if (!ParseInt(value))
            return false;

        if (value <= 0)
        {
            Error(std::format("{} cannot be negative or zero; {} is invalid", name, value));
            return false;
        }

        out = value;
        return true;
    }

    bool MenuFileParser::ParseSlideDirection(int& out, const char* name)
    {
        auto value = 0;
        if (!ParseInt(value))
            return false;

        if (value < 0 || value > 3)
        {
            Error(std::format("{} must be between 0 and 3. {} is invalid", name, value));
            return false;
        }

        out = value;
        return true;
    }

    bool MenuFileParser::MenuOpenSlideSpeed(menuDef_t& menu)
    {
        return ParsePositiveInt(menu.openSlideSpeed, "openSlideSpeed");
    }

    bool MenuFileParser::MenuCloseSlideSpeed(menuDef_t& menu)
    {
        return ParsePositiveInt(menu.closeSlideSpeed, "closeSlideSpeed");
    }

    bool MenuFileParser::MenuOpenSlideDirection(menuDef_t& menu)
    {
        return ParseSlideDirection(menu.openSlideDirection, "openSlideDirection");
    }

    bool MenuFileParser::MenuCloseSlideDirection(menuDef_t& menu)
    {
        return ParseSlideDirection(menu.closeSlideDirection, "closeSlideDirection");
    }

    bool MenuFileParser::MenuOpenFadingTime(menuDef_t& menu)
    {
        return ParsePositiveInt(menu.openFadingTime, "openFadingTime");
    }

    bool MenuFileParser::MenuCloseFadingTime(menuDef_t& menu)
    {
        return ParsePositiveInt(menu.closeFadingTime, "closeFadingTime");
    }

    bool MenuFileParser::MenuControl(menuDef_t& menu)
    {
        return ParseInt(menu.control);
    }

    bool MenuFileParser::MenuFrame(menuDef_t& menu)
    {
        return ParseFrame(menu.window);
    }

    const std::unordered_map<std::string, MenuFileParser::MenuKeywordFunc>& MenuFileParser::MenuKeywords()
    {
        static const std::unordered_map<std::string, MenuKeywordFunc> KEYWORDS{
            {"name",                   &MenuFileParser::MenuName                  },
            {"fullscreen",             &MenuFileParser::MenuFullscreen            },
            {"rect",                   &MenuFileParser::MenuRect                  },
            {"style",                  &MenuFileParser::MenuStyle                 },
            {"visible",                &MenuFileParser::MenuVisible               },
            {"visibilitybits",         &MenuFileParser::MenuVisibilityBits        },
            {"onopen",                 &MenuFileParser::MenuOnOpen                },
            {"onfocus",                &MenuFileParser::MenuOnFocus               },
            {"leavefocus",             &MenuFileParser::MenuLeaveFocus            },
            {"onclose",                &MenuFileParser::MenuOnClose               },
            {"onesc",                  &MenuFileParser::MenuOnEsc                 },
            {"border",                 &MenuFileParser::MenuBorder                },
            {"bordersize",             &MenuFileParser::MenuBorderSize            },
            {"backcolor",              &MenuFileParser::MenuBackColor             },
            {"forecolor",              &MenuFileParser::MenuForeColor             },
            {"bordercolor",            &MenuFileParser::MenuBorderColor           },
            {"focuscolor",             &MenuFileParser::MenuFocusColor            },
            {"disablecolor",           &MenuFileParser::MenuDisableColor          },
            {"outlinecolor",           &MenuFileParser::MenuOutlineColor          },
            {"background",             &MenuFileParser::MenuBackground            },
            {"ownerdraw",              &MenuFileParser::MenuOwnerDraw             },
            {"ownerdrawflag",          &MenuFileParser::MenuOwnerDrawFlag         },
            {"outofboundsclick",       &MenuFileParser::MenuOutOfBoundsClick      },
            {"soundloop",              &MenuFileParser::MenuSoundLoop             },
            {"itemdef",                &MenuFileParser::MenuItemDef               },
            {"exp",                    &MenuFileParser::MenuExp                   },
            {"popup",                  &MenuFileParser::MenuPopup                 },
            {"fadeclamp",              &MenuFileParser::MenuFadeClamp             },
            {"fadecycle",              &MenuFileParser::MenuFadeCycle             },
            {"fadeamount",             &MenuFileParser::MenuFadeAmount            },
            {"fadeinamount",           &MenuFileParser::MenuFadeInAmount          },
            {"execkey",                &MenuFileParser::MenuExecKey               },
            {"execkeyint",             &MenuFileParser::MenuExecKeyInt            },
            {"blurworld",              &MenuFileParser::MenuBlurWorld             },
            {"legacysplitscreenscale", &MenuFileParser::MenuLegacySplitScreenScale},
            {"hiddenduringscope",      &MenuFileParser::MenuHiddenDuringScope     },
            {"hiddenduringflashbang",  &MenuFileParser::MenuHiddenDuringFlashbang },
            {"hiddenduringui",         &MenuFileParser::MenuHiddenDuringUi        },
            {"allowedbinding",         &MenuFileParser::MenuAllowedBinding        },
            {"allowsignin",            &MenuFileParser::MenuAllowSignIn           },
            {"ui3dwindowid",           &MenuFileParser::MenuUi3dWindowId          },
            {"priority",               &MenuFileParser::MenuPriority              },
            {"openslidespeed",         &MenuFileParser::MenuOpenSlideSpeed        },
            {"closeslidespeed",        &MenuFileParser::MenuCloseSlideSpeed       },
            {"openslidedirection",     &MenuFileParser::MenuOpenSlideDirection    },
            {"closeslidedirection",    &MenuFileParser::MenuCloseSlideDirection   },
            {"openfadingtime",         &MenuFileParser::MenuOpenFadingTime        },
            {"closefadingtime",        &MenuFileParser::MenuCloseFadingTime       },
            {"control",                &MenuFileParser::MenuControl               },
            {"frame",                  &MenuFileParser::MenuFrame                 },
        };

        return KEYWORDS;
    }

} // namespace menu::t5::parser
