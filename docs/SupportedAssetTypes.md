# Supported Asset Types

All asset types are supported to be loaded from other fastfiles in memory. The following section specify which assets
are supported to be dumped to disk (using `Unlinker`) and loaded from disk (using `Linker`):

- ❌ = Currently unsupported
- ✅ = Supported
- ⁉️ = Partial support

## IW3 (Call of Duty 4: Modern Warfare)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ✅              | ✅              | For shaders: only dumps/loads shader bytecode.                               |
| GfxImage             | ✅              | ✅              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndCurve             | ✅              | ✅              |                                                                              |
| LoadedSound          | ✅              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ✅              | ✅              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t            | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ✅              | ✅              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |

## IW4 (Call of Duty: Modern Warfare 2)

| Asset Type                | Dumping Support | Loading Support | Notes                                                                        |
|---------------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset                | ✅              | ✅              |                                                                              |
| PhysCollmap               | ❌              | ❌              |                                                                              |
| XAnimParts                | ✅              | ✅              |                                                                              |
| XModel                    | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material                  | ✅              | ✅              |                                                                              |
| MaterialPixelShader       | ✅              | ✅              | Only dumps/loads shader bytecode.                                            |
| MaterialVertexShader      | ✅              | ✅              | Only dumps/loads shader bytecode.                                            |
| MaterialVertexDeclaration | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet      | ✅              | ✅              |                                                                              |
| GfxImage                  | ✅              | ❌              |                                                                              |
| snd_alias_list_t          | ❌              | ❌              |                                                                              |
| SndCurve                  | ✅              | ✅              |                                                                              |
| LoadedSound               | ✅              | ❌              |                                                                              |
| clipMap_t                 | ❌              | ❌              |                                                                              |
| ComWorld                  | ❌              | ❌              |                                                                              |
| GameWorldSp               | ❌              | ❌              |                                                                              |
| GameWorldMp               | ❌              | ❌              |                                                                              |
| MapEnts                   | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                    |
| FxWorld                   | ❌              | ❌              |                                                                              |
| GfxWorld                  | ❌              | ❌              |                                                                              |
| GfxLightDef               | ✅              | ✅              |                                                                              |
| Font_s                    | ✅              | ✅              |                                                                              |
| MenuList                  | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t                 | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry             | ✅              | ✅              |                                                                              |
| WeaponCompleteDef         | ✅              | ✅              |                                                                              |
| FxEffectDef               | ❌              | ❌              |                                                                              |
| FxImpactTable             | ❌              | ❌              |                                                                              |
| RawFile                   | ✅              | ✅              |                                                                              |
| StringTable               | ✅              | ✅              |                                                                              |
| LeaderboardDef            | ✅              | ✅              |                                                                              |
| StructuredDataDefSet      | ✅              | ✅              | The format is custom due to lacking information about original format.       |
| TracerDef                 | ✅              | ✅              |                                                                              |
| VehicleDef                | ✅              | ✅              |                                                                              |
| AddonMapEnts              | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                   |

## IW5 (Call of Duty: Modern Warfare 3)

