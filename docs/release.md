# Releases and the mod manager

The mod is in the [Accessibility Mod Manager](https://github.com/RealAmethyst/AccessibilityModManager) through the catalog
[Lethal-Lawnmower/accessibility-mods](https://github.com/Lethal-Lawnmower/accessibility-mods): plugin `lethal-lawnmower`, game `mortal-kombat-11`, channel `beta`.
It works as for [Injustice Access](https://github.com/Lethal-Lawnmower/injustice-access/blob/main/injustice1/docs/mod-manager.md), with one difference: this game has two programs.

## Two programs

| System | DirectX 11, `MK11.exe` | DirectX 12, `MK11_DX12.exe` |
|---|---|---|
| Windows, by hand or manager | yes | yes |
| Linux, by hand | yes | yes |
| Linux, manager | no, the game does not start | yes |

- The catalog's `exeName` is `Binaries/Retail/MK11_DX12.exe`. On Linux the manager refuses a package whose `gameExecutable` differs from it (`ProtonSteamInstallCoordinator`), and its starter accepts only that program.
- On Windows that name only serves to recognise the game's folder, which always holds both. Steam starts the game and may ask which one.

## New version

1. Set `src/version.h`, build, run all tests, then `python3 tools/make_release.py VERSION`.
2. Push, and wait for the "Windows" workflow: loading, NVDA, 3D sound, Defender.
3. Pack for the manager with `amm-author package build`, once with `--target-platform windows`, once with `proton` and `--proton-config proton.json`, as `mortal-kombat-11-VERSION-windows.zip` and `-linux.zip`.
4. GitHub pre-release `vVERSION` with these two and the zip for installing by hand.
5. Start the "Windows" workflow by hand with the version: it checks the published packages.
6. Only then the catalog: `release add`, `index validate`, `index publish`. Compare the published checksums.

Every release needs the maintainer's yes.
