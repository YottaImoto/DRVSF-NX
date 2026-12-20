# Prompt: port an Xbox 360 game to the Switch

A fill-in prompt for starting a new port in a coding-agent session. Replace each placeholder below, then paste the whole
block into a new session.

It starts from this repository, the ultimate base
([renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)): katamari-nx with the universal
fixes and optimisations of the other Renut ports folded in (Beautiful Katamari is its example game). The method docs it
names are renut-nx's ([banjo-nx](https://github.com/ChanseyIsTheBest/renut-nx)'s `docs/`), which keeps the same prompt. Its web installer template is
[renut_nx_ultimate_installer](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_installer). To start from another
port instead, change the base's name and the pages of step 1 of the reading list.

| Placeholder | What it is | Example (the Pac-Man port) |
|---|---|---|
| `<GAME>` | The game's name | Pac-Man Championship Edition DX |
| `<SHORT>` | A short name for the port's folder, notes and Ryujinx data | `pacman` |
| `<TITLE_ID>` | The game's title ID | `58410A8C` |
| `<STOP_TIME>` | When the session stops | 6:00 am (AEST) |
| `<GAME_FILES>` | The game's package or files | `D:\pacman\PAC MAN CE DX\58410A8C\000D0000\<package>` |
| `<UPDATE_AND_DLC>` | Its title update and DLC packages, or "none" | `D:\pacman\PAC MAN CE DX (1)\PAC MAN CE DX\58410A8C\00000002\AllinOnePack` |
| `<WORK_DIR>` | The folder this port's files go in | `D:\pacman` |
| `<BASE_DIR>` | Your copy of renut_nx_ultimate_base | `D:\renut-ultimate\base` |
| `<INSTALLER_DIR>` | Your copy of renut_nx_ultimate_installer | `D:\renut-ultimate\installer` |
| `<RENUT_DIR>` | Your copy of renut-nx (the method docs) | `D:\Banjo kazooie port\banjo-nx` |
| `<RYU_DATA>` | The folder of Ryujinx data folders | `D:\New folder\ryu-data` |
| `<SD_FOLDER>` | The one folder on the console's SD card this port may touch | `sdmc:/switch/pacman-nx` |
| `<CONSOLE_IP>` | The console's address on your network (it runs sys-botbase and sys-ftpd-light: Appendix A) | `192.168.0.20` |
| `<RENDERDOC_DIR>` | RenderDoc 1.46, the portable 64-bit build (Appendix B) | `D:\tools\RenderDoc_1.46_64` |

