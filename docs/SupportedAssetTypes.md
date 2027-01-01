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

| Asset Type           | Dumping Support | Loading Support | Notes                                                                            |
|----------------------|-----------------|-----------------|----------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                                  |
| PhysConstraints      | ✅              | ❌              |                                                                                  |
| DestructibleDef      | ❌              | ❌              |                                                                                  |
| XAnimParts           | ✅              | ✅              |                                                                                  |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.     |
| Material             | ✅              | ✅              |                                                                                  |
| MaterialTechniqueSet | ❌              | ❌              |                                                                                  |
| GfxImage             | ✅              | ✅              |                                                                                  |
| snd_alias_list_t     | ❌              | ❌              |                                                                                  |
| SndDriverGlobals     | ❌              | ❌              |                                                                                  |
| LoadedSound          | ✅              | ❌              |                                                                                  |
| clipMap_t            | ⁉️               | ❌              | Collision data can be exported as json for inspection. It cannot be loaded back. |
| ComWorld             | ❌              | ❌              |                                                                                  |
| GameWorldSp          | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.      |
| GameWorldMp          | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.      |
| MapEnts              | ✅              | ✅              |                                                                                  |
| GfxWorld             | ❌              | ❌              |                                                                                  |
| GfxLightDef          | ❌              | ❌              |                                                                                  |
| Font_s               | ✅              | ✅              |                                                                                  |
| MenuList             | ✅              | ✅              | The output is decompiled. The result will not be the same as the input.          |
| menuDef_t            | ✅              | ✅              | See menulist.                                                                    |
| LocalizeEntry        | ✅              | ✅              |                                                                                  |
| WeaponDef            | ✅              | ✅              |                                                                                  |
| FxEffectDef          | ❌              | ❌              |                                                                                  |
| FxImpactTable        | ❌              | ❌              |                                                                                  |
| RawFile              | ✅              | ✅              |                                                                                  |
| StringTable          | ✅              | ✅              |                                                                                  |
| PackIndex            | ❌              | ❌              |                                                                                  |

The json files of `clipMap_t`, `GameWorldSp` and `GameWorldMp` are described in [Map data as json](MapJson.md).

## T5 (Call of Duty: Black Ops)

| Asset Type           | Dumping Support | Loading Support | Notes                                                                            |
|----------------------|-----------------|-----------------|----------------------------------------------------------------------------------|
| PhysPreset           | ✅              | ✅              |                                                                                  |
| PhysConstraints      | ✅              | ❌              |                                                                                  |
| DestructibleDef      | ❌              | ❌              |                                                                                  |
| XAnimParts           | ✅              | ✅              |                                                                                  |
| XModel               | ✅              | ✅              | Model data can be exported to `XMODEL_EXPORT/XMODEL_BIN`, `OBJ`, `GLB/GLTF`.     |
| Material             | ✅              | ✅              |                                                                                  |
| MaterialTechniqueSet | ✅              | ❌              | For shaders: only dumps/loads shader bytecode.                                   |
| GfxImage             | ✅              | ❌              | A few special image encodings are not yet supported.                             |
| SndBank              | ❌              | ❌              |                                                                                  |
| SndPatch             | ❌              | ❌              |                                                                                  |
| clipMap_t            | ⁉️               | ❌              | Collision data can be exported as json for inspection. It cannot be loaded back. |
| ComWorld             | ❌              | ❌              |                                                                                  |
| GameWorldSp          | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.      |
| GameWorldMp          | ⁉️               | ❌              | Path data can be exported as json for inspection. It cannot be loaded back.      |
| MapEnts              | ✅              | ❌              |                                                                                  |
| GfxWorld             | ❌              | ❌              |                                                                                  |
| GfxLightDef          | ✅              | ✅              |                                                                                  |
| Font_s               | ✅              | ✅              |                                                                                  |
| MenuList             | ❌              | ✅              | Menu files and `.txt` menu lists are compiled like the original linker.          |
| menuDef_t            | ❌              | ✅              | See menulist.                                                                    |
| LocalizeEntry        | ✅              | ✅              |                                                                                  |
| WeaponVariantDef     | ✅              | ✅              |                                                                                  |
| SndDriverGlobals     | ❌              | ❌              |                                                                                  |
| FxEffectDef          | ❌              | ❌              |                                                                                  |
| FxImpactTable        | ❌              | ❌              |                                                                                  |
| RawFile              | ✅              | ✅              |                                                                                  |
| StringTable          | ✅              | ✅              |                                                                                  |
| PackIndex            | ❌              | ❌              |                                                                                  |
| XGlobals             | ❌              | ❌              |                                                                                  |
| ddlRoot_t            | ❌              | ❌              |                                                                                  |
| Glasses              | ❌              | ❌              |                                                                                  |
| EmblemSet            | ❌              | ❌              |                                                                                  |