| Asset Type                | Dumping Support | Loading Support | Notes                                                                                                         |
|---------------------------|-----------------|-----------------|---------------------------------------------------------------------------------------------------------------|
| PhysPreset                | ✅              | ✅              |                                                                                                               |
| PhysCollmap               | ❌              | ❌              |                                                                                                               |
| XAnimParts                | ✅              | ✅              |                                                                                                               |
| XModelSurfs               | ❌              | ❌              |                                                                                                               |
| XModel                    | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.                                  |
| Material                  | ✅              | ✅              |                                                                                                               |
| MaterialPixelShader       | ❌              | ❌              |                                                                                                               |
| MaterialVertexShader      | ❌              | ❌              |                                                                                                               |
| MaterialVertexDeclaration | ❌              | ❌              |                                                                                                               |
| MaterialTechniqueSet      | ❌              | ❌              |                                                                                                               |
| GfxImage                  | ✅              | ✅              |                                                                                                               |
| snd_alias_list_t          | ❌              | ❌              |                                                                                                               |
| SndCurve                  | ✅              | ✅              |                                                                                                               |
| LoadedSound               | ✅              | ❌              |                                                                                                               |
| clipMap_t                 | ❌              | ❌              |                                                                                                               |
| ComWorld                  | ❌              | ❌              |                                                                                                               |
| GlassWorld                | ❌              | ❌              |                                                                                                               |
| PathData                  | ❌              | ❌              |                                                                                                               |
| VehicleTrack              | ❌              | ❌              |                                                                                                               |
| MapEnts                   | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                                                     |
| FxWorld                   | ❌              | ❌              |                                                                                                               |
| GfxWorld                  | ❌              | ❌              |                                                                                                               |
| GfxLightDef               | ✅              | ✅              |                                                                                                               |
| Font_s                    | ✅              | ✅              |                                                                                                               |
| MenuList                  | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.                                       |
| menuDef_t                 | ✅              | ✅              | See menulist.                                                                                                 |
| LocalizeEntry             | ✅              | ✅              |                                                                                                               |
| WeaponAttachment          | ✅              | ✅              |                                                                                                               |
| WeaponCompleteDef         | ✅              | ✅              |                                                                                                               |
| FxEffectDef               | ❌              | ❌              |                                                                                                               |
| FxImpactTable             | ❌              | ❌              |                                                                                                               |
| SurfaceFxTable            | ❌              | ❌              |                                                                                                               |
| RawFile                   | ✅              | ✅              |                                                                                                               |
| ScriptFile                | ⁉️               | ⁉️               | Can only be dumped/loaded as binary. Editing is possible with [GSC-Tool](https://github.com/xensik/gsc-tool). |
| StringTable               | ✅              | ✅              |                                                                                                               |
| LeaderboardDef            | ✅              | ✅              |                                                                                                               |
| StructuredDataDefSet      | ❌              | ❌              |                                                                                                               |
| TracerDef                 | ✅              | ✅              |                                                                                                               |
| VehicleDef                | ✅              | ✅              |                                                                                                               |
| AddonMapEnts              | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                                                    |

## QOS (007: Quantum of Solace)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ❌              | ❌              |                                                                              |
| PhysConstraints      | ❌              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ❌              | ❌              |                                                                              |
| XModel               | ✅              | ❌              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ❌              | ❌              |                                                                              |
| MaterialTechniqueSet | ❌              | ❌              |                                                                              |
| GfxImage             | ✅              | ❌              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndCurve             | ❌              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ❌              | ❌              |                                                                              |
| Font_s               | ✅              | ❌              |                                                                              |
| MenuList             | ❌              | ❌              |                                                                              |
| menuDef_t            | ❌              | ❌              |                                                                              |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ❌              | ❌              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| XmlTree              | ❌              | ❌              |                                                                              |
| SceneAnimation       | ❌              | ❌              |                                                                              |
| Cutscene             | ❌              | ❌              |                                                                              |
| CustomCamera         | ❌              | ❌              |                                                                              |

## T4 (Call of Duty: World at War)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| PhysConstraints      | ✅              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ❌              | ❌              |                                                                              |
| GfxImage             | ✅              | ✅              |                                                                              |
| snd_alias_list_t     | ❌              | ❌              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| LoadedSound          | ✅              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ✅              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ❌              | ❌              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.      |
| menuDef_t            | ✅              | ✅              | See menulist.                                                                |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponDef            | ✅              | ✅              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| PackIndex            | ❌              | ❌              |                                                                              |

## T5 (Call of Duty: Black Ops)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                        |
|----------------------|-----------------|-----------------|------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                              |
| PhysConstraints      | ✅              | ❌              |                                                                              |
| DestructibleDef      | ❌              | ❌              |                                                                              |
| XAnimParts           | ✅              | ✅              |                                                                              |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`. |
| Material             | ✅              | ✅              |                                                                              |
| MaterialTechniqueSet | ✅              | ❌              | For shaders: only dumps/loads shader bytecode.                               |
| GfxImage             | ✅              | ❌              | A few special image encodings are not yet supported.                         |
| SndBank              | ❌              | ❌              |                                                                              |
| SndPatch             | ❌              | ❌              |                                                                              |
| clipMap_t            | ❌              | ❌              |                                                                              |
| ComWorld             | ❌              | ❌              |                                                                              |
| GameWorldSp          | ❌              | ❌              |                                                                              |
| GameWorldMp          | ❌              | ❌              |                                                                              |
| MapEnts              | ✅              | ❌              |                                                                              |
| GfxWorld             | ❌              | ❌              |                                                                              |
| GfxLightDef          | ✅              | ✅              |                                                                              |
| Font_s               | ✅              | ✅              |                                                                              |
| MenuList             | ❌              | ✅              | Menu files and `.txt` menu lists are compiled like the original linker.      |
| menuDef_t            | ❌              | ✅              | See menulist.                                                                |
| LocalizeEntry        | ✅              | ✅              |                                                                              |
| WeaponVariantDef     | ✅              | ✅              |                                                                              |
| SndDriverGlobals     | ❌              | ❌              |                                                                              |
| FxEffectDef          | ❌              | ❌              |                                                                              |
| FxImpactTable        | ❌              | ❌              |                                                                              |
| RawFile              | ✅              | ✅              |                                                                              |
| StringTable          | ✅              | ✅              |                                                                              |
| PackIndex            | ❌              | ❌              |                                                                              |
| XGlobals             | ❌              | ❌              |                                                                              |
| ddlRoot_t            | ❌              | ❌              |                                                                              |
| Glasses              | ❌              | ❌              |                                                                              |
| EmblemSet            | ❌              | ❌              |                                                                              |

T5 menus and localized strings:

- A zone definition entry `menulist,<name>` compiles a single menu file when the name ends with `.menu` and a menu list
  otherwise, into a `MenuList` and one `menuDef_t` for each menu in it. `menufile`, the type of these rows in the Mod
  Tools' `mod.csv`, is another name for `menulist`. Like the Mod Tools linker, any other extension is a menu list, so a
  `.inc` file of macros listed as `menufile` loads nothing. [ModdingT5.md](ModdingT5.md) shows how to build a Mod Tools
  mod.
- Menu lists are read like the game reads them: only the files inside of `loadMenu { ... }` blocks are loaded, strings
  unescape `\"` and `\\`, and text without quotes is one token up to the next whitespace, braces and quotes included
  (`loadMenu {"ui/a.menu"}` loads nothing). The list ends at its closing `}` (a token starting with `}`), at an empty
  string and at the end of the file. Text it ignores after that is a warning. A `loadMenu` without `{`, an empty string
  inside of a block and a block that is not closed make the game stop reading the list and are errors. A string that is
  not closed before the end of the file is an error wherever the list reaches it, because the game then reads past the
  end of the file into whatever its buffer holds from earlier files. An empty one is not, it is an empty string that
  ends the list before the game reads any further.
- A menu list has an entry for each menu the game parses, in order. A menu file loaded again adds its menus again, with
  the values of its first load like in the Mod Tools linker. A menu with the name of an earlier one is a warning and its
  entry is the earlier menu, which is the one the game finds by name. The game's own `ui_mp` list has `menu_lb_filter`
  once for each leaderboard file. The Mod Tools linker fails with "duplicate menu name" in that case, unless the same
  file defines the menu again in the same way.
- Comments are removed before anything else is read, like the game does for menu files, included files and menu lists:
  quotes do not protect a comment (`"http://..."` ends at the `//`), a block comment joins the text around it
  on the same line (`1/* */2` is `12`), keeps its newlines and ends with the file it starts in. A NUL character, where the game stops reading, is an error.
- Menu files are read by a port of the game's token based lexer and precompiler, not by a C preprocessor. Every error the
  game's precompiler reports is an error, as is anything that makes the game stop reading or that it handles with
  undefined results. Reading stops at the first error, like in the game. Warnings of the game's precompiler are warnings.
- Errors the game reports while it continues reading the menu file are errors as well, but the rest of the file is still
  read so all of them are reported, like the Mod Tools linker reports a menu load error for each of them: tokens other
  than `menuDef`, `assetGlobalDef` and braces outside of menus (also a `;`), unknown menu, item and `assetGlobalDef`
  keywords, a second `allowedBinding` of a menu, an `ownerdraw` before the item has an owner draw type, rect
  reference points other than 0, 1 and 2, a `type` that changes the type of an item after its type data exists (the
  item keeps its first type until the file fails) and a `textfile` the game cannot read. At most 100 of them are reported
  for each file. A missing `{` after `assetGlobalDef` makes the game stop reading the file and is an error.
- `textfile` reads the text of an item from a file of the search paths when the menu is compiled, like the game does when
  it loads the menu. The text is the whole file up to a NUL character, line breaks and quotes included. A file that
  cannot be found and a file of 4096 bytes or more, for which the game leaves the text empty, are errors.
- Tokens are read like the game reads them:
  - Strings that only whitespace separates are one string, also across lines (`"a"` followed by `"b"` on the next line
    is `"ab"`). Strings from macro expansions are concatenated with strings that follow them as well. Literals in
    single quotes are only concatenated with literals in the same file text.
  - Numbers are read like the game reads them: hexadecimal numbers take lower case digits and `A` as their only upper
    case digit, so `0x1F` is `0x1` followed by the name `F`. A number that ends with its only dot is an error, because
    the game reads the end of the token as a digit and gets 4.8 less (the Mod Tools linker writes `fadeClamp 100.` as
    95.2 and `#if 100. == 100` is false). It is an error even where the game only uses the text of the number, such as `name 100.`, where the
    game has no problem with it, because the lexer cannot know how the number is used.
  - An escaped NUL character (`\0`, `\x00`) ends a string like in the game's C strings: `"a\0b"` is `"a"`, a string
    joined to it is lost, and joining a following string removes the last character before the NUL instead of the
    closing quote. A string that starts with an escaped NUL character (`"\0"`) is an error: only its opening quote would
    be left, and the game reads the character before the string when it removes the quotes or joins it to another
    string. It is an error wherever it appears, also in an unused macro or a skipped block. Unknown escape characters
    are errors.
  - Control characters and bytes outside of ASCII are whitespace. Characters that start no token, such as `` ` `` and
    `@`, are errors.
  - Strings longer than 1020 characters (including strings concatenated with them), names of 1024 characters or more
    and numbers of 1023 characters or more are errors.
- Macros are expanded like the game's precompiler:
  - Macro arguments are substituted without being expanded first and without running directives, stringizing joins the
    tokens of an argument without whitespace, and the result of an expansion is read again together with the text that
    follows it.
  - `##` merges a name with a name or a number and a string with a string. Other merges fail in the game and are errors.
    Like the game, a number loses its `l` and `u` suffixes when it is merged (`mode##1u` is `mode1`).
  - The parameters of a macro may start on a later line. Only parentheses nest inside of them. A macro defined with
    empty parentheses takes no parameters, and a `(` after whitespace starts the value instead of a parameter list.
    More than 128 arguments, too many arguments, a macro with parameters used without any, arguments that are not closed before
    the end of the file and two parameters of the same name are errors. Too few arguments are a warning (the missing
    ones are empty). A redefinition is a warning.
  - A definition ends with its line. A `\` continues it on the next line and is dropped, and a `//` comment ending with
    `\` does not continue it. A definition on the last line of an included file continues with the rest of the line of
    the `#include`, and a definition that ends with a string also takes a string at the start of the next line (and the
    rest of that line), because the game reads both as one string.
  - A macro that refers to itself (the game removes the reference with an error) and macros that keep expanding into
    each other (the game never finishes reading) are errors. Expansions that come back to an earlier state without
    reading more of the file never end and are found exactly: the game reads a menu file up to its end, skipping braces
    outside of menus, and only stops early at an error. Expansions that end may be as long as needed, but more
    than 1,000,000 tokens waiting to be read at once (the game keeps about 1 KiB of memory for each) and 100,000,000
    expansions without reading more of the file (hours in the game) are errors. So are more than 1,000 strings from
    macros that follow each other, because the game reads each of them with another recursive call.
  - Stringizing an argument to more than the game's token size is an error. The game cuts the string off there, can
    lose its closing quote and writes past the end of the token.
