#pragma once

#include "Game/T5/T5.h"
#include "MenuPrecompilerT5.h"

#include <cstddef>
#include <cstring>

// Constants and helpers that the parts of the T5 menu parser share
namespace menu::t5::parser
{
    // Window flags
    inline constexpr int WINDOW_FLAG_VISIBLE = 0x4;
    inline constexpr int WINDOW_FLAG_FORECOLOR_SET = 0x10000;
    inline constexpr int WINDOW_FLAG_DECORATION = 0x100000;
    inline constexpr int WINDOW_FLAG_HORIZONTAL_SCROLL = 0x200000;
    inline constexpr int WINDOW_FLAG_AUTO_WRAPPED = 0x800000;
    inline constexpr int WINDOW_FLAG_POPUP = 0x1000000;
    inline constexpr int WINDOW_FLAG_OUT_OF_BOUNDS_CLICK = 0x2000000;
    inline constexpr int WINDOW_FLAG_LEGACY_SPLIT_SCREEN_SCALE = 0x4000000;
    inline constexpr int WINDOW_FLAG_ALLOW_SIGN_IN = 0x8000000;
    inline constexpr int WINDOW_FLAG_HIDDEN_DURING_FLASHBANG = 0x10000000;
    inline constexpr int WINDOW_FLAG_HIDDEN_DURING_SCOPE = 0x20000000;
    inline constexpr int WINDOW_FLAG_HIDDEN_DURING_UI = 0x40000000;

    // Item flags of text defs
    inline constexpr int ITEM_FLAG_SAVE_GAME_INFO = 0x1;
    inline constexpr int ITEM_FLAG_CINEMATIC_SUBTITLE = 0x2;

    // Dvar flags
    inline constexpr int ITEM_DVAR_FLAG_ENABLE = 0x1;
    inline constexpr int ITEM_DVAR_FLAG_DISABLE = 0x2;
    inline constexpr int ITEM_DVAR_FLAG_SHOW = 0x4;
    inline constexpr int ITEM_DVAR_FLAG_HIDE = 0x8;
    inline constexpr int ITEM_DVAR_FLAG_FOCUS = 0x10;

    // Condition types of event scripts
    inline constexpr int CONDITION_TYPE_IF = 1;
    inline constexpr int CONDITION_TYPE_ELSEIF = 2;
    inline constexpr int CONDITION_TYPE_ELSE = 3;

    inline constexpr auto MAX_ITEMS_PER_MENU = 512uz;
    inline constexpr auto MAX_LISTBOX_COLUMNS = 16;
    inline constexpr auto MAX_MULTI_VALUES = 32;
    inline constexpr auto MAX_MATERIAL_NAME_LENGTH = 63uz;
    inline constexpr auto MAX_SCRIPT_LENGTH = 5120uz;
    inline constexpr auto MAX_EXPRESSION_TEXT_LENGTH = 2048uz;
    inline constexpr auto MAX_EVAL_PAREN_DEPTH = 16;

    // The engine allocates list box rows from its limited UI memory, so huge row counts or cell sizes cannot load
    inline constexpr auto MAX_LISTBOX_ROWS_MEMORY = 16uz * 1024uz * 1024uz;

    inline constexpr float DEFAULT_TEXT_SCALE = 0.55f;
    inline constexpr int DEFAULT_MAX_PAINT_CHARS = 256;

    inline char FirstChar(const MenuToken& token)
    {
        return token.m_string.empty() ? '\0' : token.m_string[0];
    }

    inline bool IsEditFieldType(const int type)
    {
        switch (type)
        {
        case T5::ITEM_TYPE_EDITFIELD:
        case T5::ITEM_TYPE_NUMERICFIELD:
        case T5::ITEM_TYPE_SLIDER:
        case T5::ITEM_TYPE_YESNO:
        case T5::ITEM_TYPE_BIND:
        case T5::ITEM_TYPE_VALIDFILEFIELD:
        case T5::ITEM_TYPE_UPREDITFIELD:
        case T5::ITEM_TYPE_BIND2:
        case T5::ITEM_TYPE_ALPHANUMERICFIELD:
        case T5::ITEM_TYPE_DECIMALFIELD:
            return true;
        default:
            return false;
        }
    }

