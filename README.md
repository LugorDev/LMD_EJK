# LugormodJK

LugormodJK is a Jedi Academy multiplayer client for Lugormod, based on [JoF EternalJK](https://github.com/JediofFreedom/JoF_EJK) and [EternalJK](https://github.com/eternalcodes/EternalJK).

## For players

1. [Download the latest release](https://github.com/LugorDev/LugormodJK/releases/latest). For 64-bit Windows, choose `LugormodJK-windows-x86_64.zip`.
2. Extract into your Jedi Academy folder so `GameData` merges with the existing directory.
3. Launch `GameData/lugormodjk.x86_64.exe` or `GameData/lugormodjk.x86.exe`.

Windows players on LMD_EJK can use `/update` and repeat it when prompted to restart. The compatibility launcher keeps the old shortcut working. On first startup, LugormodJK imports existing EternalJK settings into `LugormodJK/lugormodjk.cfg` and keeps the originals. Existing LugormodJK settings take priority.

OpenGL (`rd-lugormodjk`) is the default renderer. The native Vulkan renderer is
also built from source by default (`BuildMPRdVulkan=ON`) and is opt-in.
Select it with `+set cl_renderer rd-vulkan`; add `+set cl_rendererFallback 0`
when testing to require that renderer. It uses Vulkan directly, without an
OpenGL rendering layer. See [backend provenance and build details](codemp/rd-vulkan/UPSTREAM.md)
and [Vulkan regression checks](tests/vulkan-pipeline-cache/README.md).


## License

[![License](https://img.shields.io/github/license/eternalcodes/EternalJK.svg)](https://github.com/eternalcodes/EternalJK/blob/master/LICENSE.txt)

OpenJK is licensed under GPLv2 as free software. You are free to use, modify and redistribute OpenJK following the terms in LICENSE.txt.

## Credits
### JoF Maintainers/Contributors
* [Milamber](https://github.com/Milamber0)
* Daniel
* [Jediman](https://github.com/Jediman9973)
* [lumayaa](https://github.com/lumayaa)
* [Sol-Vulpes](https://github.com/Sol-Vulpes)
* [Clix (looZ149)](https://github.com/looZ149)

### External Contributors
* [bucky](https://github.com/Bucky21659) - special thanks for giving us the starting point of this client.
* [eternal](https://github.com/eternalcodes)
* [loda](https://github.com/videoP)
* [SomaZ](https://github.com/SomaZ) - for the Rend2 renderer version we package with our releases: [![Fork](https://img.shields.io/badge/repository-OpenJK-brightgreen.svg)](https://github.com/SomaZ/OpenJK)
* [Sunny](https://github.com/JKSunny) - for the native JKA Vulkan port that our EJK-maintained renderer derives from: [![Fork](https://img.shields.io/badge/repository-EternalJK-brightgreen.svg)](https://github.com/JKSunny/EternalJK). Releases build our renderer from the source in this repository; see [provenance and EJK changes](codemp/rd-vulkan/UPSTREAM.md).
* [Tayst](https://github.com/taysta) - for changes contributed to Sunny's EJK which we sourced from.
* [Circa](https://jkhub.org/files/file/4564-elegance-hud-hd/) - for the HD Elegance HUD textures, based on the original HUD by [DarthNormaN](https://jkhub.org/files/file/296-elegance-hud/).
* [Alereon](https://github.com/Alereon) - for the Cosmetics feature (hats and capes)
* [Jedi Knight Galaxies Developers](https://github.com/JKGDevs) - for their Dialogue feature 
