# `tools/config-spec-check/` — the config spec checker

`ModsConfigSpecCheck.exe` reads a mod's config spec, the `spec.json` of its page in
[Mods Config FO4 VR](https://github.com/ArthurHub/F4VR-Mods-Config), as the menu does, with no game, against the files
the mod ships. It prints what the menu would report, a key the shipped config doesn't have, and a setting whose
default isn't the value the config ships, and exits with 1 when it prints anything. `ModsConfigFO4_en.txt` beside it is
the menu's English, which its errors are written in: keep the two together.

```text
ModsConfigSpecCheck.exe data/mod/ModsConfigFO4/Config/MyMod --data data/mod --file config=data/config/MyMod.toml
```

- The folder is the one of the mod's `spec.json`.
- `--data` is the mod's tree of the game's `Data` folder, which a file of the config spec in `Data` and a dropdown of
  files are read from.
- `--file <name>=<path>` gives the file the mod ships for the config spec's file of `My Games` of that name in `files`.
  One not given isn't checked.
- `--game vr` or `--game flat` reads it as that game does, for a config spec with conditions on the game or texts by
  game, as one config spec for a VR and a flat build has: run it once for each. With none, every condition on the game
  holds and a text by game is the VR one.

The template's `.pre-commit-config.yaml` runs it as the hook `config-spec-check`, and its build workflow runs it on
Windows, as the Linux maintenance job skips it ([creating a new mod](../../docs/creating-a-new-mod.md)). The
[author guide](https://github.com/ArthurHub/F4VR-Mods-Config/blob/main/docs/for-mod-authors/README.md#checking-it-before-a-commit)
has the details.

## Where it comes from

Mods Config FO4 VR builds it, from its own config spec code (its `tools/config-spec-check/`), and this is a copy, never
edited here. When Mods Config FO4 VR changes what it reports of a config spec, it copies a new build here with
`cmake --build build --config Release --target update_framework_spec_check`, with its English, which is committed in
the framework.
