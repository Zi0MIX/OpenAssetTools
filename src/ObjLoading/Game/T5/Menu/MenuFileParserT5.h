#pragma once

#include "Asset/AssetCreationContext.h"
#include "Game/T5/T5.h"
#include "Localize/LocalizeReferenceZoneState.h"
#include "MenuConstantExpressionEvaluatorT5.h"
#include "MenuExpressionCompilerT5.h"
#include "MenuParserCommonT5.h"
#include "MenuParserT5.h"
#include "MenuPrecompilerT5.h"
#include "Utils/MemoryManager.h"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace menu::t5::parser
{
    class MenuFileParser
    {
    public:
        MenuFileParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState, MenuPrecompiler& precompiler);
        bool Parse(std::vector<ParsedMenu>& menus);

        // The keywords of menus and items with the functions that parse them, by lower case name like the game's tables
        using MenuKeywordFunc = bool (MenuFileParser::*)(T5::menuDef_t& menu);
        using ItemKeywordFunc = bool (MenuFileParser::*)(T5::itemDef_s& item);
        static const std::unordered_map<std::string, MenuKeywordFunc>& MenuKeywords();
        static const std::unordered_map<std::string, ItemKeywordFunc>& ItemKeywords();

    private:
        // =========================================================
        // Messages
        // =========================================================

        void Error(const std::string& message) const;
        void ReportError(const std::string& fileName, const int line, const std::string& message) const;

        // An error after which the game continues reading (PC_SourceError without a failure). The file fails once it was read.
        void ErrorAndContinue(const std::string& message);

        template<typename Func> bool WithFailuresTolerated(Func&& func)
        {
            m_tolerated_failure_depth++;
            const auto result = func();
            m_tolerated_failure_depth--;
            return result;
        }

        void Warn(const std::string& message) const;

        // =========================================================
        // Basic parsing
        // =========================================================

        bool ReadToken(MenuToken& token);

        // Reads a token on the current line like PC_ReadLineHandle. A backslash allows continuing on the next line.
        bool ReadTokenOnLine(MenuToken& token);
        void RememberLocalizeReference(const MenuToken& token);

        const char* Dup(const std::string& str) const;
        bool ParseString(const char*& out);
        bool ParseConstantExpression(const bool isFloat, ConstantExpressionEvaluator::Value& value);
        bool ParseInt(int& out);
        bool ParseIntOnLine(int& out);

        // The game uses a default value when the number is missing or cannot be parsed
        bool ParseOptionalIntOnLine(int& out);

        bool ParseFloat(float& out);

        // Reads an integer if the next token is a number. Leaves other tokens to be read again.
        bool ParseFlagOptional(int& out);

        bool ParseByte(char& out);
        bool ParseColor(float (&color)[4]);
        bool ParseRect(T5::rectDef_s& rect);
        bool ParseMaterial(T5::Material*& out);
        void AddDependency(XAssetInfoGeneric* dependency);

        // Appends a token to a script the way the engine reassembles scripts from tokens
        static void AppendScriptToken(std::string& script, const MenuToken& token);

        // A script in braces that is stored as text, like "mouseEnter { play "sound"; }"
        bool ParseScript(const char*& out);

        // =========================================================
        // Expressions
        // =========================================================

        bool ReadExpression(T5::ExpressionStatement& statement);

        // The file name expressions keep for debugging, shared by all expressions of the file
        char* DebugFileName(const std::string& fileName);

        // =========================================================
        // Event scripts
        // =========================================================

        [[nodiscard]] const ConditionStackMember& ConditionStackTop() const;
        bool ConditionStackPush(const T5::ExpressionStatement& condition,
                                const bool fireOnTrue,
                                const bool incrementLevel,
                                const int blockId,
                                const int constructId,
                                const int type);
        void ConditionStackModifyTop();
        bool ConditionStackPopLevel();
        void AddConditionsToScript(T5::GenericEventScript*& baseScript, std::string& accumulatedCommands);
        bool ExpectOpeningBrace(const char* keyword);
        bool ParseEventScript(T5::GenericEventScript*& baseScript);
        bool ParseEventHandler(T5::GenericEventHandler*& handlers, const char* name);
        bool ParseKeyHandler(T5::ItemKeyHandler*& handlers, const int key);
        bool ParseKeyChar(int& key);
        bool ParseVisibilityBits(T5::windowDef_t& window, uint64_t& showBits, uint64_t& hideBits);
        bool ParseVisible(T5::windowDef_t& window, T5::ExpressionStatement& visibleExp);
        bool ParseFrame(T5::windowDef_t& window);

        // =========================================================
        // Asset global def
        // =========================================================

        bool ParseAssetGlobalDef();

        // =========================================================
        // Menus
        // =========================================================

        void InitMenu(T5::menuDef_t& menu) const;
        bool ParseMenuDef(std::vector<ParsedMenu>& menus);
        static void UpdateMenuPosition(T5::menuDef_t& menu);
        bool ParseMenuBody(T5::menuDef_t& menu);
        bool MenuName(T5::menuDef_t& menu);
        bool MenuFullscreen(T5::menuDef_t& menu);
        bool MenuRect(T5::menuDef_t& menu);
        bool MenuStyle(T5::menuDef_t& menu);
        bool MenuVisible(T5::menuDef_t& menu);
        bool MenuVisibilityBits(T5::menuDef_t& menu);
        bool MenuOnOpen(T5::menuDef_t& menu);
        bool MenuOnFocus(T5::menuDef_t& menu);
        bool MenuLeaveFocus(T5::menuDef_t& menu);
        bool MenuOnClose(T5::menuDef_t& menu);
        bool MenuOnEsc(T5::menuDef_t& menu);
        bool MenuBorder(T5::menuDef_t& menu);
        bool MenuBorderSize(T5::menuDef_t& menu);
        bool MenuBackColor(T5::menuDef_t& menu);
        bool MenuForeColor(T5::menuDef_t& menu);
        bool MenuBorderColor(T5::menuDef_t& menu);
        bool MenuFocusColor(T5::menuDef_t& menu);
        bool MenuDisableColor(T5::menuDef_t& menu);
        bool MenuOutlineColor(T5::menuDef_t& menu);
        bool MenuBackground(T5::menuDef_t& menu);
        bool MenuOwnerDraw(T5::menuDef_t& menu);
        bool MenuOwnerDrawFlag(T5::menuDef_t& menu);
        bool MenuOutOfBoundsClick(T5::menuDef_t& menu);
        bool MenuSoundLoop(T5::menuDef_t& menu);
        bool MenuItemDef(T5::menuDef_t& menu);
        bool MenuExp(T5::menuDef_t& menu);
        bool MenuPopup(T5::menuDef_t& menu);
        bool MenuFadeClamp(T5::menuDef_t& menu);
        bool MenuFadeCycle(T5::menuDef_t& menu);
        bool MenuFadeAmount(T5::menuDef_t& menu);
        bool MenuFadeInAmount(T5::menuDef_t& menu);
        bool MenuExecKey(T5::menuDef_t& menu);
        bool MenuExecKeyInt(T5::menuDef_t& menu);
        bool MenuBlurWorld(T5::menuDef_t& menu);
        bool MenuLegacySplitScreenScale(T5::menuDef_t& menu);
        bool MenuHiddenDuringScope(T5::menuDef_t& menu);
        bool MenuHiddenDuringFlashbang(T5::menuDef_t& menu);
        bool MenuHiddenDuringUi(T5::menuDef_t& menu);
        bool MenuAllowedBinding(T5::menuDef_t& menu);
        bool MenuAllowSignIn(T5::menuDef_t& menu);
        bool MenuUi3dWindowId(T5::menuDef_t& menu);
        bool MenuPriority(T5::menuDef_t& menu);
        bool ParsePositiveInt(int& out, const char* name);
        bool ParseSlideDirection(int& out, const char* name);
        bool MenuOpenSlideSpeed(T5::menuDef_t& menu);
        bool MenuCloseSlideSpeed(T5::menuDef_t& menu);
        bool MenuOpenSlideDirection(T5::menuDef_t& menu);
        bool MenuCloseSlideDirection(T5::menuDef_t& menu);
        bool MenuOpenFadingTime(T5::menuDef_t& menu);
        bool MenuCloseFadingTime(T5::menuDef_t& menu);
        bool MenuControl(T5::menuDef_t& menu);
        bool MenuFrame(T5::menuDef_t& menu);

        // =========================================================
        // Items
        // =========================================================

        static void InitItem(T5::itemDef_s& item, const int imageTrack);

        template<typename... T> void* AllocLargest()
        {
            constexpr auto size = std::max({sizeof(T)...});
            return m_memory.AllocRaw(size);
        }

        T5::textDef_s* AllocTextDef();
        T5::focusItemDef_s* AllocFocusItemDef();
        void* AllocFocusTypeData();

        // Item_ValidateTypeData. Type data is always allocated at the size of its largest union member.
        // Changing the type after the type data exists is an error in ItemType.
        void ValidateTypeData(T5::itemDef_s& item);

        // Neither the engine nor the zone format can load the type data of some types, do not write it
        void FinalizeItemTypeData(T5::itemDef_s& item) const;

        T5::textDef_s* GetTextDef(const T5::itemDef_s& item) const;
        T5::focusItemDef_s* GetFocusItemDef(const T5::itemDef_s& item) const;
        T5::listBoxDef_s* GetListBoxDef(const T5::itemDef_s& item) const;
        T5::editFieldDef_s* GetEditFieldDef(const T5::itemDef_s& item) const;
        T5::multiDef_s* GetMultiDef(const T5::itemDef_s& item) const;
        T5::enumDvarDef_s* GetEnumDvarDef(const T5::itemDef_s& item) const;
        T5::gameMsgDef_s* GetGameMsgDef(const T5::itemDef_s& item) const;
        T5::ownerDrawDef_s* GetOwnerDrawDef(const T5::itemDef_s& item) const;
        bool ParseItemBody(T5::itemDef_s& item);
        bool ItemName(T5::itemDef_s& item);
        bool ItemText(T5::itemDef_s& item);
        bool ItemTextFile(T5::itemDef_s& item);
        bool ItemTextSaveGame(T5::itemDef_s& item);
        bool ItemTextCinematicSubtitle(T5::itemDef_s& item);
        bool ItemGroup(T5::itemDef_s& item);
        bool ItemRect(T5::itemDef_s& item);
        bool ItemOrigin(T5::itemDef_s& item);
        bool ItemStyle(T5::itemDef_s& item);
        bool ItemDecoration(T5::itemDef_s& item);
        bool SetListBoxFlag(T5::itemDef_s& item, int T5::listBoxDef_s::* member);
        bool ItemNotSelectable(T5::itemDef_s& item);
        bool ItemNoScrollBars(T5::itemDef_s& item);
        bool ItemModal(T5::itemDef_s& item);
        bool ItemFrame(T5::itemDef_s& item);
        bool ItemNoBlinkingHighlight(T5::itemDef_s& item);
        bool ItemUsePaging(T5::itemDef_s& item);
        bool ItemAutoWrapped(T5::itemDef_s& item);
        bool ItemHorizontalScroll(T5::itemDef_s& item);
        bool ItemType(T5::itemDef_s& item);
        bool ItemElementWidth(T5::itemDef_s& item);
        bool ItemElementHeight(T5::itemDef_s& item);
        bool ItemSpecial(T5::itemDef_s& item);
        bool ItemElementType(T5::itemDef_s& item);
        bool ItemColumns(T5::itemDef_s& item);
        void AllocMenuRows(T5::listBoxDef_s& listBox, const int cellCount) const;
        char* AllocCellString(const int maxChars) const;

        // The cells of list box rows are written with the number of columns, so it must match the cells that were allocated
        bool CanSetColumnCount(const T5::listBoxDef_s& listBox, const int count, const char* keyword) const;

        bool CheckRowMemory(const int maxRows, const std::vector<int>& cellMaxChars, const size_t extraBytesPerRow) const;
        bool ItemUserArea(T5::itemDef_s& item);
        bool ItemMenuArea(T5::itemDef_s& item);
        bool ParseMenuColDef(T5::listBoxDef_s& listBox, std::vector<T5::MenuCell>& cells);
        bool ItemMenuItemsDef(T5::itemDef_s& item);
        bool ItemBorder(T5::itemDef_s& item);
        bool ItemBorderSize(T5::itemDef_s& item);
        bool ItemVisible(T5::itemDef_s& item);
        bool ItemVisibilityBits(T5::itemDef_s& item);
        bool ItemOwnerDraw(T5::itemDef_s& item);
        bool ItemAlign(T5::itemDef_s& item);
        bool ItemTextAlign(T5::itemDef_s& item);
        bool ItemTextAlignX(T5::itemDef_s& item);
        bool ItemTextAlignY(T5::itemDef_s& item);
        bool ItemTextScale(T5::itemDef_s& item);
        bool ItemTextStyle(T5::itemDef_s& item);
        bool ItemTextFont(T5::itemDef_s& item);
        bool ItemBackColor(T5::itemDef_s& item);
        bool ItemForeColor(T5::itemDef_s& item);
        bool ItemBorderColor(T5::itemDef_s& item);
        bool ItemOutlineColor(T5::itemDef_s& item);
        bool ItemRotation(T5::itemDef_s& item);
        bool ItemBackground(T5::itemDef_s& item);
        bool ItemOnFocus(T5::itemDef_s& item);
        bool ItemLeaveFocus(T5::itemDef_s& item);
        bool ItemFocusScript(T5::itemDef_s& item, const char* T5::focusItemDef_s::* member);
        bool ItemMouseEnter(T5::itemDef_s& item);
        bool ItemMouseExit(T5::itemDef_s& item);
        bool ItemMouseEnterText(T5::itemDef_s& item);
        bool ItemMouseExitText(T5::itemDef_s& item);
        bool ItemAction(T5::itemDef_s& item);
        bool ItemAccept(T5::itemDef_s& item);
        bool ItemDvar(T5::itemDef_s& item);
        bool ItemMaxChars(T5::itemDef_s& item);
        bool ItemMaxCharsGotoNext(T5::itemDef_s& item);
        bool ItemMaxPaintChars(T5::itemDef_s& item);
        bool ItemFocusSound(T5::itemDef_s& item);
        bool ItemDvarFloat(T5::itemDef_s& item);
        T5::multiDef_s* PrepareMulti(T5::itemDef_s& item);
        bool ItemDvarStrList(T5::itemDef_s& item);
        bool ItemDvarFloatList(T5::itemDef_s& item);
        bool ItemDvarEnumList(T5::itemDef_s& item);
        bool ItemActionOnEnterPressOnly(T5::itemDef_s& item);
        bool ItemOwnerDrawFlag(T5::itemDef_s& item);
        bool ItemDvarScript(T5::itemDef_s& item, const int flag);
        bool ItemEnableDvar(T5::itemDef_s& item);
        bool ItemDvarTest(T5::itemDef_s& item);
        bool ItemDisableDvar(T5::itemDef_s& item);
        bool ItemShowDvar(T5::itemDef_s& item);
        bool ItemHideDvar(T5::itemDef_s& item);
        bool ItemFocusDvar(T5::itemDef_s& item);
        bool ItemListBoxEvent(T5::itemDef_s& item, const char* name);
        bool ItemDoubleClick(T5::itemDef_s& item);
        bool ItemRightClick(T5::itemDef_s& item);
        bool ItemExecKey(T5::itemDef_s& item);
        bool ItemExecKeyInt(T5::itemDef_s& item);
        bool ItemOnEvent(T5::itemDef_s& item);
        bool ItemExp(T5::itemDef_s& item);
        bool ItemGameMsgWindowIndex(T5::itemDef_s& item);
        bool ItemGameMsgWindowMode(T5::itemDef_s& item);
        bool ItemListBoxColor(T5::itemDef_s& item, float (T5::listBoxDef_s::*member)[4]);
        bool ItemSelectBorder(T5::itemDef_s& item);
        bool ItemElementHighlightColor(T5::itemDef_s& item);
        bool ItemElementBackgroundColor(T5::itemDef_s& item);
        bool ItemDisableColor(T5::itemDef_s& item);
        bool ItemFocusColor(T5::itemDef_s& item);

        // The engine reads the material name but never assigns it
        bool ItemSelectIcon(T5::itemDef_s& item);

        bool ItemBackgroundItemListbox(T5::itemDef_s& item);
        bool ItemHighlightTexture(T5::itemDef_s& item);
        bool ItemOnListboxSelectionChange(T5::itemDef_s& item);
        bool ItemUi3dWindowId(T5::itemDef_s& item);
        bool ItemState(T5::itemDef_s& item);
        bool ItemOnEnter(T5::itemDef_s& item);
        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        MenuLoadState& m_load_state;
        std::unordered_map<std::string, char*> m_debug_file_names;
        MenuPrecompiler& m_precompiler;
        LocalizeReferenceZoneState& m_localize_references;
        MenuExpressionCompiler m_expression_compiler;
        size_t m_condition_stack_size;
        std::vector<T5::itemDef_s*> m_current_items;
        std::vector<T5::animParamsDef_t*>* m_current_anim_states = nullptr;
        bool m_in_state = false;
        int m_tolerated_failure_depth = 0;
        bool m_continued_after_error = false;
        unsigned m_continued_error_count = 0u;
        std::vector<XAssetInfoGeneric*> m_current_dependencies;
        std::unordered_set<XAssetInfoGeneric*> m_current_dependency_set;
    };
} // namespace menu::t5::parser