The json files of `clipMap_t`, `GameWorldSp` and `GameWorldMp` are described in [Map data as json](MapJson.md).

### T5 menu entries and menu lists

See [ModdingT5.md](ModdingT5.md) for a step-by-step guide to building a Mod Tools mod.

- **Zone entries.** `menulist,<name>` compiles a single menu file when `<name>` ends with `.menu` and a menu list
  otherwise, producing one `MenuList` and one `menuDef_t` per menu. `menufile` (used in Mod Tools `mod.csv` files) is an
  alias for `menulist`. Like the Mod Tools linker, any extension other than `.menu` is read as a menu list, so a `.inc`
  macro file listed as `menufile` loads no menus.
- **Menu list syntax.** Menu lists are read the same way the game reads them. Only files inside `loadMenu { ... }`
  blocks are loaded. Quoted strings unescape `\"` and `\\`. Unquoted text is a single token up to the next whitespace,
  including braces and quotes, so `{ loadMenu {"ui/a.menu"} }` loads nothing.
- **Menu list endings and errors.** A list ends at a token starting with `}`, at an empty string, or at the end of the
  file. Ignored text after that produces a warning. A `loadMenu` without `{`, an empty string inside a block, and an
  unclosed block make the game stop reading and are errors. An unclosed string before the end of the file is an error
  wherever the list reaches it, because the game reads past the end of the file into whatever its buffer holds from
  earlier files. An unclosed empty string (`"`) at the end of the file is not an error, because it ends the list as an
  empty string before the game reads further.
- **Ordering and duplicates.** A menu list keeps an entry for each menu parsed, in order. Reloading a menu file adds its
  menus again with the values from its first load, like the Mod Tools linker. A duplicate menu name produces a warning
  and its entry points to the earlier menu, which is the one the game finds by name. The game's own `ui_mp` list has
  `menu_lb_filter` once for each leaderboard file. The Mod Tools linker fails with "duplicate menu name" in that case,
  unless the same file defines the menu again in the same way.

### T5 menu lexer and precompiler

Menu files use a port of the game's token-based lexer and precompiler, not a C preprocessor. Every precompiler error,
and anything that makes the game stop reading or produce undefined results, is an error and stops reading at the first
failure. Precompiler warnings remain warnings.

- **Comments and NUL bytes.** Comments are stripped before tokenization for menu files, included files, and menu lists.
  Quotes do not protect comments (`"http://..."` ends at `//`). A block comment joins surrounding text on the same line
  (`1/* */2` becomes `12`), keeps its newlines, and ends with the file it starts in. A NUL byte, where the game stops
  reading, is an error.
- **Strings and escapes.** Adjacent strings separated only by whitespace concatenate, including across lines (`"a"`
  followed by `"b"` on the next line becomes `"ab"`) and across macro expansions. Single-quoted literals concatenate
  only with literals in the same file text. An escaped NUL (`\0`, `\x00`) ends a string like in C strings, so `"a\0b"`
  becomes `"a"`. A string concatenated in the same file text is lost, and a following string joined across macro
  expansion or `##` drops the last character before the NUL instead of the closing quote. A string starting with an
  escaped NUL (`"\0"`) is an error everywhere, including in unused macros and skipped blocks, because only its opening
  quote remains and the game reads before the string when removing quotes or joining strings. Unknown escape characters
  are errors.
- **Numbers.** Hexadecimal numbers accept lowercase `a` through `f` and only uppercase `A`, so `0x1F` is `0x1` followed
  by the name `F`. A number ending with its only dot is an error, because the game reads the end of the token as a digit
  and gets 4.8 less (the Mod Tools linker writes `fadeClamp 100.` as 95.2 and `#if 100. == 100` is false). This is an
  error even where the game uses only the text, such as `name 100.`, because the lexer cannot know how the number is
  used.