- Precompiler directives are run wherever the game finds a `#` or `$`, also in the middle of a line and in macro
  expansions. Whitespace may follow the `#` and a directive name ends where a name ends (`#if(1)`). A `#` or `$` at the
  end of a line and unknown directives are errors.
  - Text after an `#include` on the same line is read after the included file. Many menus end includes with a `;`,
    which a menu skips, which joins a definition on the last line of the included file, and which is an unknown token
    outside of menus otherwise.
  - `#pragma` is ignored with a warning, also in skipped blocks. `#error` in an active block is an error, and `#line`
    is an error everywhere.
  - `#eval` and `#evalfloat` produce a number whose value the game never sets, so they are errors outside of skipped
    blocks. In skipped blocks their expression is still evaluated, like the game does, and has to be valid.
  - `$evalint(...)` and `$evalfloat(...)` are replaced with the value of their expression. Like the game, a negative
    value ends up positive, because the game writes it as a minus sign followed by a number that keeps the negative value.
    `$evalfloat` writes two decimals like the C runtime of the game: halves round up (`1/8.0` is `0.13`) and digits
    after the 17th significant one are zeros. A result out of the range of a float is an error.
- Conditional blocks:
  - `#elif`, `#else` and `#endif` only close a block of their own file. Without an open block of their own file, and
    `#elif` or `#else` after `#else`, they are errors.
  - Blocks a file leaves open end with the file with a warning, but only when the file has no comments: the game only
    closes them when it read the file up to its original length, which it no longer has once comments are removed.
    Otherwise the blocks stay open for the including file with a warning, and nothing can close them anymore.
    When such a block reaches the end of a later file or one of its `#elif`, `#else` and `#endif` directives, what the
    game does depends on where it puts that file in memory, so that is an error. Blocks the menu file itself leaves open
    end with it, because nothing is read after it.
