#pragma once

#include "Asset/AssetCreationContext.h"
#include "Game/T5/T5.h"
#include "Parsing/IParserLineStream.h"
#include "Utils/MemoryManager.h"

#include <array>
#include <vector>

namespace menu::t5
{
    // One entry of the condition stack the engine uses to compile if/elseif/else blocks of event scripts
    struct ConditionStackMember
    {
        T5::ExpressionStatement m_condition{};
        bool m_fire_on_true = false;
        int m_block_id = 0;
        int m_construct_id = 0;
        int m_type = 0;
        int m_level = 0;
    };

    /**
     * \brief State that lives as long as the engine keeps it while loading menus.
     *
     * The global asset values set with "assetGlobalDef" apply to all menus that are loaded after them
     * as part of the same menu list. The engine never clears its condition stack, so the condition of an
     * "else" block is whatever was last stored at its stack depth. Neither has any visible effect at runtime
     * but both end up in compiled menus.
     */
    struct MenuLoadState
    {
        float m_fade_clamp = 0.0f;
        int m_fade_cycle = 0;
        float m_fade_amount = 0.0f;
        float m_fade_in_amount = 0.0f;

        std::array<ConditionStackMember, 64> m_condition_stack{};
    };

    struct ParsedMenu
    {
        T5::menuDef_t* m_menu;
        std::vector<XAssetInfoGeneric*> m_dependencies;
    };

    /**
     * \brief Compiles T5 menu files (.menu) into menu assets the way the engine's menu parser does.
     */
    class MenuParser
    {
    public:
        MenuParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState);

        /**
         * \brief Parses all menus of a preprocessed menu file.
         * \param stream The preprocessed menu file.
         * \param menus Receives the parsed menus.
         * \return \c true when the whole file was parsed without errors.
         */
        bool ParseMenuFile(IParserLineStream& stream, std::vector<ParsedMenu>& menus);

    private:
        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        MenuLoadState& m_load_state;
    };
} // namespace menu::t5
