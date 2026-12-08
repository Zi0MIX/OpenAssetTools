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
    void MenuFileParser::InitItem(itemDef_s& item, const int imageTrack)
    {
        item = {};
        item.imageTrack = imageTrack;
        item.ui3dWindowId = -1;
        item.showBits = 0;
        item.hideBits = std::numeric_limits<uint64_t>::max();
        WindowInit(item.window);
    }

    textDef_s* MenuFileParser::AllocTextDef()
    {
        auto* textDef = static_cast<textDef_s*>(AllocLargest<textDef_s, imageDef_s, ownerDrawDef_s, focusItemDef_s>());
        textDef->textscale = DEFAULT_TEXT_SCALE;
        return textDef;
    }

    focusItemDef_s* MenuFileParser::AllocFocusItemDef()
    {
        return static_cast<focusItemDef_s*>(AllocLargest<focusItemDef_s, gameMsgDef_s>());
    }

    void* MenuFileParser::AllocFocusTypeData()
    {
        return AllocLargest<listBoxDef_s, multiDef_s, editFieldDef_s, enumDvarDef_s>();
    }

    void MenuFileParser::ValidateTypeData(itemDef_s& item)
    {
        if (item.typeData.data)
            return;

        item.dataType = item.type;
        switch (item.type)
        {
        case ITEM_TYPE_EDITFIELD:
        case ITEM_TYPE_NUMERICFIELD:
        case ITEM_TYPE_VALIDFILEFIELD:
        case ITEM_TYPE_UPREDITFIELD:
        case ITEM_TYPE_YESNO:
        case ITEM_TYPE_BIND:
        case ITEM_TYPE_BIND2:
        case ITEM_TYPE_DECIMALFIELD:
        case ITEM_TYPE_SLIDER:
        case ITEM_TYPE_ALPHANUMERICFIELD:
        {
            auto* textDef = AllocTextDef();
            item.typeData.textDef = textDef;
            textDef->textTypeData.focusItemDef = AllocFocusItemDef();
            textDef->textTypeData.focusItemDef->focusTypeData.data = AllocFocusTypeData();

            if (item.type == ITEM_TYPE_EDITFIELD || item.type == ITEM_TYPE_VALIDFILEFIELD || item.type == ITEM_TYPE_NUMERICFIELD
                || item.type == ITEM_TYPE_UPREDITFIELD || item.type == ITEM_TYPE_DECIMALFIELD || item.type == ITEM_TYPE_ALPHANUMERICFIELD)
            {
                auto* editField = textDef->textTypeData.focusItemDef->focusTypeData.editField;
                if (!editField->maxPaintChars)
                    editField->maxPaintChars = DEFAULT_MAX_PAINT_CHARS;
            }
            break;
        }

        case ITEM_TYPE_DVARENUM:
        case ITEM_TYPE_MULTI:
        case ITEM_TYPE_LISTBOX:
        {
            auto* textDef = AllocTextDef();
            item.typeData.textDef = textDef;
            textDef->textTypeData.focusItemDef = AllocFocusItemDef();
            textDef->textTypeData.focusItemDef->focusTypeData.data = AllocFocusTypeData();
            break;
        }

        case ITEM_TYPE_IMAGE:
        case ITEM_TYPE_OWNERDRAW:
        case ITEM_TYPE_OD_BUTTON:
        case ITEM_TYPE_BUTTON_NO_TEXT:
            item.typeData.data = AllocLargest<textDef_s, imageDef_s, ownerDrawDef_s, focusItemDef_s>();
            break;

        case ITEM_TYPE_TEXT:
        case ITEM_TYPE_OWNERDRAW_TEXT:
            item.typeData.textDef = AllocTextDef();
            break;

        case ITEM_TYPE_BUTTON:
        case ITEM_TYPE_OD_TEXT_BUTTON:
        {
            auto* textDef = AllocTextDef();
            item.typeData.textDef = textDef;
            textDef->textTypeData.focusItemDef = AllocFocusItemDef();
            break;
        }

        case ITEM_TYPE_GAME_MESSAGE_WINDOW:
        {
            auto* textDef = AllocTextDef();
            item.typeData.textDef = textDef;
            textDef->textTypeData.data = AllocFocusItemDef();
            break;
        }

        default:
            break;
        }
    }

    void MenuFileParser::FinalizeItemTypeData(itemDef_s& item) const
    {
        if (item.type == ITEM_TYPE_DECIMALFIELD && item.typeData.data)
        {
            Warn(std::format("Item \"{}\" uses ITEM_TYPE_DECIMALFIELD which the game cannot load from fastfiles, its type data is dropped",
                             item.window.name ? item.window.name : ""));
            item.typeData.data = nullptr;
        }
    }

    textDef_s* MenuFileParser::GetTextDef(const itemDef_s& item) const
    {
        if (IsTextDefType(item.dataType) && item.typeData.textDef)
            return item.typeData.textDef;

        Error(std::format("Item type {} does not support text properties", item.type));
        return nullptr;
    }

    focusItemDef_s* MenuFileParser::GetFocusItemDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_BUTTON_NO_TEXT || item.dataType == ITEM_TYPE_OD_BUTTON)
            return item.typeData.blankButtonDef;

        if (IsFocusDefType(item.dataType) && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
            return item.typeData.textDef->textTypeData.focusItemDef;

        Error(std::format("Item type {} does not support focus properties", item.type));
        return nullptr;
    }

    listBoxDef_s* MenuFileParser::GetListBoxDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_LISTBOX && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
            return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.listBox;

        Error("Menu Error: Expecting type: ITEM_TYPE_LISTBOX");
        return nullptr;
    }

    editFieldDef_s* MenuFileParser::GetEditFieldDef(const itemDef_s& item) const
    {
        if (IsEditFieldType(item.dataType) && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
            return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.editField;

        Error("Menu Error: Expecting type: ITEM_TYPE_EDITFIELD, ITEM_TYPE_NUMERICFIELD, ITEM_TYPE_DECIMALFIELD, ITEM_TYPE_VALIDFILEFIELD, "
              "ITEM_TYPE_UPREDITFIELD, ITEM_TYPE_YESNO, ITEM_TYPE_BIND, ITEM_TYPE_SLIDER, ITEM_TYPE_ALPHANUMERICFIELD");
        return nullptr;
    }

    multiDef_s* MenuFileParser::GetMultiDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_MULTI && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
            return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.multi;

        Error("Menu Error: Expecting type: ITEM_TYPE_MULTI");
        return nullptr;
    }

    enumDvarDef_s* MenuFileParser::GetEnumDvarDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_DVARENUM && item.typeData.textDef && item.typeData.textDef->textTypeData.focusItemDef)
            return item.typeData.textDef->textTypeData.focusItemDef->focusTypeData.enumDvar;

        Error("Menu Error: Expecting type: ITEM_TYPE_DVARENUM");
        return nullptr;
    }

    gameMsgDef_s* MenuFileParser::GetGameMsgDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_GAME_MESSAGE_WINDOW && item.typeData.textDef)
            return item.typeData.textDef->textTypeData.gameMsgDef;

        Error("Menu Error: Expecting type: ITEM_TYPE_GAME_MESSAGE_WINDOW");
        return nullptr;
    }

    ownerDrawDef_s* MenuFileParser::GetOwnerDrawDef(const itemDef_s& item) const
    {
        if (item.dataType == ITEM_TYPE_OWNERDRAW && item.typeData.ownerDrawDef)
            return item.typeData.ownerDrawDef;

        Error("Menu Error: Expecting type: ITEM_TYPE_OWNERDRAW");
        return nullptr;
    }

    bool MenuFileParser::ParseItemBody(itemDef_s& item)
    {
        MenuToken token;
        if (!ReadToken(token) || FirstChar(token) != '{')
        {
            if (!m_precompiler.HasError())
                Error("expected '{' after itemDef");
            return false;
        }

        const auto& keywords = ItemKeywords();
        while (true)
        {
            if (!ReadToken(token))
            {
                Error("end of file inside menu item");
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
                ErrorAndContinue(std::format("unknown menu item keyword {}", token.m_string));
                continue;
            }

            if (!(this->*foundKeyword->second)(item))
            {
                Error(std::format("couldn't parse menu item keyword {}", token.m_string));
                return false;
            }
        }
    }

    bool MenuFileParser::ItemName(itemDef_s& item)
    {
        return ParseString(item.window.name);
    }

    bool MenuFileParser::ItemText(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseString(textDef->text);
    }

    bool MenuFileParser::ItemTextFile(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        if (!textDef)
            return false;

        MenuToken token;
        if (!ReadToken(token))
            return false;

        // UI_FileText: the text is the contents of the file, read when the menu is loaded
        const auto text = m_precompiler.ReadFile(token.m_string);
        if (!text)
        {
            ErrorAndContinue(std::format("text file {} not found, the game leaves the text empty", token.m_string));
            textDef->text = nullptr;
            return true;
        }

        constexpr auto MAX_TEXT_FILE_SIZE = 4096uz;
        if (text->size() >= MAX_TEXT_FILE_SIZE)
        {
            ErrorAndContinue(std::format("text file {} has {} bytes, the game only reads files smaller than {} bytes and leaves the text empty",
                                         token.m_string,
                                         text->size(),
                                         MAX_TEXT_FILE_SIZE));
            textDef->text = nullptr;
            return true;
        }

        // The game copies the text as a C string, so it ends at a NUL character
        textDef->text = Dup(*text);
        return true;
    }

    bool MenuFileParser::ItemTextSaveGame(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        if (!textDef)
            return false;

        textDef->text = m_memory.Dup("savegameinfo");
        textDef->itemFlags |= ITEM_FLAG_SAVE_GAME_INFO;
        return true;
    }

    bool MenuFileParser::ItemTextCinematicSubtitle(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        if (!textDef)
            return false;

        textDef->text = m_memory.Dup("cinematicsubtitle");
        textDef->itemFlags |= ITEM_FLAG_CINEMATIC_SUBTITLE;
        return true;
    }

    bool MenuFileParser::ItemGroup(itemDef_s& item)
    {
        return ParseString(item.window.group);
    }

    bool MenuFileParser::ItemRect(itemDef_s& item)
    {
        return ParseRect(item.window.rectClient);
    }

    bool MenuFileParser::ItemOrigin(itemDef_s& item)
    {
        auto x = 0;
        auto y = 0;
        if (!ParseInt(x) || !ParseInt(y))
            return false;

        item.window.rectClient.x += static_cast<float>(x);
        item.window.rectClient.y += static_cast<float>(y);
        return true;
    }

    bool MenuFileParser::ItemStyle(itemDef_s& item)
    {
        return ParseByte(item.window.style);
    }

    bool MenuFileParser::ItemDecoration(itemDef_s& item)
    {
        item.window.staticFlags |= WINDOW_FLAG_DECORATION;
        return true;
    }

    bool MenuFileParser::ItemModal(itemDef_s& item)
    {
        item.window.modal = 1;
        return true;
    }

    bool MenuFileParser::ItemFrame(itemDef_s& item)
    {
        return ParseFrame(item.window);
    }

    bool MenuFileParser::ItemAutoWrapped(itemDef_s& item)
    {
        item.window.staticFlags |= WINDOW_FLAG_AUTO_WRAPPED;
        return true;
    }

    bool MenuFileParser::ItemHorizontalScroll(itemDef_s& item)
    {
        item.window.staticFlags |= WINDOW_FLAG_HORIZONTAL_SCROLL;
        return true;
    }

    bool MenuFileParser::ItemType(itemDef_s& item)
    {
        if (!ParseInt(item.type))
            return false;

        if (item.typeData.data && item.dataType != item.type)
        {
            // The game reports this and keeps reading, with type data that belongs to the old type.
            // The file fails, keep the old type so the item stays consistent until then.
            ErrorAndContinue(
                std::format("Attempting to change type from {} to {}. Move the type definition higher up in the itemDef.", item.dataType, item.type));
            item.type = item.dataType;
            return true;
        }

        ValidateTypeData(item);
        return true;
    }

    bool MenuFileParser::ItemBorder(itemDef_s& item)
    {
        return ParseByte(item.window.border);
    }

    bool MenuFileParser::ItemBorderSize(itemDef_s& item)
    {
        return ParseFloat(item.window.borderSize);
    }

    bool MenuFileParser::ItemVisible(itemDef_s& item)
    {
        return ParseVisible(item.window, item.visibleExp);
    }

    bool MenuFileParser::ItemVisibilityBits(itemDef_s& item)
    {
        return ParseVisibilityBits(item.window, item.showBits, item.hideBits);
    }

    bool MenuFileParser::ItemOwnerDraw(itemDef_s& item)
    {
        if (!IsOwnerDrawType(item.dataType))
            ErrorAndContinue("ownerdraw does not have a type set");

        return ParseInt(item.window.ownerDraw);
    }

    bool MenuFileParser::ItemAlign(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseInt(textDef->alignment);
    }

    bool MenuFileParser::ItemTextAlign(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        if (!textDef || !ParseInt(textDef->textAlignMode))
            return false;

        const auto mode = textDef->textAlignMode;
        if (mode >= 0 && mode <= 15 && (mode & 3) != 3)
            return true;

        Error("expected ITEM_ALIGN_* value");
        return false;
    }

    bool MenuFileParser::ItemTextAlignX(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseFloat(textDef->textalignx);
    }

    bool MenuFileParser::ItemTextAlignY(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseFloat(textDef->textaligny);
    }

    bool MenuFileParser::ItemTextScale(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseFloat(textDef->textscale);
    }

    bool MenuFileParser::ItemTextStyle(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseInt(textDef->textStyle);
    }

    bool MenuFileParser::ItemTextFont(itemDef_s& item)
    {
        auto* textDef = GetTextDef(item);
        return textDef && ParseInt(textDef->fontEnum);
    }

    bool MenuFileParser::ItemBackColor(itemDef_s& item)
    {
        return ParseColor(item.window.backColor);
    }

    bool MenuFileParser::ItemForeColor(itemDef_s& item)
    {
        if (!ParseColor(item.window.foreColor))
            return false;

        item.window.dynamicFlags[0] |= WINDOW_FLAG_FORECOLOR_SET;
        return true;
    }

    bool MenuFileParser::ItemBorderColor(itemDef_s& item)
    {
        return ParseColor(item.window.borderColor);
    }

    bool MenuFileParser::ItemOutlineColor(itemDef_s& item)
    {
        return ParseColor(item.window.outlineColor);
    }

    bool MenuFileParser::ItemRotation(itemDef_s& item)
    {
        return ParseFloat(item.window.rotation);
    }

    bool MenuFileParser::ItemBackground(itemDef_s& item)
    {
        return ParseMaterial(item.window.background);
    }

    bool MenuFileParser::ItemOnFocus(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, "onFocus");
    }

    bool MenuFileParser::ItemLeaveFocus(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, "leaveFocus");
    }

    bool MenuFileParser::ItemFocusScript(itemDef_s& item, const char* focusItemDef_s::* member)
    {
        auto* focusItemDef = GetFocusItemDef(item);
        return focusItemDef && ParseScript(focusItemDef->*member);
    }

    bool MenuFileParser::ItemMouseEnter(itemDef_s& item)
    {
        return ItemFocusScript(item, &focusItemDef_s::mouseEnter);
    }

    bool MenuFileParser::ItemMouseExit(itemDef_s& item)
    {
        return ItemFocusScript(item, &focusItemDef_s::mouseExit);
    }

    bool MenuFileParser::ItemMouseEnterText(itemDef_s& item)
    {
        return ItemFocusScript(item, &focusItemDef_s::mouseEnterText);
    }

    bool MenuFileParser::ItemMouseExitText(itemDef_s& item)
    {
        return ItemFocusScript(item, &focusItemDef_s::mouseExitText);
    }

    bool MenuFileParser::ItemAction(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, "action");
    }

    bool MenuFileParser::ItemAccept(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, "onAccept");
    }

    bool MenuFileParser::ItemDvar(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!ParseString(item.dvar))
            return false;

        if (item.typeData.data && IsEditFieldType(item.dataType))
        {
            auto* editField = GetEditFieldDef(item);
            if (editField)
            {
                editField->minVal = -1.0f;
                editField->maxVal = -1.0f;
                editField->defVal = -1.0f;
            }
        }

        return true;
    }

    bool MenuFileParser::ItemMaxChars(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto maxChars = 0;
        if (!ParseInt(maxChars))
            return false;

        auto* editField = GetEditFieldDef(item);
        if (!editField)
            return false;

        editField->maxChars = maxChars;
        return true;
    }

    bool MenuFileParser::ItemMaxCharsGotoNext(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* editField = GetEditFieldDef(item);
        if (!editField)
            return false;

        editField->maxCharsGotoNext = 1;
        return true;
    }

    bool MenuFileParser::ItemMaxPaintChars(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto maxPaintChars = 0;
        if (!ParseInt(maxPaintChars))
            return false;

        auto* editField = GetEditFieldDef(item);
        if (!editField)
            return false;

        editField->maxPaintChars = maxPaintChars;
        return true;
    }

    bool MenuFileParser::ItemFocusSound(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, "focusSound");
    }

    bool MenuFileParser::ItemDvarFloat(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* editField = GetEditFieldDef(item);
        if (!editField)
            return false;

        return ParseString(item.dvar) && ParseFloat(editField->defVal) && ParseFloat(editField->minVal) && ParseFloat(editField->maxVal);
    }

    multiDef_s* MenuFileParser::PrepareMulti(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data || item.type != ITEM_TYPE_MULTI)
            return nullptr;

        return GetMultiDef(item);
    }

    bool MenuFileParser::ItemDvarStrList(itemDef_s& item)
    {
        auto* multi = PrepareMulti(item);
        if (!multi)
            return false;

        multi->count = 0;
        multi->strDef = 1;
        multi->actionOnEnterPressOnly = 0;

        MenuToken token;
        if (!ReadToken(token) || FirstChar(token) != '{')
            return false;

        auto pass = 0;
        while (multi->count < MAX_MULTI_VALUES)
        {
            if (!ReadToken(token))
            {
                Error("end of file inside menu item");
                return false;
            }

            if (FirstChar(token) == '}')
                return true;

            if (FirstChar(token) == ',' || FirstChar(token) == ';')
                continue;

            if (pass == 0)
            {
                multi->dvarList[multi->count] = Dup(token.m_string);
                pass = 1;
            }
            else
            {
                multi->dvarStr[multi->count] = Dup(token.m_string);
                pass = 0;
                multi->count++;
            }
        }

        // Like ItemParse_dvarStrList, which fails when the list is full before it reads the closing "}"
        Error(std::format("dvarStrList can have at most {} pairs of text and value", MAX_MULTI_VALUES - 1));
        return false;
    }

    bool MenuFileParser::ItemDvarFloatList(itemDef_s& item)
    {
        auto* multi = PrepareMulti(item);
        if (!multi)
            return false;

        multi->count = 0;
        multi->strDef = 0;
        multi->actionOnEnterPressOnly = 0;

        MenuToken token;
        if (!ReadToken(token) || FirstChar(token) != '{')
            return false;

        while (multi->count < MAX_MULTI_VALUES)
        {
            if (!ReadToken(token))
            {
                Error("end of file inside menu item");
                return false;
            }

            if (FirstChar(token) == '}')
                return true;

            if (FirstChar(token) == ',' || FirstChar(token) == ';')
                continue;

            multi->dvarList[multi->count] = Dup(token.m_string);
            if (!ParseFloat(multi->dvarValue[multi->count]))
                return false;

            multi->count++;
        }

        // Like ItemParse_dvarFloatList, which fails when the list is full before it reads the closing "}"
        Error(std::format("dvarFloatList can have at most {} entries", MAX_MULTI_VALUES - 1));
        return false;
    }

    bool MenuFileParser::ItemDvarEnumList(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (item.type != ITEM_TYPE_DVARENUM)
            return false;

        auto* enumDvar = GetEnumDvarDef(item);
        if (!enumDvar)
            return false;

        if (!enumDvar->enumDvarName)
            return ParseString(enumDvar->enumDvarName);

        Error("enumDvarList already given");
        return false;
    }

    bool MenuFileParser::ItemActionOnEnterPressOnly(itemDef_s& item)
    {
        auto* multi = PrepareMulti(item);
        if (!multi)
            return false;

        multi->actionOnEnterPressOnly = 1;
        return true;
    }

    bool MenuFileParser::ItemOwnerDrawFlag(itemDef_s& item)
    {
        auto flag = 0;
        if (!ParseInt(flag))
            return false;

        item.window.ownerDrawFlags |= flag;
        return true;
    }

    bool MenuFileParser::ItemDvarScript(itemDef_s& item, const int flag)
    {
        if (!ParseScript(item.enableDvar))
            return false;

        item.dvarFlags |= flag;
        return true;
    }

    bool MenuFileParser::ItemEnableDvar(itemDef_s& item)
    {
        return ItemDvarScript(item, ITEM_DVAR_FLAG_ENABLE);
    }

    bool MenuFileParser::ItemDvarTest(itemDef_s& item)
    {
        return ParseString(item.dvarTest);
    }

    bool MenuFileParser::ItemDisableDvar(itemDef_s& item)
    {
        return ItemDvarScript(item, ITEM_DVAR_FLAG_DISABLE);
    }

    bool MenuFileParser::ItemShowDvar(itemDef_s& item)
    {
        return ItemDvarScript(item, ITEM_DVAR_FLAG_SHOW);
    }

    bool MenuFileParser::ItemHideDvar(itemDef_s& item)
    {
        return ItemDvarScript(item, ITEM_DVAR_FLAG_HIDE);
    }

    bool MenuFileParser::ItemFocusDvar(itemDef_s& item)
    {
        return ItemDvarScript(item, ITEM_DVAR_FLAG_FOCUS);
    }

    bool MenuFileParser::ItemExecKey(itemDef_s& item)
    {
        auto key = 0;
        if (!ParseKeyChar(key))
            return false;

        auto* focusItemDef = GetFocusItemDef(item);
        return focusItemDef && ParseKeyHandler(focusItemDef->onKey, key);
    }

    bool MenuFileParser::ItemExecKeyInt(itemDef_s& item)
    {
        auto key = 0;
        if (!ParseInt(key))
            return false;

        auto* focusItemDef = GetFocusItemDef(item);
        return focusItemDef && ParseKeyHandler(focusItemDef->onKey, key);
    }

    bool MenuFileParser::ItemOnEvent(itemDef_s& item)
    {
        return ParseEventHandler(item.onEvent, nullptr);
    }

    bool MenuFileParser::ItemExp(itemDef_s& item)
    {
        MenuToken token;
        if (!ReadToken(token))
            return false;

        if (token.IsCaseInsensitive("visible"))
        {
            item.window.dynamicFlags[0] |= WINDOW_FLAG_VISIBLE;
            return ReadExpression(item.visibleExp);
        }

        if (token.IsCaseInsensitive("text"))
        {
            auto* textDef = GetTextDef(item);
            if (!textDef)
                return false;

            if (!textDef->textExpData)
                textDef->textExpData = m_memory.Alloc<textExp_s>();

            return ReadExpression(textDef->textExpData->textExp);
        }

        if (token.IsCaseInsensitive("material"))
        {
            if (item.type != ITEM_TYPE_IMAGE || !item.typeData.imageDef)
            {
                Error("set type to ITEM_TYPE_IMAGE if using keyword \"material\"");
                return false;
            }

            return ReadExpression(item.typeData.imageDef->materialExp);
        }

        if (token.IsCaseInsensitive("rect"))
        {
            if (!ReadToken(token))
            {
                Error("line ended early after \"exp rect\"");
                return false;
            }

            if (!item.rectExpData)
                item.rectExpData = m_memory.Alloc<rectData_s>();

            if (token.IsCaseInsensitive("X"))
                return ReadExpression(item.rectExpData->rectXExp);
            if (token.IsCaseInsensitive("Y"))
                return ReadExpression(item.rectExpData->rectYExp);
            if (token.IsCaseInsensitive("W"))
                return ReadExpression(item.rectExpData->rectWExp);
            if (token.IsCaseInsensitive("H"))
                return ReadExpression(item.rectExpData->rectHExp);

            Error(std::format("Expected 'X', 'Y', 'W', or 'H' after \"exp rect\" but found \"{}\"", token.m_string));
            return false;
        }

        if (token.IsCaseInsensitive("forecolor"))
        {
            if (!ReadToken(token))
            {
                Error("line ended early after \"exp forecolor\"");
                return false;
            }

            if (!token.IsCaseInsensitive("A"))
            {
                Error(std::format("Expected 'A' after \"exp forecolor\" but found \"{}\"", token.m_string));
                return false;
            }

            return ReadExpression(item.forecolorAExp);
        }

        if (token.IsCaseInsensitive("ownerdata"))
        {
            auto* ownerDrawDef = GetOwnerDrawDef(item);
            return ownerDrawDef && ReadExpression(ownerDrawDef->dataExp);
        }

        return false;
    }

    bool MenuFileParser::ItemGameMsgWindowIndex(itemDef_s& item)
    {
        auto* gameMsgDef = GetGameMsgDef(item);
        return gameMsgDef && ParseInt(gameMsgDef->gameMsgWindowIndex);
    }

    bool MenuFileParser::ItemGameMsgWindowMode(itemDef_s& item)
    {
        auto* gameMsgDef = GetGameMsgDef(item);
        return gameMsgDef && ParseInt(gameMsgDef->gameMsgWindowMode);
    }

    bool MenuFileParser::ItemDisableColor(itemDef_s& item)
    {
        return ItemListBoxColor(item, &listBoxDef_s::disableColor);
    }

    bool MenuFileParser::ItemFocusColor(itemDef_s& item)
    {
        return ItemListBoxColor(item, &listBoxDef_s::focusColor);
    }

    bool MenuFileParser::ItemUi3dWindowId(itemDef_s& item)
    {
        return ParseInt(item.ui3dWindowId);
    }

    bool MenuFileParser::ItemState(itemDef_s& item)
    {
        if (m_in_state)
        {
            Error("state blocks cannot be nested");
            return false;
        }

        auto& animStates = *m_current_anim_states;
        const auto setState = [&animStates](const size_t index, animParamsDef_t* state)
        {
            if (animStates.size() <= index)
                animStates.resize(index + 1, nullptr);
            animStates[index] = state;
        };

        if (!item.animInfo)
        {
            item.animInfo = m_memory.Alloc<UIAnimInfo>();
            auto* defaultState = m_memory.Alloc<animParamsDef_t>();
            PropertiesToAnimState(item, *defaultState);
            defaultState->name = m_memory.Dup("Default");
            setState(0, defaultState);
            item.animInfo->animStateCount++;
        }

        const auto stateIndex = static_cast<size_t>(item.animInfo->animStateCount);
        auto* state = m_memory.Alloc<animParamsDef_t>();
        PropertiesToAnimState(item, *state);
        setState(stateIndex, state);

        m_in_state = true;
        const auto success = ParseItemBody(item);
        m_in_state = false;
        if (!success)
            Error("Error parsing state!");

        const auto originalProperties = *state;
        PropertiesToAnimState(item, *state);
        AnimStateToProperties(originalProperties, item);
        item.animInfo->animStateCount++;

        return success;
    }

    bool MenuFileParser::ItemOnEnter(itemDef_s& item)
    {
        if (!item.animInfo || !m_current_anim_states || m_current_anim_states->size() <= static_cast<size_t>(item.animInfo->animStateCount)
            || !(*m_current_anim_states)[item.animInfo->animStateCount])
        {
            Error("onEnter can only be used inside of a state");
            return false;
        }

        auto* state = (*m_current_anim_states)[item.animInfo->animStateCount];
        return ParseEventHandler(state->onEvent, "onEnter");
    }

    const std::unordered_map<std::string, MenuFileParser::ItemKeywordFunc>& MenuFileParser::ItemKeywords()
    {
        static const std::unordered_map<std::string, ItemKeywordFunc> KEYWORDS{
            {"name",                     &MenuFileParser::ItemName                    },
            {"text",                     &MenuFileParser::ItemText                    },
            {"textfile",                 &MenuFileParser::ItemTextFile                },
            {"textsavegame",             &MenuFileParser::ItemTextSaveGame            },
            {"textcinematicsubtitle",    &MenuFileParser::ItemTextCinematicSubtitle   },
            {"group",                    &MenuFileParser::ItemGroup                   },
            {"rect",                     &MenuFileParser::ItemRect                    },
            {"origin",                   &MenuFileParser::ItemOrigin                  },
            {"style",                    &MenuFileParser::ItemStyle                   },
            {"decoration",               &MenuFileParser::ItemDecoration              },
            {"notselectable",            &MenuFileParser::ItemNotSelectable           },
            {"noscrollbars",             &MenuFileParser::ItemNoScrollBars            },
            {"modal",                    &MenuFileParser::ItemModal                   },
            {"frame",                    &MenuFileParser::ItemFrame                   },
            {"noblinkinghighlight",      &MenuFileParser::ItemNoBlinkingHighlight     },
            {"usepaging",                &MenuFileParser::ItemUsePaging               },
            {"autowrapped",              &MenuFileParser::ItemAutoWrapped             },
            {"horizontalscroll",         &MenuFileParser::ItemHorizontalScroll        },
            {"type",                     &MenuFileParser::ItemType                    },
            {"elementwidth",             &MenuFileParser::ItemElementWidth            },
            {"elementheight",            &MenuFileParser::ItemElementHeight           },
            {"feeder",                   &MenuFileParser::ItemSpecial                 },
            {"elementtype",              &MenuFileParser::ItemElementType             },
            {"columns",                  &MenuFileParser::ItemColumns                 },
            {"userarea",                 &MenuFileParser::ItemUserArea                },
            {"menuarea",                 &MenuFileParser::ItemMenuArea                },
            {"menuitemsdef",             &MenuFileParser::ItemMenuItemsDef            },
            {"border",                   &MenuFileParser::ItemBorder                  },
            {"bordersize",               &MenuFileParser::ItemBorderSize              },
            {"visible",                  &MenuFileParser::ItemVisible                 },
            {"visibilitybits",           &MenuFileParser::ItemVisibilityBits          },
            {"ownerdraw",                &MenuFileParser::ItemOwnerDraw               },
            {"align",                    &MenuFileParser::ItemAlign                   },
            {"textalign",                &MenuFileParser::ItemTextAlign               },
            {"textalignx",               &MenuFileParser::ItemTextAlignX              },
            {"textaligny",               &MenuFileParser::ItemTextAlignY              },
            {"textscale",                &MenuFileParser::ItemTextScale               },
            {"textstyle",                &MenuFileParser::ItemTextStyle               },
            {"textfont",                 &MenuFileParser::ItemTextFont                },
            {"backcolor",                &MenuFileParser::ItemBackColor               },
            {"forecolor",                &MenuFileParser::ItemForeColor               },
            {"bordercolor",              &MenuFileParser::ItemBorderColor             },
            {"outlinecolor",             &MenuFileParser::ItemOutlineColor            },
            {"rotation",                 &MenuFileParser::ItemRotation                },
            {"background",               &MenuFileParser::ItemBackground              },
            {"onfocus",                  &MenuFileParser::ItemOnFocus                 },
            {"leavefocus",               &MenuFileParser::ItemLeaveFocus              },
            {"mouseenter",               &MenuFileParser::ItemMouseEnter              },
            {"mouseexit",                &MenuFileParser::ItemMouseExit               },
            {"mouseentertext",           &MenuFileParser::ItemMouseEnterText          },
            {"mouseexittext",            &MenuFileParser::ItemMouseExitText           },
            {"action",                   &MenuFileParser::ItemAction                  },
            {"accept",                   &MenuFileParser::ItemAccept                  },
            {"special",                  &MenuFileParser::ItemSpecial                 },
            {"dvar",                     &MenuFileParser::ItemDvar                    },
            {"maxchars",                 &MenuFileParser::ItemMaxChars                },
            {"maxcharsgotonext",         &MenuFileParser::ItemMaxCharsGotoNext        },
            {"maxpaintchars",            &MenuFileParser::ItemMaxPaintChars           },
            {"focussound",               &MenuFileParser::ItemFocusSound              },
            {"dvarfloat",                &MenuFileParser::ItemDvarFloat               },
            {"dvarstrlist",              &MenuFileParser::ItemDvarStrList             },
            {"dvarfloatlist",            &MenuFileParser::ItemDvarFloatList           },
            {"dvarenumlist",             &MenuFileParser::ItemDvarEnumList            },
            {"actiononenterpressonly",   &MenuFileParser::ItemActionOnEnterPressOnly  },
            {"ownerdrawflag",            &MenuFileParser::ItemOwnerDrawFlag           },
            {"enabledvar",               &MenuFileParser::ItemEnableDvar              },
            {"dvartest",                 &MenuFileParser::ItemDvarTest                },
            {"disabledvar",              &MenuFileParser::ItemDisableDvar             },
            {"showdvar",                 &MenuFileParser::ItemShowDvar                },
            {"hidedvar",                 &MenuFileParser::ItemHideDvar                },
            {"focusdvar",                &MenuFileParser::ItemFocusDvar               },
            {"doubleclick",              &MenuFileParser::ItemDoubleClick             },
            {"rightclick",               &MenuFileParser::ItemRightClick              },
            {"execkey",                  &MenuFileParser::ItemExecKey                 },
            {"execkeyint",               &MenuFileParser::ItemExecKeyInt              },
            {"onevent",                  &MenuFileParser::ItemOnEvent                 },
            {"exp",                      &MenuFileParser::ItemExp                     },
            {"gamemsgwindowindex",       &MenuFileParser::ItemGameMsgWindowIndex      },
            {"gamemsgwindowmode",        &MenuFileParser::ItemGameMsgWindowMode       },
            {"selectborder",             &MenuFileParser::ItemSelectBorder            },
            {"elementhighlightcolor",    &MenuFileParser::ItemElementHighlightColor   },
            {"elementbackgroundcolor",   &MenuFileParser::ItemElementBackgroundColor  },
            {"disablecolor",             &MenuFileParser::ItemDisableColor            },
            {"focuscolor",               &MenuFileParser::ItemFocusColor              },
            {"selecticon",               &MenuFileParser::ItemSelectIcon              },
            {"backgrounditemlistbox",    &MenuFileParser::ItemBackgroundItemListbox   },
            {"highlighttexture",         &MenuFileParser::ItemHighlightTexture        },
            {"onlistboxselectionchange", &MenuFileParser::ItemOnListboxSelectionChange},
            {"ui3dwindowid",             &MenuFileParser::ItemUi3dWindowId            },
            {"state",                    &MenuFileParser::ItemState                   },
            {"onenter",                  &MenuFileParser::ItemOnEnter                 },
        };

        return KEYWORDS;
    }
} // namespace menu::t5::parser