- **Whitespace, invalid characters, and token limits.** Control characters and bytes outside ASCII count as whitespace.
  Characters that cannot start a token, such as `` ` `` and `@`, are errors. Strings longer than 1020 characters
  (including concatenated strings), names of 1024 characters or more, decimal, octal, and float numbers of 1023
  characters or more, and hexadecimal or binary numbers of 1024 characters or more are errors.
- **Macro expansion and `##`.** Macro arguments are substituted unexpanded without running directives. Stringizing (`#`)
  joins an argument's tokens without whitespace, and expanded output is read again with the text that follows it. `##`
  merges a name with a name or a number, and a string with a string. Other merges fail in the game and are errors. Like
  the game, numbers drop their `l` and `u` suffixes when merged (`mode##1u` becomes `mode1`). Stringizing an argument
  past the game's token size is an error, because the game cuts the string off, can lose its closing quote, and writes
  past the end of the token.
- **Macro parameters and definitions.** Macro arguments at a call site may start on a later line, and only parentheses
  nest inside them. At a definition, empty parentheses define a macro with no parameters, and a `(` after whitespace
  starts the value instead of a parameter list. More than 128 parameters or arguments, too many arguments, calling a
  macro with parameters without any, unclosed arguments at the end of the file, and duplicate parameter names are
  errors. Too few arguments produce a warning (the missing ones are empty), and redefinition produces a warning. A
  definition ends with its line; a `\` continues it onto the next line and is dropped, but a `//` comment ending with
  `\` does not continue it. A definition on the last line of an included file continues with the rest of the `#include`
  line, and a definition ending with a string also pulls in a string at the start of the next line (and the rest of that
  line) because the game reads both as one string.
- **Macro recursion and expansion limits.** A self-referential macro (the game removes the reference with an error) and
  macros that expand into each other in a cycle (the game never finishes) are errors. Repeating expansions that return
  to an earlier state without reading more of the file are detected exactly, because the game reads a menu file to the
  end, skipping braces outside menus, and stops early only on an error. Finite expansions may be arbitrarily long,
  except these limits are errors: more than 1,000,000 pending tokens (the game keeps about 1 KiB of memory per token),
  100,000,000 expansions without reading more of the file (hours in the game), and more than 1,000 consecutive strings
  from macros (the game reads each with another recursive call).
- **Directives.** Directives run wherever `#` or `$` appears, including mid-line and inside macro expansions. Whitespace
  may follow `#` or `$`, and a directive name ends where identifier characters end (`#if(1)`). A `#` or `$` at the end
  of a line and unknown directives are errors. Text after `#include` on the same line is read after the included file;
  many menus end `#include` with `;`, which is skipped inside menus, joins a definition on the last line of the included
  file, and is an unknown token outside menus. `#pragma` is ignored with a warning, including in skipped blocks.
  `#error` in an active block is an error, and `#line` is an error everywhere. `#eval` and `#evalfloat` produce a number
  whose value the game never sets, so they are errors outside skipped blocks; in skipped blocks their expression is
  still evaluated and must be valid.
- **`$evalint` and `$evalfloat`.** `$evalint(...)` and `$evalfloat(...)` expand to the value of their expression. Like
  the game, a negative value ends up positive, because the game writes a minus sign followed by a number token that
  keeps the negative value. `$evalfloat` formats two decimal places like the game's C runtime. Halves round up (`1/8.0`
  is `0.13`), digits after the 17th significant digit are zeros, and a result outside the range of a float is an error.
- **Conditional blocks.** `#elif`, `#else`, and `#endif` close only a block opened in their own file. Without an open
  block in that file, or with `#elif` or `#else` after `#else`, they are errors. Blocks left open at the end of a file
  close with a warning only when that file has no comments, because the game closes them only when it reads the file to
  its original length, which shrinks when comments are removed. Otherwise, blocks from an included file stay open for
  the including file with a warning and nothing can close them. If such a block reaches the end of a later file or one
  of its `#elif`, `#else`, or `#endif` directives, the game's behavior depends on memory layout, so that is an error.
  Blocks left open by the top-level menu file end with it because nothing is read after it.
- **Precompiler expressions.** Conditions in `#if`, `#elif`, and `$eval...` match the game's evaluator, with integer
  values for `#if` and `#elif` (`#if 0.5` is false, `0b10` is 2), the game's reading of `?:`, and `defined NAME` with or
  without parentheses. A name that is not a macro, strings, literals, division by zero, and dividing the smallest
  integer by -1 (which crashes the game) are errors.

### T5 menu parsing, paths, and diagnostics

- **Parenthesized expressions.** Constant expressions in parentheses for menu and item values match the game's
  evaluator. Numbers are floats in float values, and only comparisons, logical, and bitwise operators return integers.
  An integer result for a float value is an error, because the game reads the integer's memory as a float. For example,
  `fadeClamp (2 < 3)` fails, while `fadeClamp ((2 < 3) + 0.5)` evaluates to 1.5.
