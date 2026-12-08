#include "MenuParserT5.h"

#include "MenuFileParserT5.h"

using namespace menu::t5;

MenuParser::MenuParser(MemoryManager& memory, AssetCreationContext& context, MenuLoadState& loadState)
    : m_memory(memory),
      m_context(context),
      m_load_state(loadState)
{
}

bool MenuParser::ParseMenuFile(MenuPrecompiler& precompiler, std::vector<ParsedMenu>& menus)
{
    parser::MenuFileParser parser(m_memory, m_context, m_load_state, precompiler);
    return parser.Parse(menus);
}
