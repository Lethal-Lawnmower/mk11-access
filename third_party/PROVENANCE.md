# Third-party provenance

| Part | Version | Licence | Source |
|---|---|---|---|
| MinHook, linked into `dinput8.dll` | 1.3.4, c3fcafdc | BSD 2-clause | unmodified |
| Prism `prism.dll`, 64-bit, for Windows and Linux | v0.18.4, 2819206318c3 | MPL-2.0 | https://github.com/ethindp/prism, unmodified; built on GitHub by the workflow of Injustice Access, run 49146681627; SHA-256 723e649b43988ccf... |
| `prism_orca_bridge.dll` and `.dll.so`, 64-bit | the same | MPL-2.0 | the same, unmodified; built on 2026-12-12 with the script of Injustice Access, now `tools/build_prism_linux.sh` |
| Steam Audio `phonon.dll`, 64-bit, and headers | 4.8.1, SHA-256 of the DLL ca3dbc01dbc24492... | Apache-2.0; parts in it: `steamaudio/THIRDPARTY.md`, among them Intel IPP (Intel Simplified Software License) | `steamaudio_4.8.1.zip` of https://github.com/ValveSoftware/steam-audio, SHA-256 4a0aa5ec1176f38f... as published there; unmodified |
| Krypt sounds, 8 `.wav` files | 2026-12-19 | by permission of Amethyst, for this mod; not under the GPL | Amethyst's accessibility mod for Final Fantasy VII Rebirth, 0.1.0; changed, see `krypt-sounds/NOTICE.txt` |
| Prism headers, NOTICE, LICENSES | the same | MPL-2.0 and bundled | the same |

Steam Audio may be combined with this mod: `LICENSE-EXCEPTION.md`, extended on 2026-12-19.

The ready-built files are the ones of Injustice 2 Access and are not for the source repository. `tools/build_prism_linux.sh` can also build a
`prism.dll` for Orca only, with the patch in `prism/patches` (the script's 64-bit-only version here has not been run yet). The bridge contains
GCC's C++ runtime (GPL with the runtime library exception).

The mod's own code began as a copy of Injustice Access (GPL-3.0-only with an added permission, same author).
`src/*.inc` and the names in `src/screens.cpp` are paths, labels and facts read from the game's movies; they hold no game text, pictures or code.