- Conditions of `#if`, `#elif` and `$eval...` are evaluated like the game evaluates them, with integer values for
  `#if` and `#elif` (`#if 0.5` is false, `0b10` is 2), its own reading of the conditional operator `?:`, and
  `defined NAME` with or without parentheses. A name that is not a macro, strings, literals, division by zero and
  dividing the smallest integer by -1 (which crashes the game) are errors.
- Expressions in parentheses for menu and item values are evaluated like the game evaluates them. Numbers are floats in
  float values, and only comparisons, logical and bitwise operators give integers. An integer result for a float value is an
  error, because the game reads the memory of the integer as a float: `fadeClamp (2 < 3)` fails and
  `fadeClamp ((2 < 3) + 0.5)` is 1.5.
- Include paths are either quoted or between `<` and `>`, may use either slash, and repeated separators count as one.
  Expressions from included files keep the path with single backslashes for debugging, like the game's. Paths longer
  than the 63 characters the game supports, files that cannot be found and a file that includes itself are errors.
  The same length limit applies to the paths of menu files.
- Menu lists and menu files of the zone, included files, menu files of menu lists and `textfile` files are opened with
  the name the game's file system opens
  (`FS_SanitizeFilename`): leading separators are skipped (`/ui/a.menu` is `ui/a.menu`), repeated separators count as
  one and a dot before a separator or at the end is dropped. A name with `..` or `::` is never found, like in the game,
  and neither is a name with a drive (`C:/...`), because the game only opens files below its own folder.
