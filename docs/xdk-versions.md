# XDK versions of our Xbox 360 ports

Read 2026-12-11. Later ports record their XDK in their own notes. A game's XDK decides how far its Direct3D is from the layout the base's Renut was written for (Beautiful Katamari's 2.0.5632: docs/xdk-notes.md), so it is worth checking first when starting a port.

## XDK by game

The 35 games read span XDK builds 2.0.1884 (Hexic HD) to 2.0.21256 (Peggle 2). Five title updates moved to a newer XDK: Hexic HD's (2.0.1888), Kameo's (2.0.2135), Banjo-Kazooie's (2.0.7978), A Kingdom for Keflings' (D3D 2.0.7661) and Pac-Man Championship Edition DX's (2.0.21250); every other title update kept its game's. Sorted oldest XDK first.

| Game | Port | Title ID | XDK | Highest QFE | Title update |
|---|---|---|---|---|---|
| Hexic HD | [hexichd-nx](https://github.com/ChanseyIsTheBest/hexichd-nx) | 584107D1 | 2.0.1884 | 0 | v2.0.1885.0, **2.0.1888 QFE 0** |
| Kameo: Elements of Power | [kameo-nx](https://github.com/ChanseyIsTheBest/kameo-nx) | 4D5307D2 | 2.0.2099 | 9 | v0.0.2.1, **2.0.2135 QFE 1** |
| Project Gotham Racing 3 | [pgr3-nx](https://github.com/ChanseyIsTheBest/pgr3-nx) | 4D5307D1 | 2.0.2099 | 12 | v0.0.5.4, same XDK |
| Zuma | [zuma-nx](https://github.com/ChanseyIsTheBest/zuma-nx) | 584107EF | 2.0.2135 | 1 | v0.0.3.1, same XDK |
| Ridge Racer 6 | [rr6-nx](https://github.com/ChanseyIsTheBest/rr6-nx) | 4E4D07D3 | 2.0.2135 | 1 | none |
| Wik and the Fable of Souls | wik-nx (local only) | 584107DD | 2.0.2135 | 1 | Title Update 1, same XDK |
| Feeding Frenzy | [feedingfrenzy-nx](https://github.com/ChanseyIsTheBest/feedingfrenzy-nx) | 584107F1 | 2.0.2571 | 1 | none |
| Culdcept Saga | [culdcept-nx](https://github.com/ChanseyIsTheBest/culdcept-nx) | 424107DD | 2.0.3424 | 0 | none |
| Viva Piñata | vivapinata-nx (local only) | 4D5307F2 | 2.0.3529 | 1 | none |
| Hexic 2 | [hexic2-nx](https://github.com/ChanseyIsTheBest/hexic2-nx) | 58410826 | 2.0.5426 | 2 | v0.0.2.2, same XDK |
| Beautiful Katamari | [katamari-nx](https://github.com/ChanseyIsTheBest/katamari-nx) | 4E4D07DC | 2.0.5632 | 0 | none |
| Halo 3 | halo3-nx (local only) | 4D5307E6 | 2.0.6132 | 4 | v0.0.3.42, same XDK |
| Project Gotham Racing 4 | pgr4-nx (local only) | 4D5307F9 | 2.0.6132 | 2 | title update, same XDK |
| Feeding Frenzy 2: Shipwreck Showdown | [feedingfrenzy2-nx](https://github.com/ChanseyIsTheBest/feedingfrenzy2-nx) | 5841088C | 2.0.6534 | 1 | none |
| Poker Smash | [pokersmash-nx](https://github.com/ChanseyIsTheBest/pokersmash-nx) | 5841089C | 2.0.6534 | 4 | v0.0.2.4, same XDK |
| Banjo-Kazooie: Nuts & Bolts | [renut_nx](https://github.com/ChanseyIsTheBest/renut_nx) (banjo-nx, private) | 4D5307ED | 2.0.7645 | 1 | v0.0.3.1, **2.0.7978 QFE 3** |
| A Kingdom for Keflings | [keflings-nx](https://github.com/ChanseyIsTheBest/keflings-nx) | 584108DB | 2.0.7645 | 1 | v0.0.3.2, D3D 2.0.7661 |
| Peggle | [peggle1-nx](https://github.com/ChanseyIsTheBest/peggle1-nx) | 58410889 | 2.0.7776 | 0 | v0.0.4.2, same XDK |
| Mushihimesama Futari | [futari-nx](https://github.com/ChanseyIsTheBest/futari-nx) | 435A07D7 | 2.0.9328 | 4 | none |
| Ketsui: Kizuna Jigoku Tachi | [ketsui-nx](https://github.com/ChanseyIsTheBest/ketsui-nx) | 465607D1 | 2.0.9328 | 9 | none |
| Skate 3 | [skate3recomp-nx](https://github.com/ChanseyIsTheBest/skate3recomp-nx) | 454108E6 | 2.0.9328 | 9 | v0.0.3.3, same XDK |
| Sonic & SEGA All-Stars Racing | [ssasr-nx](https://github.com/ChanseyIsTheBest/ssasr-nx) | 53450815 | 2.0.9328 | 9 | v0.0.2.1, same XDK |
| Guwange | [guwange-nx](https://github.com/ChanseyIsTheBest/guwange-nx) | 58410A78 | 2.0.11164 | 3 | v0.0.1.4, same XDK |
| A World of Keflings | worldkeflings-nx (local only) | 584109DB | 2.0.11164 | 3 | none |
| Pac-Man Championship Edition DX | [pacman-nx](https://github.com/ChanseyIsTheBest/pacman-nx) | 58410A8C | 2.0.11164 | 3 | v0.0.3.2, **2.0.21250 QFE 6** |
| Blur | [blur-nx](https://github.com/ChanseyIsTheBest/blur-nx) | 41560845 | 2.0.11164 | 0 | v0.0.2.1, same XDK |
| Bejeweled Blitz LIVE | bejeweledblitz-nx (local only) | 58410A57 | 2.0.20209 | 3 | none |
| Bangai-O HD: Missile Fury | [bangaio-nx](https://github.com/ChanseyIsTheBest/bangaio-nx) | 58410AF2 | 2.0.20209 | 3 | none |
| ilomilo | [ilomilo-nx](https://github.com/ChanseyIsTheBest/ilomilo-nx) | 58410A1B | 2.0.20209 | 0 | v0.0.1.2, same XDK |
| Bejeweled 3 | [bejeweled3-nx](https://github.com/ChanseyIsTheBest/bejeweled3-nx) | 584111D6 | 2.0.20764 | 0 | none |
| Zuma's Revenge! | [zumasrevenge-nx](https://github.com/ChanseyIsTheBest/zumasrevenge-nx) | 584111E9 | 2.0.20871 | 2 | none |
| Sonic Adventure 2 | [sa2-nx](https://github.com/ChanseyIsTheBest/sa2-nx) | 58411202 | 2.0.21076 | 9 | none |
| Sonic & All-Stars Racing Transformed | [sasrt-nx](https://github.com/ChanseyIsTheBest/sasrt-nx) | 5345085D | 2.0.21119 | 0 | none |
| NiGHTS into Dreams... | [nights-nx](https://github.com/ChanseyIsTheBest/nights-nx) | 58411268 | 2.0.21173 | 0 | v0.0.1.1, same XDK |
| Peggle 2 | [peggle2-nx](https://github.com/ChanseyIsTheBest/peggle2-nx) | 58411436 | 2.0.21256 | 0 | none |

Not read: Sonic Unleashed ([UnleashedRecomp-NX](https://github.com/ChanseyIsTheBest/UnleashedRecomp-NX)) and Sonic the Hedgehog (2006) ([MarathonRecomp-NX](https://github.com/ChanseyIsTheBest/MarathonRecomp-NX)). Neither game's executable is on D: or E:.

## Details

Each game imports xboxkrnl.exe and xam.xex at its XDK build except Beautiful Katamari and Culdcept Saga (2.0.5766, against their 2.0.5632 and 2.0.3424 libraries; Culdcept Saga links Direct3D and XAudio as their link-time-code-generation builds, D3D9LTCG and XAUDLTCG), and both libraries ask for the same minimum kernel. Only the executables built with XDK 2.0.11164 or later record their compiler and linker. Pac-Man Championship Edition DX's title update moved its libraries to 2.0.21250 but still imports the kernel at 2.0.11164. Hexic HD's executable version is numbered like an XDK build, so its update's 2.0.1885.0 is easy to misread: that update's libraries are 2.0.1888.

| Game | Executable version | Kernel imports | Minimum kernel | Compiler (C1/C2) | Linker |
|---|---|---|---|---|---|
| Hexic HD | 2.0.1884.0 (TU 2.0.1885.0) | 2.0.1884.0 (TU 2.0.1888.0) | 2.0.1861.0 | not recorded | not recorded |
| Kameo: Elements of Power | 0.0.0.1 (TU 0.0.2.1) | 2.0.2099.0 (TU 2.0.2135.0) | 2.0.1861.0 | not recorded | not recorded |
| Project Gotham Racing 3 | 0.0.0.4 (TU 0.0.5.4) | 2.0.2099.0 | 2.0.1861.0 | not recorded | not recorded |
| Zuma | 0.0.1.1 (TU 0.0.3.1) | 2.0.2135.0 | 2.0.1861.0 | not recorded | not recorded |
| Ridge Racer 6 | 0.0.0.4 | 2.0.2135.0 | 2.0.1861.0 | not recorded | not recorded |
| Wik and the Fable of Souls | 0.0.1.1 (TU 1) | 2.0.2135.0 | 2.0.1861.0 | not recorded | not recorded |
| Feeding Frenzy | 0.0.1.1 | 2.0.2571.0 | 2.0.1861.0 | not recorded | not recorded |
| Culdcept Saga | 0.0.0.1 | 2.0.5766.0 | 2.0.5766.0 | not recorded | not recorded |
| Viva Piñata | 0.0.0.1 | 2.0.3529.0 | 2.0.2858.0 | not recorded | not recorded |
| Hexic 2 | 0.0.1.2 (TU 0.0.2.2) | 2.0.5426.0 | 2.0.1861.0 | not recorded | not recorded |
| Beautiful Katamari | 0.0.0.4 | 2.0.5766.0 | 2.0.5766.0 | not recorded | not recorded |
| Halo 3 | 0.0.0.42 (TU 0.0.3.42) | 2.0.6132.0 | 2.0.5766.0 | not recorded | not recorded |
| Project Gotham Racing 4 | 0.0.0.1 (TU not read) | 2.0.6132.0 | 2.0.5766.0 | not recorded | not recorded |
| Feeding Frenzy 2 | 0.0.1.2 | 2.0.6534.0 | 2.0.1861.0 | not recorded | not recorded |
| Poker Smash | 0.0.1.4 (TU 0.0.2.4) | 2.0.6534.0 | 2.0.5759.0 | not recorded | not recorded |
| Banjo-Kazooie: Nuts & Bolts | 0.0.0.1 (TU 0.0.3.1) | 2.0.7645.0 (TU 2.0.7978.0) | 2.0.6717.0 | not recorded | not recorded |
| A Kingdom for Keflings | 0.0.1.2 (TU 0.0.3.2) | 2.0.7645.0 | 2.0.1861.0 | not recorded | not recorded |
| Peggle | 0.0.1.2 (TU 0.0.4.2) | 2.0.7776.0 | 2.0.1861.0 | not recorded | not recorded |
| Mushihimesama Futari | 0.0.0.1 | 2.0.9328.0 | 2.0.8498.0 | not recorded | not recorded |
| Ketsui: Kizuna Jigoku Tachi | 0.0.0.1 | 2.0.9328.0 | 2.0.8955.0 | not recorded | not recorded |
| Skate 3 | 0.0.0.3 (TU 0.0.3.3) | 2.0.9328.0 | 2.0.8955.0 | not recorded | not recorded |
| Sonic & SEGA All-Stars Racing | 0.0.0.1 (TU 0.0.2.1) | 2.0.9328.0 | 2.0.8955.0 | not recorded | not recorded |
| Guwange | 0.0.0.4 (TU 0.0.1.4) | 2.0.11164.0 | 2.0.9199.0 | 16.0.10224.0 | 10.0.10224.0 |
| A World of Keflings | 0.0.0.2 | 2.0.11164.0 | 2.0.9199.0 | 16.0.10224.0 | 10.0.10224.0 |
| Pac-Man Championship Edition DX | 0.0.0.2 (TU 0.0.3.2) | 2.0.11164.0 | 2.0.9199.0 | 16.0.10224.0 (TU 16.0.11886.0) | 10.0.10224.0 (TU 10.0.11886.0) |
| Blur | 0.0.0.1 (TU 0.0.2.1) | 2.0.11164.0 | 2.0.8955.0 | 16.0.10224.0 | 10.0.10224.0 |
| Bejeweled Blitz LIVE | 0.0.0.3 | 2.0.20209.0 | 2.0.9199.0 | 16.0.10224.0 | 10.0.10224.0 |
| Bangai-O HD: Missile Fury | 0.0.0.2 | 2.0.20209.0 | 2.0.9199.0 | 16.0.10224.0 | 10.0.10224.0 |
| ilomilo | 0.0.0.2 (TU 0.0.1.2) | 2.0.20209.0 | 2.0.9199.0 | 16.0.10224.0 | 10.0.10224.0 |
| Bejeweled 3 | 0.0.0.1 | 2.0.20764.0 | 2.0.12611.0 | 16.0.11886.0 | 10.0.11886.0 |
| Zuma's Revenge! | 0.0.0.1 | 2.0.20871.0 | 2.0.12611.0 | 16.0.11886.0 | 10.0.11886.0 |
| Sonic Adventure 2 | 0.0.0.3 | 2.0.21076.0 | 2.0.12611.0 | 16.0.11886.0 | 10.0.11886.0 |
| Sonic & All-Stars Racing Transformed | 0.0.0.2 | 2.0.21119.0 | 2.0.15574.0 | 16.0.11886.0 | 10.0.11886.0 |
| NiGHTS into Dreams... | 0.0.0.1 (TU 0.0.1.1) | 2.0.21173.0 | 2.0.12611.0 | 16.0.11886.0 | 10.0.11886.0 |
| Peggle 2 | 0.0.0.4 | 2.0.21256.0 | 2.0.12611.0 | 16.0.11886.0 | 10.0.11886.0 |

The extra modules some games load match their game's XDK: Sonic Adventure 2's Data_DLL.xex (2.0.21076), Futari's character modules (2.0.9328), Skate 3's EAWebkit.xex (2.0.9328 QFE 9), Halo 3's four Waves audio DLLs (2.0.6132 QFE 2) and the Geometry Wars: Waves executables (gw.xex) inside Project Gotham Racing 3 (2.0.2099 QFE 11) and 4 (2.0.6132 QFE 2).

## How these were read

The versions come from each game's own `default.xex` header, read from the port folders on D: and E: (19 games on 2026-10-29, 8 more on 2026-11-04, 8 more on 2026-12-11).

- **XDK**: the static-library list (XEX2 header `0x000200FF`) names every XDK library linked in, such as XAPILIB, D3D9, XAUDIO2 and XBOXKRNL, with its version. The build number is the XDK; the highest QFE (quick-fix) level among them is listed separately, so 2.0.9328.9 reads as build 9328, QFE 9.
- **Kernel imports**: the import-library list (`0x000103FF`) gives the xboxkrnl.exe and xam.xex version each game linked against, and the minimum version it runs on.
- **Title updates**: each `.xexp` header delta was applied to the base header the way ReXGlue's `XexModule::ApplyPatch` does it (LZX delta, with the SDK's libmspack), then the same lists were read. A Kingdom for Keflings' update was read from D3D's build constant in its recompiled image instead (0x000200001DED4000 = 2.0.7661.0; the base game's is 2.0.7645.1). For Halo 3, Hexic 2, Hexic HD, Kameo and Pac-Man Championship Edition DX, the same constant in the patched image agrees with the header (2.0.6132.0, 2.0.5426.2, 2.0.1888.0, 2.0.2135.0, 2.0.21250.0). For the eight games read on 2026-12-11 the same constant was read from each port's patched image: Project Gotham Racing 3 2.0.2099.6, Wik 2.0.2135.0, Project Gotham Racing 4 2.0.6132.4, Poker Smash 2.0.6534.1, Sonic & SEGA All-Stars Racing 2.0.9328.0, Blur 2.0.11164.0 and ilomilo 2.0.20209.3, each its game's build. A title update of "none" means none among the port's files, not that none was released.
- Only build numbers are given. They are not mapped to XDK release names ("November 2009" and the like), since nothing here confirms that mapping.
- The C++ runtime (LIBCPMT) in the newest games is 2.0.11886, the compiler's own build, not their XDK. Halo 3's RTDMP library is 2.0.4902, older than the rest of its libraries.

## Natives for XDK library code

The XDK links the same library code into every game of a build, so a hand-written native of one game's library function serves every game of that build once the function is found there. The ultimate base's `tools/xdk_sigmatch.py` finds it by signature, and `tools/crt_signatures.py` matches the C runtime across builds. These are the XDK library functions our ports have hand-written natives for, by the build of the code they replace, read on 2026-12-11 from each port's `app/src/cpu/hot/hand.txt`. The C runtime changed little between builds: the PopCap ports from Zuma (2.0.2135) to Peggle 2 (2.0.21256) share Peggle 2's memset and memcpy natives and Feeding Frenzy's memmove and _stricmp, byte for byte. The game's own functions also have natives in most ports; those serve only their game.

| XDK | Game | C runtime | Direct3D | XAudio |
|---|---|---|---|---|
| 2.0.1884 | Hexic HD | memcpy, memset |  |  |
| 2.0.2099 | Kameo: Elements of Power | memcpy, memset | the vertex and pixel shader float-constant writers |  |
| 2.0.2099 | Project Gotham Racing 3 | memcpy, memset |  |  |
| 2.0.2135 | Ridge Racer 6 | memcpy |  |  |
| 2.0.2135 | Zuma | memcpy, memmove, memset, _stricmp |  |  |
| 2.0.2571 | Feeding Frenzy | memcpy, memmove, memset, _stricmp, strstr |  |  |
| 2.0.5632 | Beautiful Katamari | memcpy, memset, the word copy |  |  |
| 2.0.6132 | Project Gotham Racing 4 | memcpy (two forms), memmove, _finite | the vertex and pixel shader float-constant writers | a reverb, a submix effect, the router |
| 2.0.6534 | Feeding Frenzy 2: Shipwreck Showdown | memcpy, memmove, memset, _stricmp |  |  |
| 2.0.7645 | A Kingdom for Keflings | memcpy, memset, wcscmp | the state flush (register words) |  |
| 2.0.7776 | Peggle | memcpy, memset |  |  |
| 2.0.7978 (title update 3) | Banjo-Kazooie: Nuts & Bolts | memcpy, memset | the vertex and pixel shader float-constant writers, the state flush (register words, float constants) | a per-voice filter, the ramped channel mix |
| 2.0.9328 | Sonic & SEGA All-Stars Racing | memcpy |  |  |
| 2.0.11164 | Blur | memcpy, memset |  |  |
| 2.0.20209 | Bangai-O HD: Missile Fury | memcpy, memmove, memset | the vertex and pixel shader float-constant writers |  |
| 2.0.20209 | Bejeweled Blitz LIVE | memcpy, memmove, memset, _stricmp |  |  |
| 2.0.20764 | Bejeweled 3 | memcpy, memset |  |  |
| 2.0.20871 | Zuma's Revenge! | memcpy, memmove, memset, _stricmp |  |  |
| 2.0.21076 | Sonic Adventure 2 | memcpy, memmove, memset | the vertex and pixel shader float-constant writers |  |
| 2.0.21173 | NiGHTS into Dreams... | memcpy, memset |  |  |
| 2.0.21256 | Peggle 2 | memcpy, memset |  |  |

A native serves another game only after it is checked there: the base's `tools/run_pc_verify.ps1` runs it beside the recompiled original and must report 0 differences, with the counts showing it ran.