    inline bool IsTextDefType(const int type)
    {
        switch (type)
        {
        case T5::ITEM_TYPE_TEXT:
        case T5::ITEM_TYPE_BUTTON:
        case T5::ITEM_TYPE_LISTBOX:
        case T5::ITEM_TYPE_EDITFIELD:
        case T5::ITEM_TYPE_NUMERICFIELD:
        case T5::ITEM_TYPE_SLIDER:
        case T5::ITEM_TYPE_YESNO:
        case T5::ITEM_TYPE_MULTI:
        case T5::ITEM_TYPE_DVARENUM:
        case T5::ITEM_TYPE_BIND:
        case T5::ITEM_TYPE_VALIDFILEFIELD:
        case T5::ITEM_TYPE_UPREDITFIELD:
        case T5::ITEM_TYPE_GAME_MESSAGE_WINDOW:
        case T5::ITEM_TYPE_BIND2:
        case T5::ITEM_TYPE_OWNERDRAW_TEXT:
        case T5::ITEM_TYPE_OD_TEXT_BUTTON:
        case T5::ITEM_TYPE_ALPHANUMERICFIELD:
            return true;
        default:
            return false;
        }
    }

    inline bool IsFocusDefType(const int type)
    {
        switch (type)
        {
        case T5::ITEM_TYPE_BUTTON:
        case T5::ITEM_TYPE_LISTBOX:
        case T5::ITEM_TYPE_EDITFIELD:
        case T5::ITEM_TYPE_NUMERICFIELD:
        case T5::ITEM_TYPE_SLIDER:
        case T5::ITEM_TYPE_YESNO:
        case T5::ITEM_TYPE_MULTI:
        case T5::ITEM_TYPE_DVARENUM:
        case T5::ITEM_TYPE_BIND:
        case T5::ITEM_TYPE_VALIDFILEFIELD:
        case T5::ITEM_TYPE_UPREDITFIELD:
        case T5::ITEM_TYPE_BIND2:
        case T5::ITEM_TYPE_OD_BUTTON:
        case T5::ITEM_TYPE_OD_TEXT_BUTTON:
        case T5::ITEM_TYPE_BUTTON_NO_TEXT:
        case T5::ITEM_TYPE_ALPHANUMERICFIELD:
        case T5::ITEM_TYPE_DECIMALFIELD:
            return true;
        default:
            return false;
        }
    }

    inline bool IsOwnerDrawType(const int type)
    {
        return type == T5::ITEM_TYPE_OWNERDRAW || (type > T5::ITEM_TYPE_HIGHLIGHT && type <= T5::ITEM_TYPE_OD_TEXT_BUTTON);
    }

    inline void WindowInit(T5::windowDef_t& window)
    {
        window = {};
        window.borderSize = 1.0f;
        window.foreColor[0] = 1.0f;
        window.foreColor[1] = 1.0f;
        window.foreColor[2] = 1.0f;
        window.foreColor[3] = 1.0f;
    }

    inline void PropertiesToAnimState(const T5::itemDef_s& item, T5::animParamsDef_t& animState)
    {
        animState.name = item.window.name;
        animState.rectClient = item.window.rectClient;
        animState.borderSize = item.window.borderSize;
        animState.rotation = item.window.rotation;
        std::memcpy(animState.foreColor, item.window.foreColor, sizeof(animState.foreColor));
        std::memcpy(animState.backColor, item.window.backColor, sizeof(animState.backColor));
        std::memcpy(animState.borderColor, item.window.borderColor, sizeof(animState.borderColor));
        std::memcpy(animState.outlineColor, item.window.outlineColor, sizeof(animState.outlineColor));
        if (IsTextDefType(item.dataType) && item.typeData.textDef)
            animState.textScale = item.typeData.textDef->textscale;
    }

    inline void AnimStateToProperties(const T5::animParamsDef_t& animState, T5::itemDef_s& item)
    {
        item.window.name = animState.name;
        item.window.rectClient = animState.rectClient;
        item.window.borderSize = animState.borderSize;
        item.window.rotation = animState.rotation;
        std::memcpy(item.window.foreColor, animState.foreColor, sizeof(animState.foreColor));
        std::memcpy(item.window.backColor, animState.backColor, sizeof(animState.backColor));
        std::memcpy(item.window.borderColor, animState.borderColor, sizeof(animState.borderColor));
        std::memcpy(item.window.outlineColor, animState.outlineColor, sizeof(animState.outlineColor));
        if (IsTextDefType(item.dataType) && item.typeData.textDef)
            item.typeData.textDef->textscale = animState.textScale;
    }
} // namespace menu::t5::parser
