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
    bool MenuFileParser::SetListBoxFlag(itemDef_s& item, int listBoxDef_s::* member)
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        if (!listBox)
            return false;

        listBox->*member = 1;
        return true;
    }

    bool MenuFileParser::ItemNotSelectable(itemDef_s& item)
    {
        return SetListBoxFlag(item, &listBoxDef_s::notselectable);
    }

    bool MenuFileParser::ItemNoScrollBars(itemDef_s& item)
    {
        return SetListBoxFlag(item, &listBoxDef_s::noScrollBars);
    }

    bool MenuFileParser::ItemNoBlinkingHighlight(itemDef_s& item)
    {
        return SetListBoxFlag(item, &listBoxDef_s::noBlinkingHighlight);
    }

    bool MenuFileParser::ItemUsePaging(itemDef_s& item)
    {
        return SetListBoxFlag(item, &listBoxDef_s::usePaging);
    }

    bool MenuFileParser::ItemElementWidth(itemDef_s& item)
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseFloat(listBox->elementWidth);
    }

    bool MenuFileParser::ItemElementHeight(itemDef_s& item)
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseFloat(listBox->elementHeight);
    }

    bool MenuFileParser::ItemSpecial(itemDef_s& item)
    {
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseFloat(listBox->special);
    }

    bool MenuFileParser::ItemElementType(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* listBox = GetListBoxDef(item);
        if (!listBox)
            return false;

        // The game ignores values it cannot parse
        const auto parseElementStyle = [this](int& elementStyle)
        {
            return WithFailuresTolerated(
                [&]
                {
                    return ParseInt(elementStyle);
                });
        };

        parseElementStyle(listBox->columnInfo[0].elementStyle);
        for (auto i = 1; i < MAX_LISTBOX_COLUMNS; i++)
            listBox->columnInfo[i].elementStyle = listBox->columnInfo[0].elementStyle;

        for (auto i = 1; i < listBox->numColumns && i < MAX_LISTBOX_COLUMNS; i++)
        {
            listBox->columnInfo[i].elementStyle = 0;
            parseElementStyle(listBox->columnInfo[i].elementStyle);
        }

        return true;
    }

    bool MenuFileParser::ItemColumns(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* listBox = GetListBoxDef(item);
        if (!listBox)
            return false;

        auto count = 0;
        if (!ParseInt(count))
            return false;

        count = std::min(count, MAX_LISTBOX_COLUMNS);
        if (!CanSetColumnCount(*listBox, count, "columns"))
            return false;

        listBox->numColumns = count;
        for (auto i = 0; i < count; i++)
        {
            auto pos = 0;
            auto width = 0;
            auto maxChars = 0;
            if (!ParseInt(pos) || !ParseInt(width) || !ParseInt(maxChars))
                return false;

            auto& column = listBox->columnInfo[i];
            column.rect.x = static_cast<float>(pos);
            column.rect.w = static_cast<float>(width);
            column.rect.h = listBox->elementHeight;
            column.maxChars = maxChars;

            auto align = 0;
            column.rect.horzAlign = ParseOptionalIntOnLine(align) ? align : 0;
        }

        return true;
    }

    void MenuFileParser::AllocMenuRows(listBoxDef_s& listBox, const int cellCount) const
    {
        listBox.rows = listBox.maxRows > 0 ? m_memory.Alloc<MenuRow>(static_cast<size_t>(listBox.maxRows)) : nullptr;
        for (auto i = 0; i < listBox.maxRows; i++)
            listBox.rows[i].cells = cellCount > 0 ? m_memory.Alloc<MenuCell>(static_cast<size_t>(cellCount)) : nullptr;
    }

    char* MenuFileParser::AllocCellString(const int maxChars) const
    {
        return maxChars > 0 ? static_cast<char*>(m_memory.AllocRaw(static_cast<size_t>(maxChars))) : nullptr;
    }

    bool MenuFileParser::CanSetColumnCount(const listBoxDef_s& listBox, const int count, const char* keyword) const
    {
        if (count < 0)
        {
            Error(std::format("{} has a negative number of columns", keyword));
            return false;
        }

        if (listBox.rows && listBox.maxRows > 0 && count != listBox.numColumns)
        {
            Error(std::format("{} cannot change the number of columns after menuarea or menuitemsdef created the rows", keyword));
            return false;
        }

        return true;
    }

    bool MenuFileParser::CheckRowMemory(const int maxRows, const std::vector<int>& cellMaxChars, const size_t extraBytesPerRow) const
    {
        // 64 bit arithmetic so the sum cannot overflow like size_t on x86, compared by division so the product cannot either
        auto bytesPerRow = static_cast<uint64_t>(sizeof(MenuRow) + cellMaxChars.size() * sizeof(MenuCell) + extraBytesPerRow);
        for (const auto maxChars : cellMaxChars)
        {
            if (maxChars < 0)
            {
                Error(std::format("list box cells cannot have a negative maxChars ({})", maxChars));
                return false;
            }
            bytesPerRow += static_cast<uint64_t>(maxChars);
        }

        if (maxRows > 0 && bytesPerRow > MAX_LISTBOX_ROWS_MEMORY / static_cast<uint64_t>(maxRows))
        {
            Error(std::format("list box with {} rows of {} bytes needs more memory than the game can provide", maxRows, bytesPerRow));
            return false;
        }

        return true;
    }

    bool MenuFileParser::ItemUserArea(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* listBox = GetListBoxDef(item);
        if (!listBox)
            return false;

        auto count = 0;
        if (!ParseInt(count))
            return false;

        count = std::min(count, MAX_LISTBOX_COLUMNS);
        if (!CanSetColumnCount(*listBox, count, "userarea"))
            return false;

        listBox->numColumns = count;
        for (auto i = 0; i < count; i++)
        {
            auto x = 0.0f;
            auto y = 0.0f;
            auto w = 0.0f;
            auto h = 0.0f;
            auto maxChars = 0;
            if (!ParseFloat(x) || !ParseFloat(y) || !ParseFloat(w) || !ParseFloat(h) || !ParseInt(maxChars))
                return false;

            auto& column = listBox->columnInfo[i];
            column.rect.x = x;
            column.rect.y = y;
            column.rect.w = w;
            column.rect.h = h;
            column.maxChars = maxChars;

            auto align = 0;
            column.rect.horzAlign = ParseOptionalIntOnLine(align) ? align : 0;
            column.rect.vertAlign = ParseOptionalIntOnLine(align) ? align : 4;
        }

        return true;
    }

    bool MenuFileParser::ItemMenuArea(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
            return false;

        auto* listBox = GetListBoxDef(item);
        if (!listBox)
            return false;

        auto maxRows = 0;
        auto numColumns = 0;
        if (!ParseInt(maxRows) || !ParseInt(numColumns))
            return false;

        if (numColumns < 0 || numColumns > MAX_LISTBOX_COLUMNS || maxRows < 0)
        {
            Error("menuarea has an invalid number of rows or columns");
            return false;
        }

        struct MenuAreaColumn
        {
            rectDef_s m_rect;
            int m_max_chars;
            int m_cell_type;
        };

        std::vector<MenuAreaColumn> columns(static_cast<size_t>(numColumns));
        std::vector<int> cellMaxChars;
        for (auto& column : columns)
        {
            column = {};
            if (!ParseFloat(column.m_rect.x) || !ParseFloat(column.m_rect.y) || !ParseFloat(column.m_rect.w) || !ParseFloat(column.m_rect.h)
                || !ParseInt(column.m_max_chars) || !ParseIntOnLine(column.m_rect.horzAlign) || !ParseIntOnLine(column.m_rect.vertAlign)
                || !ParseIntOnLine(column.m_cell_type))
            {
                return false;
            }

            cellMaxChars.emplace_back(column.m_max_chars);
        }

        if (!CheckRowMemory(maxRows, cellMaxChars, 0))
            return false;

        listBox->maxRows = maxRows;
        listBox->numColumns = numColumns;
        listBox->rowCount = 0;
        AllocMenuRows(*listBox, numColumns);

        for (auto k = 0; k < numColumns; k++)
        {
            const auto& column = columns[k];
            listBox->columnInfo[k].rect = column.m_rect;
            listBox->columnInfo[k].maxChars = column.m_max_chars;

            for (auto j = 0; j < maxRows; j++)
            {
                auto& cell = listBox->rows[j].cells[k];
                cell.maxChars = column.m_max_chars;
                cell.stringValue = AllocCellString(column.m_max_chars);
                cell.type = column.m_cell_type;
            }
        }

        return true;
    }

    bool MenuFileParser::ParseMenuColDef(listBoxDef_s& listBox, std::vector<MenuCell>& cells)
    {
        auto columnType = 0;
        auto maxChars = 50;
        rectDef_s rect{};
        rect.vertAlign = 4;

        MenuToken token;
        if (!ReadToken(token) || !token.IsCaseInsensitive("{"))
        {
            Error("menuColDef Error: Expected '{'");
            return false;
        }

        // The engine accepts any key here but only reads a type after "type"
        if (ReadToken(token) && token.IsCaseInsensitive("type") && !ParseInt(columnType))
        {
            Error("menuColDef Error: Expected 'type'.");
            return false;
        }

        if (columnType >= 0 && columnType <= 5 && ReadToken(token) && token.IsCaseInsensitive("rect") && !ParseRect(rect))
        {
            Error("menuColDef Error: Expected 'rect'");
            return false;
        }

        if (ReadToken(token) && token.IsCaseInsensitive("maxChars") && !ParseInt(maxChars))
        {
            Error("menuColDef Error: Expected 'maxChars'");
            return false;
        }

        if (!ReadToken(token) || !token.IsCaseInsensitive("}"))
        {
            Error("menuColDef Error: Expected '}'");
            return false;
        }

        MenuCell cell{};
        cell.maxChars = maxChars;
        cell.type = columnType;
        cells.emplace_back(cell);

        if (listBox.maxRows > 0 && listBox.numColumns < MAX_LISTBOX_COLUMNS)
        {
            auto& column = listBox.columnInfo[listBox.numColumns];
            column.maxChars = maxChars;
            column.rect = rect;
        }

        listBox.numColumns++;
        return true;
    }

    bool MenuFileParser::ItemMenuItemsDef(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!item.typeData.data)
        {
            Error("menuItemDef Error: Validate Type Data Failed.");
            return false;
        }

        auto* listBox = GetListBoxDef(item);
        if (!listBox)
        {
            Error("menuItemDef Error: No listBoxDef found in itemDef.");
            return false;
        }

        MenuToken token;
        if (!ReadToken(token) || !token.IsCaseInsensitive("{") || !ReadToken(token) || !token.IsCaseInsensitive("maxRows") || !ParseInt(listBox->maxRows))
        {
            Error("menuItemDef Error: Expected 'maxRows' <maxRows>");
            return false;
        }

        if (listBox->maxRows < 0)
        {
            Error("menuItemsDef has a negative number of rows");
            return false;
        }

        listBox->rowCount = 0;
        listBox->numColumns = 0;

        std::vector<MenuCell> cells;
        if (!ReadToken(token))
        {
            Error("menuItemDef Error: end of file inside menuitemsdef");
            return false;
        }

        while (token.IsCaseInsensitive("menuColDef") && cells.size() < MAX_LISTBOX_COLUMNS)
        {
            if (!ParseMenuColDef(*listBox, cells))
            {
                Error("menuItemDef Error: Failed parsing menuColDef");
                return false;
            }

            if (!ReadToken(token))
            {
                Error("menuItemDef Error: Could not parse key.");
                return false;
            }
        }

        if (!token.IsCaseInsensitive("}"))
        {
            Error("menuItemDef Error: Expected '}'");
            return false;
        }

        std::vector<int> cellMaxChars;
        for (const auto& cell : cells)
            cellMaxChars.emplace_back(cell.maxChars);
        if (!CheckRowMemory(listBox->maxRows, cellMaxChars, 64))
            return false;

        const auto cellCount = static_cast<int>(cells.size());
        AllocMenuRows(*listBox, cellCount);
        for (auto i = 0; i < listBox->maxRows; i++)
        {
            auto& row = listBox->rows[i];
            row.eventName = static_cast<char*>(m_memory.AllocRaw(32));
            row.onFocusEventName = static_cast<char*>(m_memory.AllocRaw(32));
            for (auto j = 0; j < cellCount; j++)
            {
                row.cells[j].maxChars = cells[j].maxChars;
                row.cells[j].type = cells[j].type;
                row.cells[j].stringValue = AllocCellString(cells[j].maxChars);
            }
        }

        return true;
    }

    bool MenuFileParser::ItemListBoxEvent(itemDef_s& item, const char* name)
    {
        ValidateTypeData(item);
        if (!item.typeData.data || !GetListBoxDef(item))
            return false;

        return ParseEventHandler(item.onEvent, name);
    }

    bool MenuFileParser::ItemDoubleClick(itemDef_s& item)
    {
        return ItemListBoxEvent(item, "doubleClick");
    }

    bool MenuFileParser::ItemRightClick(itemDef_s& item)
    {
        return ItemListBoxEvent(item, "RightClick");
    }

    bool MenuFileParser::ItemListBoxColor(itemDef_s& item, float (listBoxDef_s::*member)[4])
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseColor(listBox->*member);
    }

    bool MenuFileParser::ItemSelectBorder(itemDef_s& item)
    {
        return ItemListBoxColor(item, &listBoxDef_s::selectBorder);
    }

    bool MenuFileParser::ItemElementHighlightColor(itemDef_s& item)
    {
        return ItemListBoxColor(item, &listBoxDef_s::elementHighlightColor);
    }

    bool MenuFileParser::ItemElementBackgroundColor(itemDef_s& item)
    {
        return ItemListBoxColor(item, &listBoxDef_s::elementBackgroundColor);
    }

    bool MenuFileParser::ItemSelectIcon(itemDef_s& item)
    {
        ValidateTypeData(item);
        if (!GetListBoxDef(item))
            return false;

        MenuToken token;
        return ReadToken(token);
    }

    bool MenuFileParser::ItemBackgroundItemListbox(itemDef_s& item)
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseMaterial(listBox->backgroundItemListbox);
    }

    bool MenuFileParser::ItemHighlightTexture(itemDef_s& item)
    {
        ValidateTypeData(item);
        auto* listBox = GetListBoxDef(item);
        return listBox && ParseMaterial(listBox->highlightTexture);
    }

    bool MenuFileParser::ItemOnListboxSelectionChange(itemDef_s& item)
    {
        return ItemListBoxEvent(item, "onListboxSelectionChange");
    }
} // namespace menu::t5::parser