- Items of type `ITEM_TYPE_DECIMALFIELD` (30) lose their type data with a warning, because the game cannot load that
  type data from fastfiles (`Load_itemDefData_t` has no case for it).
- Unlike the game, which skips what it cannot load, the compiler reports an error for problems the game would hide at
  runtime: a menu file of a menu list that cannot be found, a material that cannot be found (materials of the game are
  found in zones loaded with `--load`), a parse error inside of a
  `menuDef`, visibility bits outside of 0 to 63,
  list boxes that need more than 16 MiB of rows, a menu list file of 32 KiB or more and a menu list with more than 512
  menus. Like the game, the 512 menus count every menu parsed, including menus with the name of an earlier one.
- Problems the game deliberately tolerates are warnings: a `visible when` expression that cannot be compiled (the game uses
  the number value of the keyword instead), numbers of `elementtype` and the optional alignment of list box columns that
  cannot be parsed, malformed expressions such as a missing operand (the game compiles them as they are) and anything after
  the closing `}` of a menu list, which is never read, even when it is malformed.
- Localized strings can also be loaded from `localizedstrings/<name>.str` without a language folder. The Linker option
  `--localize-prefix-keys` prefixes the keys of a localize file with its upper case name (`MOD` for `mod.str`) like the Mod
  Tools do, for `.str` files that contain the keys without their prefix.
- Like StringEd, `NOTES` and `FLAGS` lines of a reference are ignored with whatever follows them, the `LANG_` keyword and
  language names have no case (`lang_English`) and a value before the first `REFERENCE` is an error.
- By default a reference takes its value for the language of the zone, and values for other languages are ignored. The
  Linker option `--localize-mod-tools` reads localize files like the Mod Tools linker instead: it implies
  `--localize-prefix-keys`, and every reference takes its last value whatever language it is given for, so a misspelled
  `LANG_ENGLIHS` or a value given only as `LANG_FRENCH` still ends up in an English build. Values for unknown languages are
  warnings in both cases, and so is a reference with more than one value with `--localize-mod-tools`.
- Without `--localize-prefix-keys` or `--localize-mod-tools`, a warning lists menus that refer to keys of a localize file
  with the prefix of its name (`"@MOD_HELLO"` for `HELLO` in `mod.str`), because these strings are missing in game.

## T6 (Call of Duty: Black Ops II)

