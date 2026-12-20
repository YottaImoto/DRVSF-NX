# BOLT on the Switch

renut-ultimate (2026-12-11, the user: "I want to do this BOLT's own instrumentation mode ... I want to try and BOLT the
entire game on top of LTO+PGO but we can just try getting BOLT working on its own first"). Built on FNV-NX v1.1's BOLT
preparation (CypherNoodle/FNV-NX 6b932cf, GPL-3.0: `docs/bolt-switch.md`, `tools/bolt-switch-llvm21.patch`).

[LLVM BOLT](https://github.com/llvm/llvm-project/tree/main/bolt) rewrites a linked program from a profile: it lays out
each function's blocks so the taken path falls through, splits the cold blocks away and orders the functions so the hot
ones share cache lines and pages. Its profile is branch counts. On Linux they come from the CPU's branch records (LBR,
sampled) or from BOLT's own instrumentation: `llvm-bolt -instrument` adds a counter to the branches of every function it
rewrites, the instrumented program counts while it runs, and the counts become exact branch counts for that binary. The
Switch has no branch records, so this base takes the instrumentation route. The instrumented build runs slower, but the
paths it takes, and how often, are the same.

**Not a step of the prompts** (the user, 2026-12-13: 5 % of the render thread is not worth the time it takes). Over a PGO + LTO build
that is all it gives; this page and the tools stay for a port that wants it.

Status (2026-12-12): the whole chain works on the console with Katamari, both ways ("What is verified"). Over a plain
build: the main game thread 7-8 % less CPU a frame, the second game thread 16 %, the frame rate up 2-4 %. Over a fresh
PGO + LTO build, every function profiled: the main game thread -0.3 % (noise), the second -1.3 %, the render thread
-4.6 % (0.05 ms a frame), the frame rate at the 60 fps cap either way. PGO + LTO alone took the main thread from 9.81
to 5.18 ms a frame, so it already lays the hot code out as BOLT would: ship PGO + LTO, and use BOLT where a port has no
PGO build, or where the render thread is what limits the frame (PGR4, 3,800 draws a frame: -0.6 ms, -5 %, over a fully
profiled PGO + LTO build, 2026-12-13).

## What is different on the Switch

| Linux | Switch | Here |
|---|---|---|
| BOLT puts new code and data in new load segments | elf2nro maps only the first three (code, read-only data, data) | The linker script reserves room in the code segment (`__bolt_reserved_start/_end`, BOLT's own convention) and, with this base's patch, in the data segment for the counters (`__bolt_reserved_rw_start/_end`) |
| BOLT's counter increment is LSE's `ldadd` | The Cortex-A57 is ARMv8.0: `ldadd` is an undefined instruction | `--aarch64-instr-no-lse` (this base's patch): load, add, store. Two threads counting the same branch at the same moment can lose an increment, as GCC's `-fprofile-update=single` |
| The runtime starts at the ELF entry, maps its counters, forks a writer, reads its tables from `/proc/self/exe` | An NRO starts at offset 0; no fork, no `/proc` | `tools/switch/bolt/bolt_rt_switch.*`: only BOLT's required symbols and the indirect-call handlers. The app (`app/src/renut_bolt.cpp`) turns the handlers on and writes the counters to the SD card; the PC turns them into `.fdata` with BOLT's own writer |
| libnx's `.text` starts at address 0 with crt0 | BOLT 21 looks up no section at 0 | crt0 in a section of its own (`.nx-start`) and FNV-NX's three fixes to BOLT (sections at 0, `_start` at 0, an unresolved GOT reference) |

## The pieces

- `app/CMakeLists.txt`, `RENUT_SWITCH_BOLT` (OFF): the BOLT layout. GCC's hot/cold function split off everywhere
  (`-fno-reorder-blocks-and-partition`; a build without PGO has no `.cold` parts anyway), `--emit-relocs`, libnx's
  linker script with `.nx-start`, `.bolt.reserve` (`RENUT_SWITCH_BOLT_RESERVE_MB`, 128) and `.bolt.reserve.rw`
  (`RENUT_SWITCH_BOLT_RW_RESERVE_MB`, 48; 0 leaves it out), and the unstripped ELF kept as `renut.bolt-input.elf`. The
  NRO the build makes is the control: the same code at the same addresses without BOLT. Both reserves are file-backed
  zeros, so they are in the NRO whole: the defaults are room for an instrumented build, and the NRO that ships is
  linked again at the size BOLT used ("Sizing the reserves"). With LTO, `RENUT_SWITCH_BOLT_LTO_CACHE` (on) links with
  GCC's `-flto-incremental`, so that second link reuses each LTRANS partition's code.
- `tools/switch/bolt/bolt-switch-llvm21.patch`: FNV-NX's patch and this base's two changes, for the LLVM 21.1.8 source.
- `tools/switch/bolt/bolt_rt_switch.S`, `.c`, `build_runtime.sh`: `libbolt_rt_instr_switch.a` (devkitA64).
- `tools/switch/bolt/bolt_nro.py`: a BOLT output ELF to an NRO. Checks the three segments; for an instrumented ELF,
  fills `renut_bolt_info` from the runtime's descriptor and puts the entry back.
- `app/src/renut_bolt.cpp`: in an instrumented NRO, the dumps: `bolt/counters_<N>.bin` beside the NRO every
  `renut_bolt_dump_seconds` (60), on losing focus and at exit; `renut_bolt_indirect_calls` (true). Any other NRO: nothing.
- `tools/switch/bolt/counters_to_fdata.py` and `counters_to_fdata.cpp` / `build_converter.sh`: the dumps to `.fdata`,
  checked against the instrumented ELF (the SHA-256 of its `.bolt.instr.tables`) and added together across sessions.

## Building llvm-bolt (WSL)

BOLT runs on Linux. On Windows: WSL with Ubuntu 24.04, LLVM 21.1.8's development packages from apt.llvm.org
(`llvm-21-dev`, `llvm-21-tools`), and the LLVM 21.1.8 source (BOLT's standalone build needs `llvm/` for the AArch64
target's TableGen files). WSL's VM needs its memory free when it starts: on a machine shared with other builds, start it
when they leave room (`%USERPROFILE%\.wslconfig`: `memory=8GB` was enough for a few thousand functions instrumented;
instrumenting every function of Katamari ran out of it, so `memory=16GB` for that).

```sh
cd llvm-project-21.1.8.src
patch -p1 < tools/switch/bolt/bolt-switch-llvm21.patch
cmake -S bolt -B build -G Ninja -DLLVM_DIR=/usr/lib/llvm-21/lib/cmake/llvm -DBOLT_TARGETS_TO_BUILD='AArch64;X86' \
  -DBOLT_ENABLE_RUNTIME=OFF -DLLVM_INCLUDE_TESTS=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build --target llvm-bolt --parallel 3
bash tools/switch/bolt/build_converter.sh /path/to/llvm-project-21.1.8.src out/bolt
```

and on Windows (Git Bash): `bash tools/switch/bolt/build_runtime.sh` (`out/bolt/libbolt_rt_instr_switch.a`).

## The run

1. Build with `RENUT_SWITCH_BOLT=ON` (its own folder: `BUILD_DIR=app\out\switch-bolt`,
   `CMAKE_EXTRA=-DRENUT_SWITCH_BOLT=ON`). Keep its `renut.bolt-input.elf`: the profile belongs to it.
2. Instrument it:
   ```sh
   tools/switch/bolt/run_bolt.sh instrument renut.bolt-input.elf renut.instr.elf out/bolt/libbolt_rt_instr_switch.a
   ```
   (`llvm-bolt -instrument --aarch64-instr-no-lse --runtime-instrumentation-lib=... -skip-funcs=_start,...`)
   To count only some functions (`-funcs-file-no-regex=LIST`), the list needs BOLT's own names: it gives a file-private
   function a suffix (`FastDrawLocked...` is `.../1` to BOLT), so a name from `nm` selects nothing, without a word
   (found by pgr4-nx, 2026-12-12). Run the pass once, take the names from its `skipping processing NAME per user
   request` lines (without the `(*N)`), put the missing ones in the list and run it again.
3. `python tools/switch/bolt/bolt_nro.py renut.instr.elf out/bolt/renut_instr.nro --build-dir app/out/switch-bolt`
   (writes `renut_instr.elf`, the filled ELF, beside it).
4. On the console (the user's word, the console slot arranged with the other sessions): the NRO in the game's folder,
   play the scenes to optimise; the log says `[bolt] instrumented NRO: ...` at the start and `[bolt] counters dumped`
   each minute. Fetch `bolt/counters_*.bin`.
5. `python tools/switch/bolt/counters_to_fdata.py out/bolt/renut_instr.elf out/bolt/katamari.fdata counters_*.bin`
6. Optimise the input ELF with the profile:
   ```sh
   tools/switch/bolt/run_bolt.sh optimize renut.bolt-input.elf renut.bolt.elf katamari.fdata
   ```
   (`-data= -reorder-blocks=ext-tsp -reorder-functions=cdsort -split-functions -split-all-cold -split-eh`)
7. `bolt_nro.py renut.bolt.elf out/bolt/renut_bolt.nro --build-dir app/out/switch-bolt`. It reports what BOLT used of
   each reserve and the sizes for the final link.
8. The final link ("Sizing the reserves"): the same folder with the reported sizes, BOLT again with the same profile,
   `bolt_nro.py`, then a console ABBA against that link's own NRO (the control).

## Sizing the reserves

The user (2026-12-12): "fix the reserve to what bolt actually uses". A reserve is file-backed: what BOLT leaves of it
is still in the NRO and in memory. It sits after `.text`, so a different size moves only the read-only data and the
data after it, not one function: the reserve starts at the same address and BOLT's `.fdata` (function names and offsets
in them) fits every link of the same objects. So:

1. Link with room to spare (the defaults; every function instrumented needs more, see "What is verified").
2. Instrument, profile, optimise (steps 2-7). `bolt_nro.py` prints `code reserve: X of Y MB used by BOLT` and
   `a final link sized to this output: -DRENUT_SWITCH_BOLT_RESERVE_MB=N -DRENUT_SWITCH_BOLT_RW_RESERVE_MB=0`: the code
   rounded up and 1 MB over, the data reserve 0 (only the counters go there).
3. `cmake -DRENUT_SWITCH_BOLT_RESERVE_MB=N -DRENUT_SWITCH_BOLT_RW_RESERVE_MB=0 <folder>` and build: the linker script
   changes, so only the link runs (with LTO, its whole-program step again and the LTRANS code from the cache).
4. `run_bolt.sh optimize` on the new `renut.bolt-input.elf` with the same `.fdata`, `bolt_nro.py`. BOLT stops with an
   error rather than write past a reserve that is too small.

Katamari's plain build, console profile: BOLT used 15.1 MB of the 128 MB and none of the 48 MB; linked again at 17 MB
and 0, the same profile reordered the same 3,345 functions with the same `-dyno-stats`, and the NRO is 91.3 MiB instead
of 250.3 MiB (the everyday NRO: 74.3 MiB, so the reserve is all BOLT costs). BOLT starts its new code at a 2 MB boundary, so the first part of the reserve
(0.77 MB here) stays empty.

## Two things the probe found

- libnx's crt0 must stay at address 0: an NRO starts there, and crt0 takes the load address from its own place (`sub
  x6, x30, #0x88`). Without a profile BOLT moves every function, `_start` too, so the NRO ran the old copy of the
  program. `-skip-funcs=_start` (every pass, `run_bolt.sh`) keeps it there with its calls pointed at the moved
  functions. The same list keeps the SDK's hand-written entries as they are: `__libnx_exception_entry` and
  `RexExceptionReturnEntry` (crt0 reaches the entry with a `b` of 128 MB, and it reads the faulting registers before
  it saves them: pgr4-nx found a linker veneer in front of it overwrite x16 in a 221 MB NRO), `rex_fiber_swap` and
  `rex_fiber_entry` (they change `sp`). BOLT's counters push registers and flags, and none of them is hot.
- Do not strip a BOLT output before elf2nro. BOLT shrinks `.bolt.reserve` to end where its new code starts, so no
  section covers the rest of the reserve and `strip` cuts the code segment back to the last section: a gap before the
  read-only segment, which Ryujinx refuses ("The specified file is not supported"). `bolt_nro.py` gives elf2nro the
  unstripped ELF (it reads only the program headers).
- BOLT maps sections in rounds (its output, then the runtime), so the writable reserve keeps one cursor across them
  (the first patch restarted it each round: the runtime's table was written over the counters), and the runtime is one
  object (`ld -r`): BOLT links archive members one by one, and a reference from one to the other resolved to 0.

## What Katamari found

- An upstream BOLT bug: `patchELFAllocatableRelrSection` writes each fixed relative-relocation addend at the file offset
  equal to its address. That holds for a usual Linux PIE; in libnx's layout the load segments are 0x10000 into the file,
  so every function pointer BOLT moved in `.data` (the game's function table) was written 0x10000 too low, over
  `.dynamic` (and the probe's over unused reserve, so it never showed there). libnx's `__nx_dynamic` then read
  `DT_RELA` as a code address and stopped on a relocation that is not `R_AARCH64_RELATIVE` (0x403); its abort report
  needs newlib, not set up yet, and recursed until the stack ran out. The patch converts the address with
  `getFileOffsetForAddress`.
- How it was found: the BOLT output with `__wrap_diagAbortWithResult` patched to branch to libnx's own
  `diagAbortWithResult` (an `svcBreak`, so Ryujinx printed the first abort's stack), then `.dynamic` compared before
  and after (`readelf -d`).

## The probe

`tools/switch/bolt/probe/`: `probe.c` (a loop of 2,000,000 steps, an indirect call through a table of three, a switch;
the same info block and dump as the app), `build_probe.sh` (the BOLT layout, small reserves), `run_probe_ryujinx.ps1`
(one Ryujinx run; the log and dump copied out). The chain in a minute, before the game.

## What is verified

- 2026-12-12, the probe in Ryujinx (Ryubing, `ryu-data\renut-ultimate`): the control NRO (`RESULT=4175401`); the plain
  BOLT pass (every function moved, `_start` kept; the same result); the instrumented NRO (2,927 counters, 31 indirect
  call sites; the same result, 4-5 times slower, `counters_1.bin` written); its `.fdata` (the loop's back edge
  1,999,999, the three indirect targets 1,572,156 + 407,463 + 20,381 = 2,000,000 calls, as the program makes them); the
  optimised NRO (BOLT: 177 functions with a profile, 87 reordered; the same result). Ryujinx times are no measure.
- 2026-12-12, Katamari, plain BOLT (no profile: all 88,795 functions moved but `_start`, 3 minutes and 7.7 GB in WSL):
  in Ryujinx it reaches the game and runs (60 fps on the title and the save screen, no errors), with the RELR fix. The
  same ELF without BOLT (the control, the BOLT layout's own NRO) runs too.
- 2026-12-12, Katamari on the console (plain build, no PGO or LTO; `RENUT_SWITCH_BOLT` layout). Instrumented in lite
  mode: 2,936 functions (the console profiles' sampled functions with their callees and callers of fan-in up to 8),
  211,145 counters, 6,035 indirect call sites. A 25-minute attract loop on the console: a dump each minute, 3,525
  indirect-call pairs, none dropped, 32-35 fps while counting. `.fdata` of 77,924 lines. `optimize -lite=1`: 3,345
  functions with a profile, CFG discontinuity 0.00 %, BOLT's own count of taken branches -74.5 %, 3.5 minutes and
  2.2 GB in WSL. The console ABBA (A = the input ELF's own NRO, B = BOLT's; four runs of 8-9 minutes, rex profile
  windows; the A runs agree with each other and the B runs too):

  | per game frame (ms of one core) | A | B | |
  |---|---|---|---|
  | main game thread (all windows) | 9.81 | 8.99 | -8.3 % |
  | second game thread XT@82225E10 | 7.39 | 6.14 | -16.9 % |
  | third game thread XT@8252F298 | 1.70 | 1.46 | -13.8 % |
  | renut render thread | 2.72 | 2.58 | -5.0 % |
  | fps, all windows | 51.3 | 52.5 | +2.4 % |
  | main game thread (demo windows) | 21.22 | 19.70 | -7.2 % |
  | fps, demo windows | 44.9 | 46.9 | +4.4 % |

  This run's list came from `nm`, so 197 of its 1,555 sampled functions were never counted ("The run", step 2), the
  renderer's `FastDrawLocked`, `FillTextures` and `CaptureDelta` among them: the render thread's figure is for a
  partial profile. (The run over PGO + LTO below counted every function.)

  The profile and the test are the same attract loop, so real play may gain less; a PGO build already lays out some
  blocks the same way, so BOLT over PGO + LTO will gain less than over a plain build.
- 2026-12-12, Katamari on the console, BOLT over PGO + LTO (the user: "BOLT the entire game on top of LTO+PGO", "I want
  all code profiled", "fix the reserve to what bolt actually uses"). A fresh PGO profile (an instrumented build's
  25-minute attract loop, `out/bolt/pgo-kat3`), PGO + LTO with the BOLT layout, every function instrumented: 83,128
  functions, 1,936,636 counters, 64,899 indirect call sites (2-3 minutes and 14.3 GB in WSL: `memory=16GB`), reserves
  166 MB and 22 MB (BOLT used 164 and 21). The first console run hung the whole console: its first dump wrote the
  15.5 MB of counters in one fwrite from the data segment and stopped 1 MB in (renut_bolt.cpp now goes 256 KB at a time
  through a heap buffer). The second: 24 dumps, 4,244 indirect-call pairs, none dropped, `.fdata` of 277,849 lines.
  `optimize -lite=1`: 16,028 functions with a profile, 4,049 with a new block layout, 25.8 MB of the code reserve;
  linked again at 27 MB and no data reserve (the LTO relink 1.5 minutes from the LTRANS cache, every function at the
  same address), the same profile. Both NROs 108 MiB (the control is the same link without BOLT). The console ABBA
  (handheld, like the plain build's; 9-minute runs, 53 windows each, the A runs within 1 % of each other, the B runs too):

  | per game frame (ms of one core) | A (PGO + LTO) | B (+ BOLT) | |
  |---|---|---|---|
  | main game thread | 5.18 | 5.16 | -0.3 % |
  | second game thread XT@82225E10 | 3.30 | 3.26 | -1.3 % |
  | third game thread XT@8252F298 | 0.75 | 0.76 | +1.4 % |
  | renut render thread | 1.10 | 1.05 | -4.6 % |
  | fps (60 fps cap) | 59.36 | 59.27 | |

  The control has GCC's own hot/cold function split off (`-fno-reorder-blocks-and-partition`, which the BOLT layout
  needs); a release PGO + LTO build keeps it, so against a release the gain may be smaller still.

  Why the render thread and not the game threads (BOLT's exact counts, `tools/switch/bolt/taken_by_origin.py`; taken
  branches in the layout GCC made):

  | | plain build (hot functions) | PGO + LTO | of what is left, loop back-edges |
  |---|---|---|---|
  | recompiled game code | 52 % taken | 13 % | 73 % |
  | renderer (Renut, plume, generated shaders) | 53 % | 8 % | 50 % |
  | prebuilt libraries (libnx, deko3d, newlib) | 48 % | 49 % | 69 % |

  GCC's PGO had already laid both out. A loop's jump back is taken whatever the order of the blocks, and most of what the
  game code had left is loops (sub_824B35D8 alone 24 % of its taken branches), so BOLT had little to move there. Half of
  the renderer's are forward jumps it can turn into fall-throughs, which fits the render thread's 4.6 %. Over the whole
  program BOLT cut taken branches 22 % here (74.5 % over the plain build) and added 0.2 % instructions.

  The prebuilt libraries (devkitPro's libdeko3d, libnx, newlib) are never in our PGO, so only BOLT lays them out; they
  are a small part of each thread (the sampled console profile of the plain build, run 8 of the g223 set; the render
  thread 1,043 samples): the main game thread 1.5 % (libnx mutexes), the second game thread 4 %, the render thread
  8.5 % (memcpy 5.1 %, hand-written assembly that PGO cannot change), the stage thread 21 % (deko3d 14.5 %). Building
  them from source with PGO would gain a fraction of those shares: not worth own copies of three libraries. deko3d, on
  the stage thread, would be the one to try, where LTO could also inline its small command functions into plume.
- 2026-12-12, PGR4 on the console (pgr4-nx's own runs: one whole St Petersburg race each, handheld at the stock clocks;
  render thread, microseconds a draw), BOLT on a build that had lost part of its PGO profile:

  | build | us a draw |
  |---|---|
  | the installed PGO + LTO, full profile | 5.16, 5.28, 5.27 |
  | the BOLT layout, no BOLT; compiled at another path, file-private functions without a profile | 8.81, 8.83 |
  | the same with BOLT (3,745 functions profiled) | 5.64, 5.67 |

  BOLT took 36 % off the half-profiled build and still ended 8 % behind the fully profiled one: it lays code out, it
  does not give back the inlining and the hot / cold choices a lost PGO profile cost. Before a BOLT build, run
  `tools/pgo_profile_check.py` on the PGO build it starts from (docs/building.md, section 4: the profile fits only
  sources at the path it was trained at). The fair comparison is the next one.
- 2026-12-13, PGR4 on the console again (pgr4-nx's own runs and numbers), everything built on one path with a full profile
  (draw.cpp: no function missing). Instrumented: 19,267 functions (the hot game functions, the copies' out-of-line callees
  and the whole renderer), 508,604 counters, one St Petersburg race. Optimised: 16,856 functions with a profile, 1,940 laid
  out again, taken branches -19.2 %. Six races in the order A C B B C A, CPU 2397 / GPU 1228.8 MHz in every one; render
  thread, microseconds a draw:

  | build | us a draw |
  |---|---|
  | A, the installed PGO + LTO | 2.82, 2.84 |
  | C, the BOLT layout, no BOLT | 2.82, 2.82 |
  | B, BOLT | 2.70, 2.66 |

  At 3,800 draws the layout costs nothing (+0.05 ms a frame, standard error 0.13) and BOLT takes 0.62 ms off it (SE 0.10,
  -5.7 %), 0.56 ms off the installed build (SE 0.13, -5.2 %). The game threads and the GPU are unchanged: Katamari's result
  again (-4.6 % on the render thread, nothing on the game's). The clocks are not those of the table above, so the two tables do not
  compare with each other.