```text
Port the Xbox 360 game <GAME> to PC and the Nintendo Switch with ReXGlue, starting from the ultimate base
(renut_nx_ultimate_base). Our primary objective is the Switch port; the PC port is only an intermediary step.
Work uninterrupted until <STOP_TIME> without stopping to ask me anything: make sensible decisions, write them down, and
keep going. Do the work in this main session (no subagents).

Inputs
- Game files (title ID <TITLE_ID>): <GAME_FILES>
- Title update and DLC: <UPDATE_AND_DLC>
  Extract packages (LIVE, PIRS or CON) with the base's tools/stfs_extract.py into <WORK_DIR>\game, <WORK_DIR>\update and
  <WORK_DIR>\dlc, outside the repo. Game data is never committed, uploaded or distributed.
- New port folder: <WORK_DIR>\<SHORT>-nx (create it as a new git repo from a copy of the base's files, not its history;
  commit locally as you go, with my GitHub noreply address; never push unless I ask).
- Base, read-only (do not modify it): <BASE_DIR>. Web installer template, read-only: <INSTALLER_DIR>.
- Method docs, read-only (the base was built on renut-nx and does not carry them): <RENUT_DIR>\docs
- Ryujinx data folder for this port: <RYU_DATA>\<SHORT> (make it from <RYU_DATA>\katamari's system folders, keys and
  firmware, not its sdcard).

The console and RenderDoc (<BASE_DIR>\docs\porting-a-360-game-prompt.md, appendices A and B, has the details)
- The console at <CONSOLE_IP> runs sys-botbase (TCP 6000: button presses, screenshots, the running title ID) and
  sys-ftpd-light (TCP 5000: the SD card). Drive it only through <BASE_DIR>\tools\switch_remote.py with --root
  <SD_FOLDER>: it refuses any other path on the card and has no delete command. Every console run needs my word first,
  and is arranged with the other port sessions that share the console. Before pressing A on the Home menu, read the
  selected tile's name on a screenshot; after the launch, check the running title ID; on a wrong title, stop pressing.
- RenderDoc (<RENDERDOC_DIR>) for every picture bug: capture the frame (the PC build with banjo_renderdoc_game_s, or
  Ryujinx's Vulkan back end with tools\run_ryujinx_rdc.ps1), read it with the tools\rdc_*.py scripts inside qrenderdoc
  (tools\rdc_run.ps1), and find the draw and the cause in the capture before changing code. Compare a Ryujinx capture
  with a PC capture of the same moment: the emulator translates the shaders itself.

Read first, in this order
1. <BASE_DIR>\README.md and docs\building.md (the build, the code generation, PGO), then docs\ultimate-fixes.md (one row
   per fix the base took from another port, with how it was tested) and docs\off-by-default.md (what is off and why: the
   keys that fix one game's picture and break another's, the forms that are not exact, the console's measurements).
2. <BASE_DIR>\docs\katamari-notes.md and docs\codegen-crash-fixes.md: the example port's findings and the generator's
   known crashes. docs\xdk-notes.md for the XDK.
3. <BASE_DIR>\docs\optimising-functions.md and docs\hand-and-machine-optimising-guide.md, all of both: the hot-function
   method. Their numbers are other games'; their rules and tools apply to this port. Then docs\sasrt-batch-cc2.md (the
   machine copies' register liveness, and the calling-convention traps).
4. <RENUT_DIR>\docs\porting-start-here.md: the reading order, what is current, the method rules, the build and test
   essentials of this PC.
5. <RENUT_DIR>\docs\porting-guide-renderer.md, all of it. Section 6b lists the items measured SLOWER ON THE CONSOLE:
   the base already has them off; keep them off.
6. <RENUT_DIR>\docs\enhancements-reference.md: the table at the top, then the keys this game uses.
7. <RENUT_DIR>\docs\deko3d-renderer.md, record-time-draw-path.md, codegen-enhancements.md, pgo-lto.md,
   deko3d-shader-optimisations.md, shader.md, controls-and-keyboard.md, and title-update-3.md if the game has a title
   update or DLC.
8. https://github.com/ChanseyIsTheBest/peggle2-nx/blob/main/docs/porting-a-360-game-prompt.md: the first ReXGlue port's
   order of work. It is older. Where docs differ, the ultimate base's win, then renut-nx's.
9. <RENUT_DIR>\docs\xdk-versions.md: the XDK build each of our ported games was made with.

The work, in order
1. Code generation and the PC port. Set up the project from the base's structure (CMake, the SDK, tools, the
   post-codegen passes). Take out what belongs to Katamari first: its function addresses and hooks
   (app/src/katamari_keys.cpp and the hook files), app/src/cpu/hot's lists, hand.txt and natives,
   app/indirect_promotions.txt, app/indirect_no_cache.txt, app/config/hot_edges.txt and hot_functions.txt (game-code
   batch 1's lists from Katamari's runs), out/hot_insns.json and out/hot_entries.json, pgo/ and pgo-inplace/, its
   icon, its tomls and their generator
   (tools/make_katamari_tomls.py, app/katamari_switch*.toml, dist/switch/katamari-nx) and its DLC pack list (stale
   addresses also block copies: see "Stale mentions" in optimising-functions.md). The renderer's D3D natives hold two
   of Katamari's data addresses as well, app/src/renut_engine/gpu/d3d/hooks/resource.cpp `kGameNoLargePagesVa` and
   `kHiZOwnerVa` (pgr4-nx's note with ports 575-578): move them with the hooks (found from the game's XPhysicalAlloc and its
   CreateSurface / D3DResource_Destroy), or the renderer stores the HiZ owner into a word of <GAME>'s own memory and
   reads XPhysicalAlloc's no-large-pages flag from another. Run code generation for <GAME>
   (tools/codegen.ps1, then python tools/post_codegen.py in full), and get it booting to gameplay on the PC with Renut's
   renderer (the Vulkan back end). Fix what stops it (imports, kernel calls, file system, input). Record every
   game-specific fix in docs/<SHORT>-notes.md.
   After every code generation, before the first long play: `python tools/built_ptr_scan.py` (port 191). It lists the
   code addresses the game builds in code (lis + addi/ori) that no translated function starts at; each real one is a
   callback that stops the game with "unregistered function" the first time it runs (Sonic 4's Mad Gear zone, S4ep1-nx
   0.5.1). Register each with its evidence in app/overrides.toml. An Xbox Live Arcade game that asks
   XamContentGetLicenseMask runs as its trial with the SDK's default: set license_mask = 1 in its toml (S4ep1-nx).
   Then CG-13's census, as soon as the PC build reaches gameplay: the Switch build runs all of the game's float code in
   the host's flush mode (BLUR_FPCR_ONE_MODE, on by default there: no `msr fpcr` between its VMX and scalar code, a
   large CPU saving), which turns a scalar denormal into zero where the Xenon keeps it. Run
   `tools/cg13_census.ps1 -Seconds 300 -Extra "--ssasr_renut_host50_census=true --ssasr_submit_worker=true
   --banjo_renut_snapshot_deltas_verify=true --renut_delta_layout_guard_looks=32 --audio_channel_census=true
   --banjo_diag_indirect_census=<WORK_DIR>/indirect_<scene>.txt"` with this game's input script, in gameplay and in its
   most physics- and audio-heavy scenes (a census file a scene; the PC build keeps the option off so the census can
   count: building.md section 6). 0 in every window: keep it on. Any window with a count: the script lists the sites;
   look at what each computes (a value decaying to zero is harmless; a division or normalisation of it, a guard against
   zero, an input-based replay's simulation is not), write them down in the notes, and if one matters tell me before
   building the Switch folder with -DBLUR_FPCR_ONE_MODE=OFF. Run it again after a large change to the code generation.
   The same run (banjo_diag_runtime_census, every 10 s) is the census of everything else that is not exact, so read
   its log for all of it now and write each down in docs/<SHORT>-near-exact.md; step 7 decides the switches from these
   numbers and builds only what a census build or a guard has to add.
   - The relaxed floats and the float copies' flush, "[census] ssasr non-exact": the denormal singles through float
     copies (the flush, step 7 h: 0 in every window or it stays off; ssasr-nx: 467,812 a race) and the single
     operations with an input that is not a single, with how far the relaxed result lands from the exact one (step 7
     g: one ulp or less, more, NaN or infinite where the exact one is finite; ssasr-nx: 28,140 of 129 M, all within
     one ulp). Beside it the "[census] near-exact" counters (step 7 a).
   - The delta chain's chunks: "delta layout guard ... retired" (the float constants where d3d.h's Device puts them;
     an error line instead stops the work here: step 3's device layout, fixed in d3d.h; 32 looks here, as the census
     runs about a tenth as fast: Beautiful Katamari drew some 150 draws a second, and the census's slow start means
     the input script's presses come later than in a plain run), the snapshot verify ("verify: N draws checked, 0
     differ": the chunks and constant groups each delta takes rebuild the device exactly), the
     "N18 census" (how many staged draws carry a state tag and which tags come alone: none, as in Beautiful Katamari,
     means no tag narrowing in step 7 j) and the capture pool's line (whether it still makes and deletes captures at
     64 MB). The submit worker is on for this run only, for the N18 line; the run is a census, not a speed
     measurement.
   - The calls: "[verify] r1 mirror checked after N calls ... 0 differences" and "stack forwards ... checked against the
     real load: N; 0 differences" (the forms this build has; step 7 b's BLUR_NX_R1_ASSUME and j's SSASR_CALL_RELOADS
     change the code generation and are checked again there), and the indirect call census (one line a call site):
     `python tools/indirect_promotions.py --census <every scene's file> --gen app/generated` makes this game's
     app/indirect_promotions.txt (Katamari's was taken out above; step 6), and `python tools/indirect_no_cache.py
     <file> --out app/indirect_no_cache.txt` its polymorphic sites (game-code idea 72).
   - The audio: "[audio] channels with sound" (step 5's stereo check, its first half: which of the six channels the
     game fills).
   - The threading keys (ports 401-404): the script's "Threading keys" line, from the "[census] runtime calls" and
     "[census] threading" lines (handle lookups, critical-section waits, mutant waits, PulseEvent and
     SignalObjectAndWait on an event); step 7 k turns on each whose census is fine.
   - The lines of ports 413-459 (the fast path's epoch raises, the index-list cuts, the four-slot fallback, the lock
     checks, the record heap): step 7 l reads them, with the merged loads' own check run.
   Beautiful Katamari's run of this command (2026-11-28, 300 s): CG-13 0 in 26 windows; denormal singles through
   float copies 0; 17,120 of 31.6 M single operations with an input that is not a single; the guard retired after 32
   looks (188 changed groups, all marked); the verify 0 of 1,472 draws differ; no staged draw with a state tag; FL FR C
   filled, LFE and the rears 0; the r1 mirror 0 differences in 21.5 M calls; 860,933 stack forwards, 0 differences.
   It ran at about a tenth of the plain build's speed, so time the input script's presses for that.
   Not in this run, as each changes what runs or needs its own build: the stale-read and memo censuses (step 7 d; one
   PC census build can carry both, SSASR_STALE_CENSUS=ON and SSASR_MEMO_CENSUS=ON); the guard races of step 7 c, f
   and g (the guard build; SSASR_GUARD_RELAXED_FLAGS is a guard build of its own, so its differences are the flags'
   alone); the poison race (step 7 i: dead registers get garbage); the guard on ARM (Ryujinx);
   sasrt_test_vmx_fuzz (a test program); and audio_speaker_config = 1 (step 5's second half: it changes the mix).
2. Check the calling convention before trusting the machine copies' liveness: run tools/cc_entry_census.py and
   tools/cc_exit_census.py on the generated tree. The entry census must say none; every read the exit census lists must be
   value-independent (look at each). If not, generate with SASRT_REG_LIVENESS_EXIT_ABI=0 (and HOOKS_ABI=0 for a vector
   hit) and write down why.
3. The native deko3d renderer for the Switch. The base already has Renut on plume's deko3d back end
   (app/src/renut_engine/gpu, app/thirdparty/plume, the uam shader pipeline, tools/switch_shaders.ps1 for the shader
   package, tools/deko3d_variant_cache.py for the DKSH cache; a release's from the console's own pipeline_list.bin, deko3d_variants.txt
   and log: one from an emulator race had 699 of the 906 variants PGR3's console drew in the same race; since port 794 the cache also
   takes `--raw-inputs LIST` from a list this build wrote, or the raw vertex inputs' vertex shaders compile on the console). Get it drawing this game, with NVK not linked (deko3d
   only). Nothing Katamari decided carries over untested: the game-specific decisions of porting-guide-renderer.md
   section 2 ("What your game decides") each get a census first, including where this game keeps its shaders: scan
   every data file for shader containers (flags 0x102A11xx) and dump them all into the build. Renut skips every draw
   whose shader the build lacks, so areas nobody played show invisible objects (S4ep1-nx 0.5.0 shipped 97 of the 282 in
   Sonic 4's data.cpk). Before the first Renut build, list the argument registers each hooked D3D function reads in the
   generated code and compare them with the hook's signature: an LTCG-linked Direct3D drops constant arguments (Sonic
   4's CreateDevice and Present take none; docs/xdk-notes.md). A D3D function the game calls and no hook covers runs the
   XDK's own body on Renut's device (N+'s level editor stopped in BeginIndexedVertices). Grep the codegen's log for
   "WARNING unhooked_d3d_check": the game links D3DVertexDeclaration_GetDeclaration, whose hook the base has but every port
   binds itself. Unhooked, the game reads an Xbox object Renut does not make, and the fault looks like a broken shader
   (Project Gotham Racing 3's striped car lights, in DLC cars only). After adding any hook run tools/post_codegen.py again:
   the callers' calls are direct by then and would pass it by. When the picture breaks and a
   hook is suspected, a build with RENUT_HOOK_BISECT=ON (CMake) switches single hooks off by key (renut_hooks_off,
   renut_hooks_only): halve the list. When the GPU limits the frame, look at the heaviest world pixel shaders: one that
   discards only below a constant (its material alpha) goes into renut_early_depth_shaders (docs/off-by-default.md). Check where the game reads its controller: banjo_late_input
   (on) delays the first read after each Swap and assumes it happens on the thread that swaps; Sonic 4 reads on a
   frame thread of its own, and ran at a quarter speed until it was off. The base's defaults to settle for this game:
   - SMAA is on (banjo_renut_smaa) but runs only right after the draw whose pixel shader is in
     banjo_renut_smaa_after_ps; until this game's final composite (the last full-screen draw before the HUD) is listed
     there, the 10 s line says "SMAA ... 0 frames". Find it with banjo_renut_diag_draw_log_s in gameplay, not a menu.
   - MSAA is off (msaa_level 1). The game's own count is a decision for me (it changes the picture).
   - The keys of off-by-default.md section 1 fix one game's picture: turn one on in this game's toml only after its
     own A/B shows the same fault.
   - The device layout: d3d.h's Device is Beautiful Katamari's XDK's, and every delta path copies the float constants
     from where it puts them (m_Constants +0x480, the vertex shader's at +0x780, the pixel shader's at +0x1780). Check
     this game's XDK against it (its D3D functions' stores: m_Constants, the fetch constants, the private state)
     before trusting the delta paths, and fix it in d3d.h, the one place every path reads, never path by path (a Gears
     of War port's constants lay elsewhere: a grey picture with every verify passing). The layout guard's line says
     which: "delta layout guard ... retired" is right; its error line means the constants are elsewhere
     (renut_delta_layout_guard, 0 once the layout is known right).
4. Test in Ryujinx. Build the NRO and run it with tools/run_ryujinx.ps1 and this port's own data folder, to the title
   screen and an attract loop or first gameplay, with captures every 15 s and the verify keys on. Fix every visual
   difference against the PC build, each found in a RenderDoc capture first (Appendix B). A new shader package means the
   device compiles its variants on the first run: make the DKSH cache again before judging hitches.
   On the console, when I say: the run order of Appendix A (upload with switch_remote.py put, the launch checked by its
   tile's name and its title ID, the game's input_script for the presses, screenshots with shot, the logs fetched with
   get, my own setup put back after).
5. The enhancements. The base has renut-nx's and the other ports' CPU, GPU and shader enhancements on by default except
   those off-by-default.md lists; each still gets checked on this game (its key and in-run A/B target, in the emulator
   with the verify keys: 0 differences). The section 4 trials (vivapinata_shader_noearly's A/B 151 and the like) are per
   game: measure them on the console before turning one on. The ones that change the picture become configs for me.
   Audio (blur-nx's stereo check, port 135): the 10 s "[audio] channels with sound" line of step 1's census run shows
   which of the six channels the game fills (audio_channel_census = true). Again with audio_speaker_config = 1
   (analog stereo): if the centre, LFE and rear channels drop to 0, the game mixes stereo itself when told, which
   saves its mixer work (blur-nx: ~+8 % fps from its mixer doing 2 channels, not 6); measure it on the console and
   match the old loudness with audio_stereo_frame_gain (compare audio_dump_s dumps, folded). A game that ignores it
   needs patching per game (blur-nx's tools/stereo_mix.py), worth it only when audio is near the top of the CPU
   table. audio_switch_pump_pairs (off) trades +5.3 ms of latency for CPU: my choice.
   Four keys are decided from this port's own log (blur-nx, 2026-11-18 and 11-20; port 177 and the base's
   render-thread-turn-offs.md, which has each one's cost and what the ports found), in gameplay windows only (not
   menus or loads), with no A/B: a 0 is enough. The base's defaults stay; set them in the port's own toml:
   - `ultimate_renut_replay_inherit_same` (true): the line "[renut] replays with the inherited words as recorded
     (ultimate_renut_replay_inherit_same): N of M". N is 0: false.
   - `sasrt_gpu_skip_inert_draws` (true): the line "[sasrt gpu] GPU round ..., in the last 10 s: ...
     sasrt_gpu_skip_inert_draws N". N is 0 in every gameplay window: false.
   - `banjo_renut_tags_check` (32): the line "[renut] recording from marks (banjo_renut_tags): ..., N whole checks,
     M chunks changed without a mark". M is 0 over whole gameplay sessions: 256.
   - `banjo_renut_stream_redeem` (true): the line "[renut] banjo_renut_stream_redeem: N dynamic streams quiet for 60
     conversions made cacheable again", printed only when a stream is. No such line over whole gameplay sessions:
     false.
   In the player's toml `switch_perf_count_calls` (true) is false: it feeds only the 10 s report's libnx line.
6. Hot functions, by the base's optimising-functions.md. Its two tracks replace any fixed top-5 or top-100 target.
   - Machine-optimise as many functions as possible, at every opportunity: every function any session samples (Ryujinx
     and the PC's profiler now, the console when I send a log), with tools/localize_native.py and
     tools/switch_hot_bulk.py --merge, then further eligible functions in batches, watching NRO size, free heap and build
     time. Profile in Ryujinx as well as on the PC, because we are optimising for ARM.
   - Take every hand-written native the library already has for this game, before writing any of your own. natives/ holds
     the natives of every port so far, by game, XDK build and function, and the aim is to use as many of them as
     possible: each one is a hot function already solved. Run
     `python tools/natives_find.py out/renut_image.bin --xdk <build> --csv out/natives_found.csv`: it lists every
     library native whose original function is in this game's code, with its address here (ports that had none of their
     own found 7 to 14). Then:
     - Put in every match marked "found", and every "check by hand" one whose instructions do match.
     - Go on to the functions it lists as "not matched, nearest": the C runtime, Direct3D and XAudio2 code every game
       links. Find each in this game, compare the instructions with the nearest build's, and adapt its native.
     - Look through the same engine's and the same developer's other games in natives.csv for functions this game shares.
     They need no console profile first (their evidence is in natives.csv), but each goes in the way natives/README.md
     says and is verified as below: the guard, and 0 differences with counts showing it ran. One that fails a check or
     that a console A/B shows to be slower comes out, and the notes say why. Report how many the library offered, how
     many went in and why each of the others did not. (The user, 2026-12-12.)
   - Write a new one only from console profile data, past the guide's gate, with the evidence recorded in hand.txt. A PC
     or Ryujinx profile never qualifies, however clear it looks, so expect no new natives, beyond the library's, until I
     send a console profile.
   - Short of the target frame rate on the console: when a console test shows the game below its target frame rate,
     new hand-written natives are no longer optional. Write them, from that console profile and past the guide's gate, for
     the hot functions of the game thread that limits the frame, until at least 10 % of that thread's CPU time on the
     console is in native functions: `python tools/profile_by_thread.py PROFILE ELF`, that thread's samples in the
     hand-written natives (hand.txt's functions, the library's included) against all of its samples. Each one verified as below and kept only
     after a console A/B; measure the share again from a new console profile after each batch. (The user, 2026-12-11.)
   Verify each against the generated code before it is on (tools/run_pc_verify.ps1: 0 differences, with the counts showing
   it was reached; a guard build with banjo_hot_poison_dead on shows a wrong liveness claim the guard cannot see).
   - The fourth core, when the port has it and a second heavy game thread limits the frame: `switch_thread_cores =
     "<its name>=0xF@3"` (every core, the fourth preferred), never that core alone, and `switch_overlay_own_thread = true` beside it
     (docs/xdk-notes.md, XDK 2.0.2135; port 758, off by default: 25.0 -> 27.7 fps in NFSMW). Console A/B, two runs of each.
   - This game's memory predictor. Read docs/memory-predictor.md and do its "Making a game's rules", "Fitting it to a
     game's patterns" and "Checking on the console", step by step; the commands are there. Game code waits for memory
     for a good part of its time on the Switch (the main thread of Katamari 43 %, of PGR4 26 %: the most there is to win),
     and the predictor asks for the data before the game does: Katamari's main thread -28 % with batch 3, most of it from
     this. Each game needs its own rules, found on the PC by a search, and the predictor itself fitted to its code:
     - First delete app/src/cpu/hot/prefetch_ahead.txt and silent_stores.txt: the base's are addresses in Beautiful Katamari's code.
     - Once the game plays on the PC: record three busy places with a -DRENUT_MISS_CENSUS=ON build, look at the share
       each thread waits (`python tools/miss_left.py` without --rules), run the search on them, then post_codegen and the Switch
       build. The first search takes about an hour, nearly all of it the machine's.
     - The trail (port 779) needs no pattern at all: the game's threads write down where they are, and a helper thread on a free core
       fetches what came next the last time round (Katamari's main thread 7 to 9 % faster with ports 774 to 791; this one's first form alone 4.9 %). Give it this game's loads: with
       the recordings `python tools/trail_tune.py` (the guide's step 8; never with --fans: slower on the console), or at once from the recorder's live list with --census, before any
       search. In the console log "[trail]" names the threads it follows and how many visits came as the last time: under half, or a
       helper that finds no free core, and it gives little. Measure with `memory_trail = false` against it in one build: the model has been wrong
       about a whole list (port 790), so no list goes into a release that the console has not timed. PGR3 learnt its main thread's order
       100 % and its main thread still took 2.4 % more CPU a frame with the trail (pgr3-nx, 2026-12-15). Since port 793 the helper times its
       own asks on the console every five minutes and stops for a thread they do not make faster: the log's "[trail] judged" lines say what it
       found for each thread. They are a hint for the list, not its timing: a list whose threads are all judged off costs the trail's loads
       for nothing (0.27 ms of PGR3's 21 a frame); take its loads out.
       And look at the profile's line "look-aheads' reads ... could not be made": a function it names by the hundred has a rule that follows
       garbage. Take that rule out: the Switch steps over it at a price, Ryujinx ends the game with "Invalid memory access" (port 791).
     - Look at the pictures of every emulator run before it counts as a test: Katamari's sat in the save menu for a day, and a crash 150 s into
       the first demo went unseen (port 791). Let an attract loop play by itself, without scripted presses, if the game has one.
     - Where a thread's time goes (port 795, pgr3-nx's tools): `python tools/profile_run_breakdown.py RUN ELF OUT.md` (CPU by core, thread, kind of
       code and function), `tools/profile_insmix.py` (the kinds of instruction a thread's samples land on in the recompiled code) and
       `tools/profile_load_chains.py` (where each sampled load's address came from: a chain of loads, a context or stack reload); `--syms`
       with the build's nm list for a stripped ELF. Katamari's main thread: 57 % of its recompiled samples on loads, 9 % on prefetches.
     - What the prefetches cost: a console profile of a busy place with the stack sampler on, then `python tools/prefetch_price.py` (port 786). Over
       some 2 % of a thread at prefetches, look at the rules of the functions it names, and time a build without them. A hint, no verdict: in
       Katamari the rules it blamed were worth 10 % of the main thread (port 790). Rules searched with a base between ports 786 and 789
       (the model then charged too much for a prefetch): search them again.
     - The draw runs (port 782): in the console log's 10 s line "ring draw runs (A/B 530)" must count the race's or the level's draws. "0 runs of
       0 draws" there means the game draws from a thread the base does not follow: find out why before any other render-thread work. The same
       report's "conversions handed to the ring cleaner" (port 780) must not be 0 in a game with dynamic vertices; if core 2 is the game's
       busiest, measure A/B 413 and 421 before shipping them on.
     - Then edit the predictor to fit this game: the search alone is not enough (the user, 2026-12-13). Its kinds of rule were made for
       Katamari's code patterns, and this game walks its data its own way. `python tools/miss_left.py` lists what the limiting thread
       still waits for and the pattern behind each wait. Read those functions, change or add kinds of rule that match them
       (tools/prefetch_ahead.py, miss_replay.cpp and prefetch_tune.py, each with its test), search again, and repeat until as many
       waits as possible are gone: the guide's "Fitting it to a game's patterns" has the table of patterns, the steps and when to stop.
     - Keep the rules, and each new kind, only if a console A/B, two runs of each build, shows the limiting thread's CPU time over the
       whole scene falling by more than two runs of one build differ. A kind that works goes to the base with its test.
   - Game-code batch 1's per-game data (docs/game-code-ideas.md; its ideas are on in the base and read these
     files, each optional: without one its ideas change nothing). Make each from this game's own runs:
     - The counted run: a PC run of the scenes this port measures with `--banjo_hot_count=true`, then
       `python tools/hot_insns.py` (out/hot_insns.json and out/hot_entries.json: ideas 113 and 117) before the next
       post_codegen, and again after every change to the copies (the counts belong to the copies' block maps).
     - The indirect calls, refilled: a census (step 1's --banjo_diag_indirect_census) of the build that
       already has the promotions sees only their misses, so merge, never replace:
       `python tools/indirect_promotions.py --census <file> --gen app/generated --min-single 90 --merge
       app/indirect_promotions.txt --out app/indirect_promotions.txt` (ideas 74, 112, 128: every old promotion
       stays), and `python tools/indirect_no_cache.py <file> --out app/indirect_no_cache.txt` (idea 72: the
       polymorphic sites without the one-entry cache).
     - From a console PGO run (the .gcda files in pgo-inplace/, step 9's instrumented build):
       `python tools/pgo_hot_edges.py pgo-inplace --out app/config/hot_edges.txt` (idea 71: the busy leaves copied
       into their callers), `python tools/hot_layout.py --make-list-pgo pgo-inplace --out
       app/config/hot_functions.txt` (idea 67: the generated functions the run entered, together), and
       `python tools/switch_hot_bulk.py --pgo pgo-inplace --write app/src/cpu/hot/localized_bulk.txt --merge`
       (ideas 23-25, 121, 139: callers of copies, busy functions still without one). post_codegen reads
       pgo-inplace/ itself (idea 25's cold copies, idea 95's closure order). Each of these changes the generated
       code, so the training run a release ships with comes after them (step 9).
     - After each: the PC verify and poison runs, tools/tests/localize_inlined_cap_test.py, and the Switch build's
       time (minutes; hours mean members inlined inside members multiplied: game-code-ideas.md's "Bugs").
       Batch 1's four measured-slower parts stay off (ideas 70, 98, 127, 142: docs/off-by-default.md section 18)
       unless this game's own console A/B says otherwise.
   - What game-code batches 4 and 6 take for granted about every game, looked at once in this one (both are tests, not for play):
     - A PC build with CMake RENUT_LATE_FORMS_CHECK=ON, through the scenes of step 1's census: grep its log for "[late forms]".
       One kind of line is wanted, every 30 seconds: "[late forms] compared so far: ...; 0 differences", with both counts above
       zero (a check that compared nothing is silent too: port 789). Every other line names the switch to turn OFF in this port's
       app/CMakeLists.txt, after a look at why:
       RENUT_STACK_RANGE (a guest stack outside its range or not aligned to 16), RENUT_CARD_BIT_TEST (a store into the device
       registers' window), RENUT_STACK_VECTORS (a vector's stack slot that is not where the stack pointer says,
       or a float or word taken from a vector that is not the one in the stack: that one is a bug of the step, report it).
       Again after every regeneration of the code.
     - After every Switch build: `python tools/fixed_ctx_check.py app/out/switch/renut` (the guest registers' fixed place, x27:
       sdk/include/rex/ppc/fixed_ctx.h) has to say 0 and 0. Once, and again when hooks were added: a Switch build with
       RENUT_FIXED_CTX_CHECK=ON played through the menus and some gameplay (Ryujinx will do). It stops with a "[fixed ctx]"
       line where host code entered the game without setting x27: a call through a PPCFunc pointer of this port's own, which has to be
       rex::ppc::CallGuest(function, ctx, base). Calls by name need nothing.
       A port whose executable holds a second program that was built without this: --leave-out with its address range.
       "reference is ambiguous" in a Switch build: a game function is declared both in an unnamed namespace (REX_IMPORT) and at
       file scope (a hook). Its name is an object now, no longer one extern "C" function: move the REX_IMPORT out to file scope.
     - The poison run (a PC build, banjo_hot_poison_dead = true, banjo_hot_guard_calls = 0, banjo_hot_guard_period = 1048576; the
       demos or a level, 7 minutes) covers idea 271 too: an argument register that the last call destroyed is not handed to the next
       call through a pointer. If the game breaks there and not with RENUT_LIVENESS_LEFTOVERS=0 in the environment of
       tools/post_codegen.py, keep that for this port and say which function it was.
   - Sound that loops: the decoder's work goes up with the sounds that play (Project Gotham Racing 3, eight cars: 110,000 contexts in
     10 s, 0.9 of a core). Look at the "[xma] split" line in the port's heaviest scene. Katamari's toml has
     banjo_xma_frame_cache = false: take that line out of this port's (the base's default is on), and give it room with
     banjo_xma_frame_cache_mb (128 there, 56 used) if the "XMA frame cache" line answers less than nine in ten.
7. The not-exact switches, each only after its census on this game's own race (docs/off-by-default.md sections 4, 7 and
   13; rebasing-a-port-prompt.md step 6 has the method in full). Every one is off in the base. The PC build counts what
   each would change while it runs the exact forms (banjo_diag_runtime_census = true: the "[census]" lines every 10 s),
   so each census is a PC run of the scenes this port measures (input_script), in gameplay, not menus. For each: the
   counts per window, the sites when there are any, a verdict, and a row in docs/<SHORT>-near-exact.md. A switch stays
   off wherever its census is not clean, and one that can change the picture is my decision. Then build with the cleared
   ones on: PC verify (0 differences), Ryujinx to gameplay (the same picture), and the console A/B on my word.
   ssasr-nx's results (Sonic & SEGA All-Stars Racing, 2026-11-26/27) are given as examples; this game's own decide.
   a. BLUR_NEAR_EXACT (CMake, port 140): the "[census] near-exact" counters. #1 signalling NaNs at float copy stores,
      #2 NaNs into float-to-integer conversions, #17 divisions by zero and INT_MIN / -1, #5 integer compares copying
      XER[SO]: 0 in every window clears that one (ssasr-nx: all four 0, on). #41 float compares with a NaN and #42 vector
      max/min lanes that differ: any count keeps it off (ssasr-nx: 39,206, and 19,568 of 203 M lanes: off).
      BLUR_NX_ONLY / BLUR_NX_SKIP build exactly the cleared set.
   b. BLUR_NX_R1_ASSUME=1 (post-codegen environment): every function taken as keeping r1 (ssasr-nx: 20,157 of 20,490,
      against 8,264 proven). The r1 mirror check of the guard build: 0 differences (ssasr-nx: 391.6 M calls).
   c. BLUR_LOCALIZE_ABI_TRUST=1 (post-codegen environment, port 150): the non-volatile reloads after the copies' real
      calls left out. Only a callee that breaks the PowerPC ABI (hand-written assembly, setjmp / longjmp) makes it
      wrong: look for those, then the PC guard race (banjo_cpu_verify, a dense guard): any non-volatile register
      difference fails it (ssasr-nx: 630-658 reloads left out, no ABI difference).
   d. The stack-frame elisions (CMake BANJO_GEN_LR_MOVES_ELIDE, BANJO_GEN_NV_SAVES_ELIDE, BANJO_GEN_BACK_CHAIN_ELIDE,
      SASRT_HOT_LR_ELIDE): a PC build with CMake SSASR_STALE_CENSUS=ON (tools/ssasr_stale_census.py). The elided
      stores write 0xDEADBEEF and every 4- and 8-byte guest load counts reads of it; the "[census] ssasr stale" lines and
      RexStaleHit list the readers by their return address (exit-block restores are left out). Every reader must be a
      dead restore or the guard's own compare: classify all of them, not only the top 40 ssasr-nx did. A reader that
      uses the value (a game's stack walk through the back chain, a read of the link register) is a real bug: that
      elision stays off. Last, a lockstep frame capture with and without: sa2-nx's non-volatile saves elision tinted its
      characters while every self-check passed.
   e. Loose loop barriers (CMake SSASR_NON_EXACT: REX_SSASR_LOOSE_BARRIERS, tools/ssasr_loose_barriers.py): run
      tools/find_self_loops.py on the Switch ELF and on one built with every barrier kept. A new branch to itself in a
      recompiled function is a poll GCC turned into an endless spin once its barrier was gone: a console hang. Put each
      such function in app/config/loose_barriers_keep.txt and build again until there are none (ssasr-nx had ten). The
      barrier is a compiler barrier only, so the CPU's memory ordering does not change; an ordering census, if one is
      ever needed, belongs to the guest fences' translation (sync, lwsync, lwarx / stwcx.), not to these barriers.
   f. NaN signs and loose stack forwarding (the same switch: REX_SSASR_NAN_SIGN_FREE, REX_SSASR_FWD_LOOSE): the guard
      race on the PC and the guard on ARM (tools/build_switch_guard.bat, in Ryujinx): x86 and ARM give a NaN its sign
      differently, and ssasr-nx took two natives off for NaN signs only the ARM guard showed. The base's own guard
      already shows a few such differences in vector code (Katamari: three, NaN inputs through vmaddfp / vnmsubfp): a
      difference that is a NaN's sign alone is that class; anything else is a real fault.
   g. Relaxed floats (CMake SSASR_RELAXED_FLOATS: contraction, reciprocals, single operations in float, one Newton step
      on the VMX estimates). It can change the picture: my decision, after these. Its count is step 1's census run
      ("[census] ssasr non-exact": single operations whose inputs are not singles, at most one ulp apart; ssasr-nx:
      28,140 of 129 M); what it adds here: CMake SSASR_GUARD_RELAXED_FLAGS=ON (the flags on the copies only, the
      guard against the exact originals; ssasr-nx: 72 differences in 67 copies, all a zero's sign) and
      sasrt_test_vmx_fuzz (vrsqrtefp within 196 ulp, vrefp within 129).
   h. The denormal flush of the float copies (REX_SSASR_PURE_FLUSH): only where its census (REX_NX_CENSUS 40, step 1's
      run: "denormal singles through float copies") is 0 in every window. Those copies move any 4 bytes, and a small
      integer is a denormal single (ssasr-nx: 467,812 a race: off).
   i. LiveOut trimming (exact by construction, but the liveness model has holes): the poison race (banjo_hot_poison_dead
      = true, banjo_hot_guard_calls = 0, banjo_hot_guard_period = 1048576), where registers dead after a return get
      garbage. The picture right to the end, with only known artefacts (ssasr-nx: sub_82507AE0's r11, the __savevmx
      helper's model).
   j. The exact options that still need this game's check: SSASR_CALL_RELOADS=1 (post-codegen; the reloads after calls
      forwarded by the whole-program write summaries, checked with REX_STACK_FWD_VERIFY in the hooked builds); the
      submit worker (ssasr_submit_worker: banjo_renut_snapshot_deltas_verify, 0 of the draws differ; it costs the
      render thread about 0.9 ms, so only where the game thread is the limit; ssasr-nx's console: -0.9 ms a frame at
      1,200 draws, its one win of the three); the setter log (ssasr_setter_log: the same check; ssasr-nx's console
      +1.2 ms a frame, as logging every setter write costs the game thread more than the rebuilt chunks save, so only
      with this game's own console A/B showing a gain); ssasr_draw_runs (Beautiful Katamari's PC renderer presented no
      frame with it: test it before anything else; ssasr-nx's console: +0.1 ms, nothing); ssasr_tags_narrow with the
      game's own ssasr_tags_narrow_map: first the "N18 census" line (step 1's census run); if no staged draw carries
      a state tag (Beautiful Katamari: 0 of about 134,000 every 10 s) there is
      nothing to narrow, so stop there. Otherwise it names the state tags that come alone; every store in the game's
      code that sets one gives its ranges; the D3D library's processors that set tags from run-time masks get a
      mid-asm hook calling native::MarkStateTagsWide; then the guard race with banjo_renut_tags_check = 1: no
      "changed without a mark" (ssasr-nx: 22 chunks a tagged draw down to 13.6, and no console gain). And two on by
      default, each with a line to check: ssasr_code_blocks_data (the data and bss on 2 MB blocks, "[code blocks] ...
      and data"; its size again in heap, so false in the player's toml for a game short of heap; ssasr-nx's console TLB
      test found no cost, -0.2 ns a scattered access) and ssasr_capture_pool_mb (64; its census line, with
      ssasr_renut_host50_census, shows the pool's churn).
      Less work on the PC is not a console gain: ssasr-nx's exact host changes (port 385: the capture pool's rounded
      growth, relaxed hook counters, SsFilter's lookup) with N18 measured 30.6 against 30.5 ms over four console races
      each, nothing. Keep them for exactness and consistency; spend the effort on what the console's profile samples.
   k. The threading keys (ports 400-404): off in the base; TURN EACH ON FOR THIS GAME WHEN ITS CENSUS IS FINE. Step 1's
      census run sums up what each acts on (the script's "Threading keys" line, from the "[census] runtime calls" and
      "[census] threading" lines). Fine means both: the game uses it (the numbers below), and a check run with it on is
      clean (the census scenes on the PC, then in Ryujinx: 0 errors, no guest thread stuck in a wait, the same
      picture). Then it goes on in this game's toml, and stays on; the console A/B afterwards only confirms it is not
      slower there (off again only if it is, with the numbers in the report). Write each key's numbers and verdict in
      the table.
      - kernel_handle_lookup_striped (port 401): handle lookups about 10,000 a second or more, or any that found the
        lock taken.
      - kernel_critsec_direct_futex (port 402; the Switch only): critical-section waits about 100 a second or more.
      - thread_mutant_acquire_fast (port 403): mutant waits about 1,000 a second or more (Tekken 6's console: 0.7 ->
        0.09 ms a frame).
      - thread_event_pulse_exact (port 404): PulseEvent and SignalObjectAndWait on an event both above 0 (condition
        variables built on events, as in Tekken 6). Here it is a fix, not only speed: the base's own wait on the Switch
        can lose such a wake (tools/tests/pulse_event_test.cpp parks both threads of its ping-pong), and nothing proves
        a game safe from it (a Set landing between a SignalObjectAndWait's signal and its wait leaves no count), so the
        two census calls are enough to turn it on. A Ryujinx run of the census scenes with it off shows, per window, in
        the profiler's "system per second" line, "event releases taken by a thread that began waiting after them":
        above 0 with those calls, it confirms the case. Above 0 without them (Beautiful Katamari: 8-30 in 3 of 13
        windows) is the base handing a Set to a later waiter, usually the higher-priority one Horizon wakes first:
        harmless for a job queue, so it stays off unless a guest thread is seen stuck in a wait. With more than one
        thread blocked a release wakes them all: the console A/B checks that costs nothing. Measured both ways
        (2026-12-08): Kane & Lynch, which pulses, gained (its pulse 16.3 % -> 1.1 % of its main thread); Beautiful
        Katamari, which does not, lost in Ryujinx (its 3D save screen 49-55 fps on against 60 off: its threads
        waited more, its CPU lower). So no pulses in the census: leave it off.
      - CMake REX_THREADING_HORIZON_WAITS (port 400, sleeping-dogs-nx's whole threading file; a build option): no
        census line of its own. On when the profile shows the game's threads in waits (WaitMultiple, alertable sleeps)
        and a Ryujinx run of the build with it is clean; the console ABBA of the two builds confirms.
      A key whose numbers are below these has nothing to act on and changes nothing: leave it off. Beautiful Katamari's
      census (2026-11-30, 200 s): handle lookups 28,667 a second (43 found the lock taken) and critical-section waits
      433, so its census is fine for kernel_handle_lookup_striped and kernel_critsec_direct_futex (their check runs
      clean: the PC and Ryujinx runs of ports 401-402); mutant waits 0, PulseEvent and SignalObjectAndWait on an event
      0, so the other two stay off.
   l. The checks of ports 413-459 (2026-11-30). Write each line's numbers and verdict in the table.
      - The merged vector loads (port 438; ON in the base, app/CMakeLists.txt's set(THEFT4_HOT_MERGED_LOADS ON): an
        lvlx / lvrx / vor triple of the machine copies as one 16-byte load). The code generation's line says how many
        this game's copies have ("localize_native: merged vector loads ...: N triples in M copies"). Check them on this
        game's own code: configure the PC build with -DRENUT_HOT_MERGED_LOADS_VERIFY=ON, then a PLAIN run (run_pc.ps1,
        not run_pc_verify.ps1: the guard runs the copies' logged forms, which have none) of the census scenes with
        --banjo_hot_merged_loads_verify=true: "[hot] merged loads (banjo_hot_merged_loads_verify): N checked, 0 differ".
        0 differ: keep them, and configure the option OFF again (it adds a call to every merged load). Any difference:
        THEFT4_HOT_MERGED_LOADS OFF (or THEFT4_LOCALIZE_MERGED_LOADS=0 for one generation), generate again, and the
        first DIFFERENCE lines in the report. Beautiful Katamari: 339 triples in 82 copies, 29,360,128 checked, 0 differ.
      - The guard's prefix re-run (port 439): the "[hot] native copies" summary of the verify run says "N not in 3
        passes in a row, M more not when made again". M are races (another thread's store between the guard's two
        runs). N are copies whose stores before a stop differ every time: look at each (the guard's first lines name
        them) before trusting that copy. Beautiful Katamari: N 2,983, M 31,143, differences 0.
      - From step 1's census run (each line logged at a power of two, so a count that grows fast shows):
        - "[renut] renut_color_info_epoch: N surface epoch raises" (port 449): the game binds a target again with
          another format or exponent bias. Each raise drops every surface's kept answers on the fast path, so thousands
          a second cost the render thread: write it in the report with the scene.
        - "[renut] ssasr_oob_triangles: ... kept whole, ... from the memo" (ports 394, 448; the key off by default since
          port 600, so only with it on): "kept whole" above 0 means index lists with a triangle in range after one that
          reads past the vertex buffer: drawn whole, as before; look at one in the draw log (it is not the particle
          batch the cut was made for).
        - "[renut] renut_fetch_spec_hi_fallback: N lookups took the four-slot pipeline" (port 445): in Ryujinx or on the
          console with the DKSH cache, any count means the cache lacks the variants for draws with more than four
          vertex fetches (port 419's nine slots): make the DKSH cache again (tools/deko3d_variant_cache.py reads the
          pipeline list's version 8 or 9; port 461 made it 9 and added constants, so a base sync past port 461 means
          the shader package and the DKSH cache made again; `--census-halves` adds the off halves of A/B 306-315 for a
          console A/B of them), then the count is 0.
        - "[renut] texture checks after a CPU lock: N with the bytes as at the last one, M changed or first" (ports 407,
          447): a game that locks textures it does not change shows N; nothing to decide.
        - "Record heap: N MiB (the 64 MiB could not be reserved)" (port 441): the game's guest physical memory is short.
          renut_record_heap_mb, renut_ring_sink_mb and renut_vertices_scratch_mb (64, 4, 4) can be smaller in its
          toml (Theft4-NX: 1 each), each after a run that shows what the game needs.
        - On the PC, "kernel_spinlock_raw_direct: a spin-lock export reached with r13 ..." (port 422): a spin lock
          taken with a context that is not the calling thread's own; look at the caller. None expected.
      - Only for a game that turns sasrt_renut_depth_restore on: renut_restore_stencil (port 442, off) restores the
        stencil with the depth from the EDRAM words, as the Xbox 360 holds them. On when the game's draws test that
        stencil after a restore (the draw log's "sref" words of the draws after it; Theft4-NX's GTA IV lighting), by
        the pictures with it on and off; it costs eight full-screen passes a restore ("[renut] EDRAM depth restores:
        N, M with the stencil"; ~12.8 ms a restore on Theft4-NX's console). My decision, with the numbers.
      - Only for a game that runs banjo_system_core 0 (a thread layout of its own): the command stage's start line
        reads "thread on no core" and the stage never runs. renut_stage_core3_fallback (port 440, off) puts it on core 3
        beside the game's threads there: a placement change, so only by a console A/B.
   m. The checks of ports 591-610 (2026-12-08; Theft4-NX's, BigTheftNX-4's and kanelynch-nx's measurements). Write each line's
      numbers and verdict in the table.
      - "[renut] ssasr_renut_host50 #2: device chunk +N (0xN) changed with no mark ...: the marked compare is off for the
        rest of the run" (port 594): from then on the game thread compares the whole device at every draw (Theft4-NX:
        8.9 % of GTA IV's render thread). List the named offsets in ssasr_renut_host50_always_compare (GTA IV:
        "0x3100,0x3140,0x3180") and run again until no such line comes; ssasr_renut_host50_learn_chunks (off) learns
        them in the run instead, each a few deltas late once. My decision, with the lines.
      - ssasr_oob_triangles is OFF in the base since port 600 (its test costs two guest-memory cache misses an indexed
        draw: Theft4-NX's profile put its two loads as the hottest instructions of DrawStateLocked, ~3.3 % of the
        render thread, with 0 cuts in GTA IV). A game with big flat coloured triangles that come and go (an index list
        that reads past its vertex buffer: ssasr-nx's particle batch) turns it on in its toml, and its run shows
        "[renut] ssasr_oob_triangles: N draws cut".
      - With dynamic resolution on: sasrt_gpu_one_x makes a second variant of every pipeline at the range's 720 lines
        (Theft4-NX: ~250 shader compiles in play, a generic variant at each crossing of 720). Either the DKSH cache made
        with both (tools/deko3d_variant_cache.py's resolution copies) or sasrt_gpu_one_x = false in the toml. And when
        the height never steps down while the GPU is over its budget, look at the game thread's waits: a game whose own
        thread waits on its workers takes renut_dynamic_cpu_side = 1 (port 593; Theft4-NX: 540 lines, the frame 9.6 %
        shorter).
      - A thread layout of the game's own: Horizon's file-system services share core 3. BigTheftNX-4 measured an SD read
        at 4-7 ms with its audio mixer (50-65 % of a core) on core 3 and 0.96 ms with the mixer on cores 0-2 (pop-in,
        not fps). A streaming game keeps its heaviest threads off core 3, by a console A/B.
      - "[readonly] MmSetAddressProtect: ..." warnings (port 604; the first 48 read-only requests) and, on the console,
        switch_read_fault_census = true (rex_profile.log: the guest pages read through the fault handler most often and
        the code reading them): a game that marks loaded data read-only pays a fault for every read of it on the Switch
        (Kane & Lynch: ~95,000 a second in its audio). guest_readonly_as_readwrite (off) keeps those pages writable;
        on, by a console run that shows the reads gone and nothing else changed. My decision, with the numbers.
      - "[renut] marked compare: the device's own vertex declaration (SetFVF's) is in use" (port 601): the game uses the
        XDK's SetFVF; its chunks are compared at every draw from then on, as designed (no line: it does not).
      - DXC errors naming COLOR2-7 / BINORMAL1 vertex inputs ("partial explicit stage input location assignment";
        XenosRecomp now prints "renut_vertex_input_without_location: COLOR3") or COLOR2-4 interpolators: the port
        switches RENUT_VERTEX_INPUTS_COLORS and RENUT_INTERPOLATOR_COLOR2_4 (port 609, off), then the package and the
        DKSH cache made again.
      - A stall dump of the watchdog (banjo_stall_watch_seconds) now names a waited critical section's owner (port 592):
        "a critical section: lock count, recursion, owner KTHREAD 0x... (name)". Theft4-NX's 1-8 s freezes were a
        compile's priority lent by a thread that draws nothing (port 591 fixes that one).
   n. The census of the features that cost every draw and act on few games (port 611; pgr4-nx's finding, 2026-12-08:
      in ~140 of its console logs, menus, loads, races, the DLC and my own runs, neither acted, and off they gave back
      ~1.4 % and ~0.4 % of its render thread). Every log says, every 10 s, what each did since the start: "[census]
      acted since the start (tools/acted_census.py): renut_edram_stencil N (M skipped, K depth-only stencil draws);
      sasrt_gpu_skip_cull_both N (P cull-both pipelines)", or "KEY off (why)" when it was not live in that run. Once
      the game's runs cover every scene in Ryujinx and on the console (the menus, loads, each mode and its options,
      split screen, the DLC, the movies), run `python tools\acted_census.py <every folder of this game's
      logs>` and write its lines in the table:
      - NEVER ACTED: false in this game's toml (above its first table), with the log count in a comment.
        - sasrt_gpu_skip_cull_both (port 82: a draw that culls both faces left out): off changes no pixel, as the draw
          culls every face either way. banjo_renut_cull_both, which culls them as the 360 does, stays on.
        - renut_edram_stencil (port 550: a depth target's stencil taken from the colour over the same EDRAM, FF
          XIII-2's brightness histogram): the deko3d back end's only, so PC logs say "off (not deko3d)" and only
          Ryujinx and console logs count. Off changes the picture of a scene that needs it (FF XIII-2's washed out
          white over a few seconds of play), so a scene no log covers is the risk: name the scenes in the report. "the
          case came up N times and did not fit its rule": off changes nothing in those logs, but tell me (this game
          may need the rule widened).
      - ACTED, even in one log: keep it on.
      - NO EVIDENCE: not live in any log (only PC logs, or the key off): run its scenes in Ryujinx or on the console
        first.
      Logs from before port 611 count too: the cull-both total is in the old "[renut] untested GPU rows" line, and the
      EDRAM stencil printed "[estencil]" lines only when it acted, so a deko3d log without one is taken as 0 with its
      key assumed on. Run it again after the DLC, a new mode, or a base sync that adds a key to the line. Beautiful
      Katamari (160 PC and Ryujinx logs, 63 of them deko3d, 2026-12-08): neither acted.
   o. The checks of ports 612-623 (2026-12-09; f3-nx's, Fallout 3). Write each line's numbers and verdict in the
      table.
      - Shaders multiply as the Xenos does (port 612, uam patch 14, renut_deko3d_uam_mul_zero_wins on): 0 times
        anything is 0, infinity and NaN too, by Maxwell's own FMZ mode (no instruction more; the GLSL package as
        before). The DKSH cache tag is uam110-sw8-bnx7: make the cache again, and the web installer needs its wasm uam
        and lib/variants.js from this base. Whether the picture differs from the port's last build (black or
        NaN-spotted surfaces, a blur that spreads dark blobs: fixed by it); a picture worse than before: the same
        scene with renut_deko3d_uam_mul_zero_wins = false, and tell me.
      - A save thumbnail, photo or any picture the game reads from a resolve on the CPU shows noise:
        f3_resolve_lock_readback (port 618, off), then the picture and the game around the save (objects that move
        after an autosave: off again).
      - The render thread and the GPU taking turns in heavy frames on the console: fnv_deko3d_split_draws (port 619,
        0), by an A/B of render-thread ms and fps.
      - Dynamic resolution slow to follow a change of scene: banjo_renut_dynamic_down_s,
        banjo_renut_dynamic_down_to_room and banjo_renut_dynamic_average_weight (port 617; F3NX: 0.5, true, 0.15).
      - A player build: since port 715 input_lr_dpad_menus and input_lr_zl_ab_lap are false by default (only the game
        menu's A+B+X+Y+L+R and L+R+ZR's controller applet open anything); input_achievements_zl_zr_right = true when
        the game has achievements (port 621). A developer's toml sets the first two true for the SDK's windows.
      - A game whose disc dump needs its title update's executable: UserModule::SetXexConverter (port 622) can turn the
        disc's into it at load (F3NX's f3_tu3_convert.cpp is an example; the patch made from the player's own files).
   p. The checks of ports 624-637 (2026-12-09; nier-nx's, NieR). Write each line's numbers and verdict in the table.
      - "Draw dropped: vertex declaration ... is not one the renderer knows" in a log: port 624 reads the game's own
        declarations (renut_guest_declaration_read, on); "[declaration] the game's own declaration" lines say it did.
        Lines still there: the declaration is not a D3D one; tell me with its words.
      - A scene too bright or too dark, or an exposure that jumps, where the game measures it on the CPU: the
        "[renut] level resolve readback" / "small resolve into ... not read back" lines (port 626) and the "resolve into
        level" lines (ports 627-628, nier_resolve_dest_levels with banjo_renut_host_mips off).
      - Materials, skies or effects with stale or zero constants, and the game calls the XDK's
        D3DDevice_GpuLoadShaderConstantF4Pointer (find it in the code: a LOAD_ALU_CONSTANT packet, 0xC0022F00, built
        from a constant buffer): one line in the hook list, RENUT_GPU_LOAD_SHADER_CONSTANTS_HOOK(sub_<address>);
        (port 629).
      - An achievement with ID 0 in the title data: listed and unlocked now (port 632).
   q. The checks of ports 639-656 (2026-12-09; pgr4-nx's second render-thread round, PGR4). Write each line's numbers
      and verdict in the table.
      - After syncing, make the game's generated tree again (its codegen, then tools/post_codegen.py): its renut_pch.h
        then defines REX_CARD_GROUPS and the store-card groups act (renut_card_groups, port 655; the Switch only). A
        start-up line "renut_card_groups: off in this build" says the tree is older, or the build's card forms do not
        zero the groups (BLUR_CARD_RUN_ALL_PAGES, REX_NX_CENSUS_ON). The 10 s line's "card checks by their groups N"
        counts what they answered.
      - The game draws from one device on one thread (the deltas line's "drawing since the start: 1 devices ..., 1
        threads"): try banjo_renut_deferred_chain = true in its toml with the verifies on in the emulator (port 653's
        full chunk check comes with it); keep it only with 0 differences.
      - Any picture change against the build before: turn the round's keys off one at a time (ports 639-656 name them;
        renut_draw_switch_table and renut_draw_small_keeps first) and tell me which one.
   r. The checks of ports 658-662 (2026-12-09; pgr4-nx's third render-thread round and its inlining pass). Write each
      line's numbers and verdict in the table.
      - Any picture change against the build before: turn the round's keys off one at a time (ports 658-662 name them;
        renut_draw_round3_keeps first, then renut_spec_held, renut_spec_table, renut_spec_stamps,
        renut_key_spec_by_keep, the texture memo's and renut_page_serial_supers) and tell me which one.
      - After adding anything to the draw path (FastDrawLocked and what it calls), list its out-of-line callees
        (objdump -d over its range in the Switch ELF, the `bl` targets) against a console profile's samples: a table
        switch or a small helper that became a call is paid by both halves of every A/B, so no A/B sees it. Make it
        inline (RENUT_SWITCH_HOT for a table switch: the answer inline, the fill cold), as port 658 did.
      - A game whose shipped toml has renut_gpu_profile on: renut_profile_mark_kept (port 662) matters there.
   Run step 1's census run (CG-13, the float and delta lines) and these again after any large change to the code
   generation, and note in the report which forms are on.
8. Smaller game files: the movies to H.265 and the audio to Opus (docs/media-compression.md, all of it, before any
   code). Each re-encode is a stand-in, NAME.x, that the SDK shows to the game as NAME: the same size, every header,
   index and table byte as the game reads it, only the picture or sound data replaced, so the game's own player, mixer
   and timing stay as they are (ASF movies are rewritten instead: section 1). A re-encode changes the picture and the
   sound: it is an option for me, ticked by default in the installer.
   - Measure first: list the game's files by kind (their first 4 bytes) and size, and do them in the guide's order:
     the movies (H.265 at about a third), raw PCM music (Opus, about -90 %), compressed audio (XMA, ADX: Opus saves
     30-70 %), then LZ4 / ZXC packing of whatever is left that compresses. Keep its rules: the 95 % and 5 % rules,
     not smaller means not changed, small files plain, default.xex (and .xexp) never packed, re-encoded movies
     ZXC-packed (my rule).
   - The runtime: the base reads every stand-in kind (lz4_blocks, sfd_hevc, opus_pcm / opus_decoder, .xmo / .xmop,
     xmo_opus, renut_nxvideo, the VFS index's version 4; section 9). The movie hook is each game's: take the port
     whose container matches (section 5's "Container by container" and section 9's table: CRI Sofdec .sfd rr6-nx;
     CRI .usm sasrt-nx, tools/hevc_usm_pack.py; ASF WMV3 culdcept-nx; VC-1 nights-nx; Bink blur-nx and kameo-nx),
     with the decode at priority 0x2C, read-ahead on a libnx thread, and nxvideo's VIC copy and clocks kept.
   - Make each kind on the PC for a test (the base's tools/lz4b_pack.py, zxcb_pack.cpp and hevc_usm_pack.py; the
     others from the port named for that container), into a copy of the game folder: never pack a linked folder in
     place, and never leave a plain NAME beside its stand-in (it wins).
   - Test: the PC (libopus-0.dll beside renut.exe, or its Opus sounds are silent); Ryujinx with the software decoder
     (it has no H.265 NVDEC: its "decoded" pictures are empty); the console for the real decode (rr6-nx: about 5.4 ms
     of NVDEC a frame). Watch every movie and listen to a sample of the sounds against the originals, loops and
     seeks included.
   - The web installer makes them from the player's own disc: game.json lists the movies (match, fraction, gop, zxc)
     and the audio (match, zxc_min_saving, bitrates), with the writers of the port whose container matches
     (section 7); its output must equal the PC tools' byte for byte (test/*_node.mjs, test/check_zip.py). Game data is
     never committed, uploaded or shared.
   - In the notes: each kind's size before and after, the decode's cost, and anything the guide's traps (section 8)
     caught.
9. PGO + LTO for the Switch build only when I say, in the guide's order: the last batch of machine copies, any
   hand-written natives, the instrumented build, my console session, then the optimised build (building.md). Step 6's
   lists made from a PGO run change the code: make them from a first run, then train again for the build that ships.
   Nothing in
   the tree changes between the training race and the final build; a fix found after training means a new training run.
   That includes BLUR_FPCR_ONE_MODE: the profile is trained with the setting the build ships with. Before a release
   goes on GitHub, remind me of this step (Rules).
   The instrumented and the optimised build need their sources at the same path (docs/building.md, section 4): built on
   another PC or in another folder, the profile is dropped without a word. Run tools/pgo_profile_check.py on the
   optimised build.
10. A package for my console by <STOP_TIME>:
   - the NRO
   - renut.toml with the shipped settings (prototype_report_seconds = 0 for players: no 10 s report, which the game
     thread builds)
   - renut_play.toml with the diagnostics off
   - renut_ab.toml with 30 s halves and a do-nothing control target
   - the ELF and a source snapshot, so a console profile maps to source lines
   - notes on what to test, and how to turn on a console profile
   And, if the port boots to gameplay, its web installer page: a copy of <INSTALLER_DIR> with this game's game.json and
   tools/make_release.py's release folder (the player's own game files make the package in their browser).
11. Fixes that are not this game's own (an SDK bug, a renderer fault any game could hit, a faster exact form): write a
   handoff for the ultimate base (a patch against <BASE_DIR> and a note: what, why, how it was tested, its key and
   default) in <WORK_DIR>\out, and name it in the final report.

Rules
- Pixel-identical by default. Anything that changes the picture is a separate config and my decision.
- The console decides performance. The PC and the emulator are proxies: judge on the A57 at 1020 MHz. Never compare load
  times or frame rates between emulator runs. A change the PC shows doing less work is a candidate, not a gain, until
  its console A/B (ssasr-nx's N18 took a tagged draw from 22 chunks to 13.6 and gained nothing there).
- A console A/B is the same NRO both ways (an in-run A/B or ABBA order) with a control from the same session: the
  console's speed drifts a few percent between sessions and after a reboot. Read fps from Renut's wall-clock 10 s lines;
  the profiler's per-second counters can read high when core 3 is busy.
- Remove work, do not move it to another thread or core.
- The console and the PC are shared with other port sessions. Arrange console time with them, never take it mid-run.
  On the console's SD card touch only <SD_FOLDER>, and delete nothing there.
- One Ryujinx run at a time, and only when none runs and nothing is compiling (a run starved by another session's build
  is void: run it again). Stop only your own run's process, never Ryujinx by name. Check free commit memory (8 GB or
  more) before a run. Restore the emulator SD's toml after each run.
- Never run two builds, never build during an emulator run, never edit sources while a build compiles. Run
  memory-heavy tools (a difftest of a large shader with an export window grew to 10 GB) one at a time and watch memory.
- Check disk space before code generation, builds and packages. If the disk is full, stop and tell me; do not delete
  anything outside this port's own folders.
- A release on GitHub: when I ask for a release build to go on GitHub (a tagged release, its NRO, its installer
  page), first remind me to ask you for PGO + LTO (step 9), which makes the build much faster on the console, and
  wait for my answer. Ship a build without it only if I say so after the reminder.
- No downloads, no system or firewall setting changes, no git push without my say. Before anything is published,
  check it for personal details (names, email addresses, home or user paths, home-network addresses): commits use my
  GitHub noreply address.
- Bash heredocs mangle backslashes: write files with the editor tools.
- Credit Renut's renderer (its author permits reuse in my ports), the ultimate base and the ports whose fixes it
  carries (its README, THIRD_PARTY_NOTICES.md and docs/ultimate-fixes.md name them), renut-nx, sa2-nx, NetherSX2_nx,
  battd_nx and the bejeweled3-nx / zuma ports. GPL-3.0 where the sources are.
- Keep docs/<SHORT>-notes.md and a progress log current as you go, so the final summary is accurate.

At <STOP_TIME> stop, and report:
- what works on the PC, in the emulator, and in the package
- what was measured, and how (same-session control or not)
- the not-exact census table (docs/<SHORT>-near-exact.md) and which switches are on
- the media: each kind's size before and after, and the decode's cost
- what is next
- the fixes handed off for the ultimate base
- anything that needs my decision
```

## Appendix A: the console over the network (sys-botbase and sys-ftpd-light)

**Setup, once, by the console's owner.** The console runs Atmosphère. Install two sysmodules from their releases:
**sys-botbase** (masagrator's fork; it listens on TCP 6000 for controller presses, screenshots, the running title ID and
memory reads) and **sys-ftpd-light** (an FTP server on TCP 5000, anonymous login, for the SD card). Each release unpacks
into `/atmosphere/contents/<its program id>/` with a `boot2.flag`, so it starts at boot; reboot once. Give the console a
fixed address on the router. On the PC, write that address into `out/switch_host.txt` and the port's folder (for example
`/switch/pacman-nx`) into `out/switch_sd_root.txt` (`out/` is not committed), or pass `--host` and `--root`.