- **`textfile`.** `textfile` reads an item's text from the search paths at compile time, like the game does when loading
  the menu. It reads the whole file up to a NUL byte, including line breaks and quotes. A missing file or a file of 4096
  bytes or more, for which the game leaves the text empty, is an error.
- **Include and menu file paths.** Include paths may be quoted or between `<` and `>`, accept either slash, and
  collapse repeated separators. Expressions from included files keep single backslashes in their debug path, like the
  game's. Paths longer than 63 characters, missing files, and recursive includes (a file including itself directly or
  indirectly) are errors. The same 63-character limit applies to menu file paths.
- **File name sanitization.** Zone menu lists and menu files, included files, menu files in menu lists, and `textfile`
  files are opened using the game's file system rules (`FS_SanitizeFilename`). Leading separators are skipped
  (`/ui/a.menu` becomes `ui/a.menu`), repeated separators collapse, and a `.` before a separator or at the end is
  dropped. Names containing `..`, `::`, or a drive (`C:/...`) are never found, because the game only opens files below
  its own folder.
- **Dropped type data.** Items of type `ITEM_TYPE_DECIMALFIELD` (30) lose their type data with a warning, because the
  game cannot load that type data from fastfiles (`Load_itemDefData_t` has no case for it).
- **Errors that continue reading the file.** Errors the game reports while continuing to read a menu file are errors
  here as well, and the rest of the file is still read so all of them are reported, like the Mod Tools linker reports a
  menu load error for each of them (OAT reports at most 100 per file): tokens other than `menuDef`, `assetGlobalDef`,
  and braces outside menus (including `;`), unknown menu, item, and `assetGlobalDef` keywords, a second
  `allowedBinding` on a menu, an `ownerdraw` before the item has an owner draw type, rect reference points other than
  0, 1, and 2, a `type` that changes an item's type after its type data exists (the item keeps its first type until the
  file fails), and a `textfile` the game cannot read. A missing `{` after `assetGlobalDef` makes the game stop reading
  and is an immediate error.
- **Errors for problems the game hides at runtime.** Unlike the game, which skips what it cannot load, the compiler
  reports errors for a missing menu file in a menu list, a missing material (game materials come from zones loaded with
  `--load`), a parse error inside a `menuDef`, visibility bits outside 0 to 63, list boxes needing more than 16 MiB of
  rows, a menu list file of 32 KiB or more, and a menu list with more than 512 menus (counting every menu parsed,
  including duplicate names).
- **Warnings for tolerated issues.** Problems the game deliberately tolerates produce warnings: a `visible when`
  expression that cannot be compiled (the game uses the numeric value of the keyword instead), unparseable `elementtype`
  numbers and optional list box column alignments, malformed expressions such as a missing operand (the game compiles
  them as they are), and anything after the closing `}` of a menu list, which is never read even when malformed.

### T5 localized strings

- **File locations and prefixing.** Localized strings can be loaded from `<language>/localizedstrings/<name>.str` or
  from `localizedstrings/<name>.str` without a language folder. `--localize-prefix-keys` prefixes every key with the
  uppercase file name and an underscore (`MOD_` for `mod.str`, so `HELLO` becomes `MOD_HELLO`), matching Mod Tools
  `.str` files that omit the prefix.
- **StringEd compatibility.** Like StringEd, `FILENOTES`, `NOTES`, and `FLAGS` lines are ignored along with whatever
  follows them, the `LANG_` keyword and language names are case-insensitive (`lang_English`), and a value before the
  first `REFERENCE` is an error.
- **Language selection and `--localize-mod-tools`.** By default, each reference takes the value for the zone's language
  and ignores other languages. `--localize-mod-tools` matches the Mod Tools linker instead. It implies
  `--localize-prefix-keys` and uses the last value of every reference regardless of language, so a misspelled
  `LANG_ENGLIHS` or a value given only as `LANG_FRENCH` still ends up in an English build. Unknown language names
  produce warnings in both modes, and a reference with more than one value produces a warning under
  `--localize-mod-tools`.
- **Missing prefix warning.** Without `--localize-prefix-keys` or `--localize-mod-tools`, Linker warns once per `.str`
  file if menus refer to keys that only match once prefixed with the file's name (such as `"@MOD_HELLO"` for `HELLO` in
  `mod.str`), reporting how many references matched and one example location, because those strings are missing in game.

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

The json files of `clipMap_t`, `GameWorldSp` and `GameWorldMp` are described in [Map data as json](MapJson.md).
