# Building a Black Ops (T5) mod made with the Mod Tools

OAT's Linker can build the `mod.ff` of a Black Ops mod that was made for the Mod Tools linker: its menus, menu lists
and localized strings. The menus compile to the same data the Mod Tools linker produces. The scripts of the mod are not
part of the fastfile. Pack them into `mod.iwd` the same way as with the Mod Tools.

## What you need

- **The mod's files:** its `ui` and `ui_mp` menus, its `localizedstrings/*.str` files and its `mod.csv`.
- **The stock menu files the mod includes:** usually `ui/menudef.h` and other files from the `raw` folder of the Mod
  Tools. Any copy of `raw/ui` and `raw/ui_mp` works.
- **The game's zones:** the materials the menus use are taken from them (see [Loading the game's zones](#loading-the-games-zones)).

## The zone definition

OAT reads `.zone` files instead of `mod.csv`. Copy `mod.csv` to `zone_source/mod.zone` and add the game at the top:

```
>game,T5

menufile,ui/main.menu
menufile,ui/menus.txt
localize,mod
```

The rows of `mod.csv` stay as they are. `menufile` rows compile a menu file when the name ends with `.menu` and a
menu list otherwise, like in the Mod Tools. `menulist` is the same type under OAT's own name.

## The command

From the folder that holds `mod` and the stock files:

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

`%BLACK_OPS%` is the game's folder, and the last argument is the name of the zone definition. The fastfile is written
to `mod\zone_out\mod.ff`.

### Search paths

- `--asset-search-path` is where the files of the zone are found: menus, included files and `.str` files. Put the mod's
  folder **first**. A mod often has its own version of a stock file, like an edited `ui_mp/leftside_options.inc`, and
  the first folder that has a file wins. Without the mod's folder in this list, its menus are not found at all.
- `--source-search-path` is only where `.zone` files are found. Menus in these folders are not found.

`--asset-search-path` and `--source-search-path` replace OAT's default folders. `--add-asset-search-path` and
`--add-source-search-path` add folders after the default ones instead, which are `raw` and `zone_source` below the
`--base-folder`.

### Loading the game's zones

Menus use materials such as `white` or `menu_button_backing` that are part of the game. OAT finds them in zones
loaded with `--load` and writes them into the mod's fastfile. Without them, the build fails with
`Failed to load material "..."`.

Most menus only need `code_post_gfx.ff`, `common.ff` and `frontend.ff` from the game's `zone\Common` folder. A mod that
compiles Plutonium's menus again also needs `plutonium_ui.ff` from Plutonium's `storage\t5\zone` folder (for example
`%LOCALAPPDATA%\Plutonium-oldstable\storage\t5\zone`). If a material is still missing, find the zone that has it with
`Unlinker.exe --list <zone>.ff` and load that one too.

### Localized strings

The Mod Tools linker prefixes every key of a `.str` file with the upper case name of the file: `REFERENCE HELLO` in
`mod.str` becomes `MOD_HELLO`, which menus refer to as `"@MOD_HELLO"`. `--localize-mod-tools` reads `.str` files that
way. It also keeps the last value of every reference, whatever language it is given for, like the Mod Tools linker.

Without the option, the keys stay as written, which is what `.str` files dumped by OAT's Unlinker contain. If menus refer
to keys that only exist with the prefix, the Linker warns that these strings are missing in game.

## Common errors

| Message | Cause |
|---------|-------|
| `Unknown asset type` on a `menufile` row | An OAT release before `v0.35.0-fork.4`, which only knows `menulist`. Change the rows to `menulist` or update OAT. |
| `Missing asset "ui/....menu" of type "menulist"` | The mod's folder is not in the asset search path. |
| `Failed to load material "..."` | The zone with that material is not loaded. See [Loading the game's zones](#loading-the-games-zones). |
| `Localize: ... are only found in "mod" when its keys are prefixed` | Mod Tools `.str` files linked without `--localize-mod-tools`. |
| `file ui/menudef.h not found` | The stock files are not in the asset search path. |

Stock files listed before the mod's folder give no error: the stock version of a file the mod changed is used silently.

[SupportedAssetTypes.md](SupportedAssetTypes.md#t5-call-of-duty-black-ops) describes in detail how menus and localized
strings are compiled.