**`tools/switch_remote.py`** (the base's; rr6-nx's of 2026-11-04 as sasrt-nx grew it). In Git Bash, set
`MSYS_NO_PATHCONV=1` for commands that name a card path, or Git Bash rewrites `/switch/...`.

| Command | What it does |
| --- | --- |
| `shot [OUT.jpg]` | A screenshot of what the console shows (sys-botbase's `pixelPeek`) |
| `click A [B ...]` | Button taps, one after another (A B X Y L R ZL ZR PLUS MINUS HOME CAPTURE DUP DDOWN DLEFT DRIGHT LSTICK RSTICK) |
| `hold BTN [ms]`, `chord A B ... [ms]`, `stick L\|R X Y [ms]` | A button held, several held together, a stick moved (X and Y in -1..1) |
| `title`, `version`, `heap` | The running title ID, sys-botbase's version, the game's heap base |
| `ls [PATH]`, `get REMOTE [LOCAL]`, `put LOCAL REMOTE` | The port's folder on the card: list, download (a folder: every file in it), upload |
| `album-ls`, `album-get` | The Album, read only (screenshots the owner took) |
| `raw "CMD ..."` | One sys-botbase command as it is, from a short list that cannot write memory or reach the card |

Every card path is checked against the port's folder and refused outside it; nothing on the card is ever deleted.

**A console run, in order.**

1. The owner's word, and no other session using the console (the sessions here agree a time and say "done" after).
2. `put` the NRO and the run's toml into the port's folder (the toml can carry `input_script` / `input_script_sticks`:
   the presses from inside the game, at exact times from its start, more reliable than presses over the network).
3. `shot` on the Home menu, and read the selected tile's name: forwarder icons look alike. Then `click A` once, and after
   a few seconds `title`: it must be this port's title ID (read it once with `title` while the game runs). On any other
   title, stop: no more presses.
4. While it runs: `shot` for the evidence. The first sys-botbase press after a launch can be lost (rr6-nx: release, then
   press); after the console has slept, `raw detachController` once, or the presses are ignored.
5. At the end: close the game (`click HOME`, then `X`, then `A`), `get logs` (the profiler's lines are there), and put
   back the owner's own NRO and settings if the run replaced them.

sys-ftpd-light runs out of sockets after a few transfers on one connection (451 on every PASV for a while):
switch_remote.py opens a connection per file and retries. rr6-nx's and sasrt-nx's `tools/console_run.py` automate a
whole run for their games (upload, the checked launch, timed presses, logs, a contact sheet of the shots): start from
one for a new game. Measure on the console only with the same NRO both ways (an in-run A/B target or ABBA order) and a
control from the same session; read the fps from Renut's wall-clock 10 s log lines.

## Appendix B: RenderDoc

**Setup.** RenderDoc 1.46, the portable 64-bit build, at `<RENDERDOC_DIR>`; set the `RENDERDOC_DIR` environment
variable to that folder (`tools/run_ryujinx_rdc.ps1` and `tools/rdc_run.ps1` read it; without it they use banjo-nx's
copy). `tools/run_ryujinx_rdc.ps1` names Katamari's emulator and data folders, as `tools/run_ryujinx.ps1` names the
base's: point both at this port's.

**Capturing.**

- **The PC build** (Renut on Vulkan): start `renut.exe` with RenderDoc's Vulkan layer loaded, from qrenderdoc's *Launch
  Application*, or with `VK_LAYER_PATH=<RENDERDOC_DIR>` and `VK_INSTANCE_LAYERS=VK_LAYER_RENDERDOC_Capture` set, and give
  it `banjo_renderdoc_game_s = N` (the next three game frames, N seconds after the first game frame) or
  `banjo_renderdoc_capture_s = N` (one frame, N seconds after the renderer starts). The captures go to `capturas/rdc`
  beside the exe.
- **The Switch build in Ryujinx** (deko3d, translated to Vulkan by the emulator):
  `powershell -File tools/run_ryujinx_rdc.ps1 -Seconds 420 -Name rdc1 -Toml <toml> -Times "330,345"` runs the emulator
  with RenderDoc's layer and takes captures at those seconds (`tools/rdc_trigger.py` inside qrenderdoc), into
  `out/emu_runs/<Name>`; the same rules as `tools/run_ryujinx.ps1` (one emulator at a time, free memory). The emulator's
  own shader translation is in that picture: compare with a PC capture of the same moment before blaming the port.

**Reading a capture.** `powershell -File tools/rdc_run.ps1 -Script rdc_passes.py -In <capture.rdc> -Out <folder>` runs one
of the `tools/rdc_*.py` scripts inside qrenderdoc and prints its report; each script's header names its `RDC_*` settings
(`RDC_EVENTS`, `RDC_PIXELS`, `RDC_TARGET`...).

| Script | What it gives |
| --- | --- |
| `rdc_passes.py` | Every render pass's colour target as a PNG, and passes.txt: start here, to see where the picture goes wrong |
| `rdc_last.py` | The frame as it was shown |
| `rdc_draws.py` | The draws of a range: their shaders (Renut labels each draw with its vertex and pixel shader), targets, textures, blend |
| `rdc_event.py`, `rdc_draw_detail.py` | Chosen draws: depth, stencil and rasterizer state, the vertex outputs (NaN, w <= 0), a pixel history |
| `rdc_pixel.py`, `rdc_history.py` | Which draws wrote a pixel, and what each wrote |
| `rdc_bindings.py` | What a draw can read, every descriptor (also for the emulator's translated shaders, where RenderDoc shows none) |
| `rdc_state.py`, `rdc_stencil.py` | Fixed-function state; stencil contents |
| `rdc_save.py`, `rdc_pick.py`, `rdc_mips.py`, `rdc_channel.py` | Textures saved as PNG, pixel values, every mip level's range, one channel |
| `rdc_buffer.py`, `rdc_mesh.py` | Buffer contents; a draw's vertices |

A worked example: [katamari-notes.md](katamari-notes.md), "The depth-of-field blur: found with RenderDoc and fixed"
(a multisampled depth fetch the emulator replaced with 0, found from the capture's bindings and the emulator's log).
renut-nx's `docs/deko3d-renderer.md` section 12 has more.
