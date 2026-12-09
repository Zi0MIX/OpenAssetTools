#pragma once

#include "Asset/AssetCreationContext.h"
#include "Game/T5/T5.h"
#include "MenuPrecompilerT5.h"
#include "Utils/MemoryManager.h"

#include <array>
#include <optional>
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

    // The values of "assetGlobalDef" that new menus start with
    struct MenuGlobalAssetValues
    {
        float m_fade_clamp = 0.0f;
        int m_fade_cycle = 0;
        float m_fade_amount = 0.0f;
        float m_fade_in_amount = 0.0f;

        bool operator==(const MenuGlobalAssetValues& other) const = default;
    };

    // The values a menu file sets with "assetGlobalDef"
    struct MenuGlobalAssetOverrides
    {
        std::optional<float> m_fade_clamp;
        std::optional<int> m_fade_cycle;
        std::optional<float> m_fade_amount;
        std::optional<float> m_fade_in_amount;

        void ApplyTo(MenuGlobalAssetValues& values) const
        {
            if (m_fade_clamp)
                values.m_fade_clamp = *m_fade_clamp;
            if (m_fade_cycle)
                values.m_fade_cycle = *m_fade_cycle;
            if (m_fade_amount)
                values.m_fade_amount = *m_fade_amount;
            if (m_fade_in_amount)
                values.m_fade_in_amount = *m_fade_in_amount;
        }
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
        MenuGlobalAssetValues m_global_values;

        // What the menu file that is being parsed set with "assetGlobalDef", so it can be applied again when the file is reused
        MenuGlobalAssetOverrides m_file_overrides;

        std::array<ConditionStackMember, 64> m_condition_stack{};

        // Whether a material was already missing, which explains where materials of the game are found
        bool m_reported_missing_material = false;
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
         * \brief Parses all menus of a menu file.
         * \param precompiler The precompiler that reads the menu file.
         * \param menus Receives the parsed menus.
         * \return \c true when the whole file was parsed without errors.
         */
        bool ParseMenuFile(MenuPrecompiler& precompiler, std::vector<ParsedMenu>& menus);

    private:
        MemoryManager& m_memory;
        AssetCreationContext& m_context;
        MenuLoadState& m_load_state;
    };
} // namespace menu::t5
