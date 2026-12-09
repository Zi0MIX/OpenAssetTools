# Building a Black Ops (T5) mod made with the Mod Tools

OAT's Linker can replace `linker_pc` to build `mod.ff` for a Black Ops mod made with the official Mod Tools. It
compiles the mod's menus, menu lists, and localized strings to the same data `linker_pc` produces. This guide only
covers `mod.ff`: keep packing the mod's scripts and other loose files into `mod.iwd` the same way you do with the Mod
Tools.

## What you need

- **Your mod folder (`mod`).** Its `ui` and `ui_mp` menus, its `localizedstrings/*.str` (or
  `<language>/localizedstrings/*.str`) files, and its `mod.csv`.
- **The stock menu headers (`stock\raw`).** Files your menus `#include`, such as `ui/menudef.h`, from the Mod Tools
  `raw` folder. Any copy of `raw/ui` and `raw/ui_mp` works.
- **The game's fastfiles.** Linker reads stock materials used by your menus from existing `.ff` files via `--load` (see
  [Loading the game's zones](#loading-the-games-zones)).

## Create the `.zone` file

OAT reads `.zone` files instead of `mod.csv`. Copy `mod.csv` to `mod\zone_source\mod.zone` and add `>game,T5` at the
top:

```
>game,T5

menufile,ui/main.menu
menufile,ui/menus.txt
localize,mod
```

Keep the asset rows from `mod.csv` as they are. Like `linker_pc`, a `menufile` row compiles a single menu file when the
path ends with `.menu` and a menu list otherwise, so an `.inc` macro file listed as `menufile` loads nothing. `menufile`
is an alias for OAT's own `menulist` type name.

## Run the Linker

From the folder that holds `mod` and `stock`:

```bat
Linker.exe ^
  --asset-search-path "mod;stock\raw" ^
  --source-search-path "mod\zone_source" ^
  --load "%BLACK_OPS%\zone\Common\code_post_gfx.ff" ^
  --load "%BLACK_OPS%\zone\Common\common.ff" ^
  --load "%BLACK_OPS%\zone\Common\frontend.ff" ^
  --localize-mod-tools ^
  --output-folder "mod\zone_out" ^
  mod
```

`%BLACK_OPS%` is your Black Ops installation folder. The last argument, `mod`, is the name of the `.zone` file without
its extension. Linker writes the finished fastfile to `mod\zone_out\mod.ff`.

### Search paths

- `--asset-search-path` tells Linker where to find the files referenced by your zone, including menus, `#include`
  headers, and `.str` files. Separate multiple folders with `;` and put your mod folder **first**. Linker uses the first
  folder that contains a file, so listing `mod` before `stock\raw` ensures your edited copies (such as a modified
  `ui_mp/leftside_options.inc`) override the stock ones.
- `--source-search-path` is only for `.zone` files. Passing your mod folder to `--source-search-path` or
  `--add-source-search-path` does not make Linker find menus or `.str` files, and the build fails with
  `Missing asset "..." of type "menulist"`.

Prefer `--asset-search-path` and `--source-search-path` over `--add-asset-search-path` and `--add-source-search-path`.
The `--*-search-path` options replace OAT's defaults, whereas `--add-*-search-path` appends your folders after the
defaults. The default asset search path starts with `raw` below `--base-folder` (the current directory by default; run
`Linker.exe --help` to see all default paths), so if a `raw` folder with stock files exists there,
`--add-asset-search-path` lets those stock files win over your mod.

### Loading the game's zones

Menus use stock materials such as `white` or `menu_button_backing`. Linker reads them from the fastfiles passed with
`--load` and writes them into `mod.ff`. Without the zone that defines a material, the build fails with
`Failed to load material "..."`.

Most mods only need `code_post_gfx.ff`, `common.ff`, and `frontend.ff` from the game's `zone\Common` folder. If your mod
recompiles Plutonium's menus, also load `plutonium_ui.ff` from Plutonium's `storage\t5\zone` folder (for example
`%LOCALAPPDATA%\Plutonium-oldstable\storage\t5\zone`). If Linker still reports a missing material, find which
fastfile contains it with `Unlinker.exe --list <zone>.ff` and add another `--load` option for that file.

### Localized strings

`linker_pc` prefixes every key in a `.str` file with the uppercase filename and an underscore, so `REFERENCE HELLO` in
`mod.str` becomes `MOD_HELLO`, which menus refer to as `"@MOD_HELLO"`. `--localize-mod-tools` reads `.str` files the
same way. It also keeps the last value given for each reference regardless of language, matching `linker_pc`.

Without `--localize-mod-tools`, Linker keeps keys as written in the `.str` file, which matches files dumped by OAT's
Unlinker. If any menu refers to `"@..."` keys that only match once the filename prefix is added, Linker warns that those
strings will be missing in game.

## Common errors

| Message | Cause and fix |
|---------|---------------|
| `Unknown asset type` on a `menufile` row | You are running an OAT release before `v0.35.0-fork.4`, which only knows `menulist`. Update OAT, or change `menufile` to `menulist` in your `.zone` file. |
| `Missing asset "ui/....menu" of type "menulist"` | Your mod folder is missing from `--asset-search-path` (a common mistake is passing it to `--source-search-path` or `--add-source-search-path` instead). Put `mod` first in `--asset-search-path`. |
| `Failed to load material "..."` | The fastfile that defines that material was not passed with `--load`. See [Loading the game's zones](#loading-the-games-zones). |
| `Localize: ... are only found in "mod" when its keys are prefixed with "MOD_"` | You built Mod Tools `.str` files without `--localize-mod-tools`. Add `--localize-mod-tools` to your Linker command. |
| `file ui\menudef.h not found` | The stock `raw` folder is missing from `--asset-search-path`. Add `stock\raw` after your mod folder. |

If `stock\raw` comes before `mod` in `--asset-search-path`, the build succeeds with no error, and Linker silently
compiles the stock copy of any file your mod changed.

For full details on how T5 menus and localized strings are compiled, see
[SupportedAssetTypes.md](SupportedAssetTypes.md#t5-call-of-duty-black-ops).
