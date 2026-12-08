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

- A zone definition entry `menulist,<name>` compiles a `.txt` menu list or a single `.menu` file into a `MenuList` and one
  `menuDef_t` for each menu in it. Rows of the Mod Tools' `menufile` type become `menulist` rows.
- Comments are removed before anything else is read, like the game does for menu files, included files and menu lists:
  quotes do not protect a comment (`"http://..."` ends at the `//`), a block comment joins the text around it
  on the same line (`1/* */2` is `12`), keeps its newlines and ends with the file it starts in. A NUL character, where the game stops reading, is an error.
- Macros are expanded like the game's precompiler, not like a C preprocessor:
  - Macro arguments are substituted without being expanded first, stringizing joins the tokens of an argument without
    whitespace, and the result of an expansion is read again together with the text that follows it.
  - Names inside of numbers (read like the game reads them, so `0x1F` is `0x1` followed by `F`) and inside of single
    quotes are not expanded. Substituted arguments and expansions stay separate tokens from the text around them.
  - `##` merges a name with a name or a number and a string with a string. Other merges fail in the game and are errors.
    Like the game, a number loses its `l` and `u` suffixes when it is merged (`mode##1u` is `mode1`).
  - The parameters of a macro may start on a later line. Only parentheses nest inside of them. A macro defined with
    empty parentheses takes no parameters. Too many parameters are an error, too few a warning (the missing ones are
    empty), and a macro with parameters used without any, parameters that are not closed before the end of the file and
    two parameters of the same name are errors.
  - A `\` inside of a macro definition always continues it and is dropped. The line following an included file whose
    last line ends with `\` continues that definition even when it is an `#include`, and a `//` comment ending with `\`
    does not continue on the next line.
  - The game concatenates literals in single quotes that follow each other in a file, but keeps a literal from a macro
    expansion apart from a literal next to it. An expansion that starts or ends with a literal next to another literal is
    therefore not supported and is an error.
- Precompiler directives behave like the game's. Whitespace may follow the `#` and a directive name ends where a name
  ends (`#if(1)`). Conditional blocks end with the file they start in (a missing `#endif` is a warning), and `#elif`,
  `#else` and `#endif` for a block of another file, `#else` after `#else` and `#elif` after `#else` are errors.
  `#pragma` is ignored with a warning, like the game. `#error` in an active block, `#line`, `#eval`, `#evalfloat`, unknown
  directives and a directive expanded from a macro fail in the game and are errors. The game runs a directive after the
  text before it on the same line; that is not supported and is an error. Text after an `#include` on the same line (such
  as the `;` that many menus end includes with) is read after the included file, like the game.
- Conditions of `#if` and `#elif` are evaluated with integer values like the game (`#if 0.5` is false, `0b10` is 2) and
  `defined NAME` works without parentheses. A name that is not a macro, strings and literals cannot be evaluated by the game
  and are errors. The game has its own interpretation of the conditional operator `?:`, which no menu uses, so it is not
  supported in conditions and is an error.
- Like the game, strings longer than 1020 characters (including strings concatenated with them), names of 1024
  characters or more and numbers of 1023 characters or more are errors.
- Include paths may use either slash and repeated separators count as one. Expressions from included files keep the
  path with single backslashes for debugging, like the game's. A file that includes itself, a macro that refers to itself
  (the game removes the reference with an error) and macros that keep expanding into each other (the game hangs) are
  errors.
- Unlike the game, which skips what it cannot load, the compiler reports an error for problems the game would hide at
  runtime: a menu file of a menu list that cannot be found, a material that cannot be found, a parse error inside of a
  `menuDef`, the precompiler directives `$evalint` and `$evalfloat` (which no menu uses), visibility bits outside of 0 to 63,
  list boxes that need more than 16 MiB of rows, a menu list file of 32 KiB or more and a menu list with more than 512
  menus. Like the game, the 512 menus count every menu parsed, including menus with the name of an earlier one.
- Problems the game deliberately tolerates are warnings: a `visible when` expression that cannot be compiled (the game uses
  the number value of the keyword instead), numbers of `elementtype` and the optional alignment of list box columns that
  cannot be parsed, malformed expressions such as a missing operand (the game compiles them as they are) and anything after
  the closing `}` of a menu list, which is never read, even when it is malformed.
- Localized strings can also be loaded from `localizedstrings/<name>.str` without a language folder. The Linker option
  `--localize-prefix-keys` prefixes the keys of a localize file with its upper case name (`MOD` for `mod.str`) like the Mod
  Tools do, for `.str` files that contain the keys without their prefix.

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