| Asset Type             | Dumping Support | Loading Support | Notes                                                                                                                                                          |
|------------------------|-----------------|-----------------|----------------------------------------------------------------------------------------------------------------------------------------------------------------|
| PhysPreset             | ✅              | ✅              |                                                                                                                                                                |
| PhysConstraints        | ✅              | ✅              |                                                                                                                                                                |
| DestructibleDef        | ❌              | ❌              |                                                                                                                                                                |
| XAnimParts             | ✅              | ✅              |                                                                                                                                                                |
| XModel                 | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.                                                                                   |
| Material               | ✅              | ✅              | Dumping/Loading is currently possible for materials in their compiled form. There is currently no material pipeline.                                           |
| MaterialTechniqueSet   | ✅              | ✅              | For shaders: only dumps/loads shader bytecode.                                                                                                                 |
| GfxImage               | ✅              | ✅              | A few special image encodings are not yet supported.                                                                                                           |
| SndBank                | ✅              | ✅              | The current implementation is subject to change.                                                                                                               |
| SndPatch               | ❌              | ❌              |                                                                                                                                                                |
| clipMap_t              | ⁉️               | ❌              | Collision data can be exported as json for inspection. It cannot be loaded back.                                                                               |
| ComWorld               | ❌              | ❌              |                                                                                                                                                                |
| GameWorldSp            | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.                                                                                    |
| GameWorldMp            | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.                                                                                    |
| MapEnts                | ⁉️               | ❌              | Entity string can be exported. Binary data currently not.                                                                                                      |
| GfxWorld               | ❌              | ❌              |                                                                                                                                                                |
| GfxLightDef            | ✅              | ✅              |                                                                                                                                                                |
| Font_s                 | ✅              | ✅              |                                                                                                                                                                |
| FontIcon               | ✅              | ✅              |                                                                                                                                                                |
| MenuList               | ❌              | ❌              |                                                                                                                                                                |
| menuDef_t              | ❌              | ❌              |                                                                                                                                                                |
| LocalizeEntry          | ✅              | ✅              |                                                                                                                                                                |
| WeaponVariantDef       | ✅              | ✅              |                                                                                                                                                                |
| WeaponAttachment       | ✅              | ✅              |                                                                                                                                                                |
| WeaponAttachmentUnique | ✅              | ✅              |                                                                                                                                                                |
| WeaponCamo             | ✅              | ✅              |                                                                                                                                                                |
| SndDriverGlobals       | ✅              | ❌              |                                                                                                                                                                |
| FxEffectDef            | ❌              | ❌              |                                                                                                                                                                |
| FxImpactTable          | ❌              | ❌              |                                                                                                                                                                |
| RawFile                | ✅              | ✅              |                                                                                                                                                                |
| StringTable            | ✅              | ✅              |                                                                                                                                                                |
| LeaderboardDef         | ✅              | ✅              |                                                                                                                                                                |
| XGlobals               | ❌              | ❌              |                                                                                                                                                                |
| ddlRoot_t              | ⁉️               | ❌              | The ddl layout can be exported as json for inspection. It cannot be loaded back.                                                                               |
| Glasses                | ❌              | ❌              |                                                                                                                                                                |
| EmblemSet              | ❌              | ❌              |                                                                                                                                                                |
| ScriptParseTree        | ⁉️               | ⁉️               | Can only be dumped/loaded as binary. Editing is possible with [GSC-Tool](https://github.com/xensik/gsc-tool). Plutonium supports loading source files however. |
| KeyValuePairs          | ✅              | ✅              | Is dumped/loaded as part of the `.zone` file.                                                                                                                  |
| VehicleDef             | ✅              | ✅              |                                                                                                                                                                |
| MemoryBlock            | ❌              | ❌              |                                                                                                                                                                |
| AddonMapEnts           | ⁉️               | ❌              | MapEnts String can be exported. Binary data currently not.                                                                                                     |
| TracerDef              | ✅              | ✅              |                                                                                                                                                                |
| SkinnedVertsDef        | ❌              | ❌              |                                                                                                                                                                |
| Qdb                    | ⁉️               | ⁉️               | Dumping/Loading is implemented as rawfiles. Their use is currently unknown.                                                                                    |
| Slug                   | ⁉️               | ⁉️               | Dumping/Loading is implemented as rawfiles. Their use is currently unknown.                                                                                    |
| FootstepTableDef       | ❌              | ❌              |                                                                                                                                                                |
| FootstepFXTableDef     | ❌              | ❌              |                                                                                                                                                                |
| ZBarrierDef            | ✅              | ✅              |                                                                                                                                                                |
