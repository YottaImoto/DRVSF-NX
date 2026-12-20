# Prompt: rebase an existing port on the ultimate base

A fill-in prompt for moving a game's existing Switch port onto this repository, the ultimate base
([renut_nx_ultimate_base](https://github.com/ChanseyIsTheBest/renut_nx_ultimate_base)). It does a full rebase: the
port's new branch starts as the base's whole tree, and only what the game needs is grafted onto it from the original
project. Then it does the not-exact code generation work with its censuses. Replace each placeholder below, then paste
the whole block into a new session. For a new port with no project yet, use
[porting-a-360-game-prompt.md](porting-a-360-game-prompt.md) instead.

A port that has already been rebased (its `docs\ultimate-sync.md` names the base commit it is at) does not need this
prompt again: it takes the base's later ports with `tools/ult_port_sync.py --range <that commit>..<base commit>`
([building.md](building.md), section 7). **All of them, up to the base's newest commit:** no port is left out because it
does not look important, and `--skip` is not for that.

| Placeholder | What it is | Example (sa2-nx, Sonic Adventure 2) |
|---|---|---|
| `<GAME>` | The game's name | Sonic Adventure 2 |
| `<SHORT>` | The port's short name, for its notes and data folders | `sa2` |
| `<PORT_DIR>` | The port's git checkout (the original project) | `D:\sonic adventure 2\sa2-nx` |
| `<SHIPPED>` | Its shipped branch, its last release and that commit | `main`, 1.0.6 (`baf523b`) |
| `<WORKTREE>` | The new git worktree the rebase is done in | `D:\sonic adventure 2\sa2-nx-ult` |
| `<TITLE_ID>` | The game's title ID | `58411202` |
| `<XDK>` | The Direct3D library version the game links (`tools/xex_info.py default.xex`, or the port's notes) | `2.0.21076` |
| `<GAME_FILES>` | The extracted game files the port's manifest reads | `D:\sonic adventure 2\sa2-nx\assets\game_root` |
| `<UPDATE_AND_DLC>` | Its title update and DLC, or "none" | the Battle DLC, `...\58411202\00000002\SonicAdventure2Battle` |
| `<REFERENCE_NRO>` | The last release's NRO: the reference for every comparison | `D:\sonic adventure 2\sa2-nx\out\release_1.0.6\sa2.nro` |
| `<PLAYER_FILES>` | What a player's install holds, which must keep working | `switch/sa2-nx`: `sa2.nro`, `sa2.toml` |
| `<SD_FOLDER>` | The one folder on the console's SD card this port may touch | `sdmc:/switch/sa2-nx` |
| `<CONSOLE_IP>` | The console's address on your network (Appendix A of the porting prompt) | `192.168.0.20` |
| `<RYU_FROM>` | The port's own Ryujinx data folder | `D:\New folder\ryu-data\sa2` |
| `<RYU_NEW>` | The rebase's Ryujinx data folder, made from it | `D:\New folder\ryu-data\sa2-ult` |
| `<PORT_DOCS>` | The port's own notes on its game, renderer and CPU work | `docs\sa2-notes.md`, `renut-renderer.md`, `cpu-rounds.md` |
| `<PORT_INSTALLER>` | The port's web installer checkout, or "none" | `D:\sonic adventure 2\sa2-nx-installer` |
| `<CENSUS_SCENES>` | The gameplay that stresses the CPU and the floats | the speed stages, the treasure hunts, the shooting stages, a boss, the kart race, Chao Garden, a long session |
| `<BASE_DIR>` | Your copy of renut_nx_ultimate_base | `D:\renut-ultimate\base` |
| `<INSTALLER_DIR>` | Your copy of renut_nx_ultimate_installer | `D:\renut-ultimate\installer` |
| `<RENDERDOC_DIR>` | RenderDoc 1.46, the portable 64-bit build (Appendix B of the porting prompt) | `D:\tools\RenderDoc_1.46_64` |

```text
Rebase the Xbox 360 game <GAME>'s Switch port (<PORT_DIR>, <SHIPPED>) on the ultimate base (renut_nx_ultimate_base),
so it has every fix and speed-up the base took from the other ports, and so the base's later ports come in with its
sync tool. Then do the not-exact code generation work: run every census, and turn on the not-exact forms this game's
censuses clear. Our primary objective is the Switch port; the PC port is the intermediary step and the census machine.
Work uninterrupted without stopping to ask me anything: make sensible decisions, write them down, and keep going. Do
the work in this main session (no subagents). When the work below is done, report (the end of this prompt).

TAKE EVERY COMMIT OF THE ULTIMATE BASE. Merge everything, from its first commit to its newest one, even what does not
look important. This is a rule, not a suggestion:
- Never pick among the base's commits. A fix for another game, a tool, a test, a document, a switch that is off, a change of
  a few lines, something that "does not apply to this game" or "brings nothing here": all of it comes in. Later commits
  build on earlier ones, and what looks unimportant is often what keeps another part right.
- Never leave one out because it conflicts, because it is large, or because the original project has its own form of it.
  Resolve the conflict, with the base's form winning (the method below).
- What this game does not want is turned off with its key in this game's own toml, or its build option, with the reason in
  docs\<SHORT>-ultimate-notes.md. It is never removed or left unmerged.
- The only files of the base that stay behind are Beautiful Katamari's own data, which step 1 lists by name. They hold another
  game's addresses.
- Look at the base again before you finish: if it has new commits, take those too, all of them.
- Prove it at the end: for every file the base tracks, `git diff` between the base's newest commit and your branch must be
  empty, or be a change you can name (a graft, this game's lines in a shared file, Katamari's data gone). List those files
  in docs\ultimate-sync.md with the base commit. A file of the base that is missing or older without such a reason is a
  mistake: fix it before you report.

The method: a full rebase, not a merge
- The new branch starts as the ultimate base's whole tree: its SDK, its renderer, its tools, its build, its docs. That
  is the project from now on. The original project's structure, its SDK and renderer copies, and its versions of the
  files the base also has are not kept.
- From the original project, graft onto it only what this game needs and the base does not have: its game layer (the
  code and config that exist for this game alone) and any piece of general work the base has in no form at all. Every
  piece is one commit, with a line in the plan saying why it is needed.
- Where the base has its own form of something the original project also did (often a later form, taken from this
  very port or from another), the base's form wins and the original's is left behind. Where a shared file needs this
  game's lines, take the base's file and put only those lines back.
- Nothing is grafted because it was there: a piece the game runs without (tested), or one the base does better, stays
  behind. The plan lists every piece left behind, with the reason.

Inputs
- The original project: <PORT_DIR> (git, shipped branch and release: <SHIPPED>). The shipped branch is never changed and
  never pushed. Do the rebase in a new git worktree, <WORKTREE>, on a new branch `ultimate` (git worktree add -b
  ultimate), and make its first commit the base's tree ("the ultimate base at <commit>"). Compare that commit's `git
  ls-files` with the base's: files the base tracks past an ignore rule (FFmpeg's configure-made headers, port 190) are
  lost by a plain copy and `git add -A`. Commit locally as you go, with my GitHub noreply address; never push unless I
  ask.
- The base, read-only (do not modify it): <BASE_DIR>, branch ultimate, its latest commit (docs\changelog.md has a line
  per port). Web installer template, read-only: <INSTALLER_DIR>.
- Game files (title ID <TITLE_ID>, Direct3D <XDK>): <GAME_FILES>. Title update and DLC: <UPDATE_AND_DLC>. If the
  worktree needs the game files inside it, make a directory junction to them, never a copy. Game data is never
  committed, uploaded or distributed. No downloads.
- The reference build: <REFERENCE_NRO>. Every picture and behaviour comparison is against it.
- Ryujinx data folder: make <RYU_NEW> from <RYU_FROM> (its system folders, keys, firmware and Config.json; check their
  size first). Do not change <RYU_FROM>, and do not copy large game files from its SD: use junctions (folders) or hard
  links (mklink /H, files you never write to) to what is already on the disk.
- The original project's own notes on its game: <PORT_DOCS>.

The console and RenderDoc (<BASE_DIR>\docs\porting-a-360-game-prompt.md, appendices A and B, has the details)
- The console at <CONSOLE_IP>: only with my word, through <BASE_DIR>\tools\switch_remote.py with --root <SD_FOLDER>
  (it refuses any other path on the card and has no delete command), arranged with the other port sessions that share
  the console. Do not touch anything else on the card, and do not delete anything there. Before pressing A on the Home
  menu, read the selected tile's name on a screenshot (the forwarders' icons look alike); after the launch, check the
  running title ID; on a wrong title, stop pressing.
- RenderDoc (<RENDERDOC_DIR>) for every picture difference: capture the frame (the PC build with
  banjo_renderdoc_game_s, or Ryujinx's Vulkan back end with tools\run_ryujinx_rdc.ps1), read it with the tools\rdc_*.py
  scripts (tools\rdc_run.ps1), and find the draw and the cause in the capture before changing code.

Read first, in this order
1. <BASE_DIR>\README.md, docs\README.md and docs\building.md (the build, code generation, section 7 on taking the
   base's ports into a port, PGO), then docs\changelog.md (a line per port) and docs\ultimate-fixes.md (each port's
   row: where it came from, how it was tested, its key and default).
2. <BASE_DIR>\docs\off-by-default.md, all of it: section 1 (fixes for one game that break another's picture), section 2
   (the faster forms that are not exact: the second half of this work), sections 3-6.
3. <BASE_DIR>\docs\porting-a-360-game-prompt.md: the base's order of work for a new port. Its steps for the CG-13
   census, the calling-convention census, the three keys decided from the log and the stereo check apply here.
4. <BASE_DIR>\docs\katamari-notes.md (what the base changed for its example game, Beautiful Katamari, at XDK 2.0.5632),
   docs\xdk-notes.md (Renut at other XDKs: find the nearest to <XDK>) and docs\codegen-crash-fixes.md.
5. <BASE_DIR>\docs\optimising-functions.md and docs\hand-and-machine-optimising-guide.md, then docs\sasrt-batch-cc2.md
   (the machine copies' register liveness, and the calling-convention traps).
6. The original project's <PORT_DOCS>, its README and its build notes: what its game layer does and why.

The work, in order
1. The inventory, before any code moves: docs\ultimate-rebase-plan.md in the worktree, the list of what is grafted and
   what is left behind.
   - The lineage. Is this port one the base took work from (the base's README credits table, ultimate-fixes.md's
     rows, a search of the base for the port's name)? Did the port start from banjo-nx / renut-nx, from the base's own
     ancestors, or from its own code? Where it shares an ancestor with the base, find the commits (git log on both)
     and compare the port then, the base then and the base now. Much of an older port's work can already be in the
     base in a later form: it is not grafted again.
   - Each piece of the original project, sorted into three lists:
     a. this game's own layer, to graft: the hooks and device layout at the game's addresses and <XDK> (the base keeps
        per-XDK files, docs\xdk-notes.md), the manifest and the code generation config (functions, overrides with
        their evidence, switch tables, setjmp / longjmp, the CRT), the hot lists, hand-written natives and indirect
        promotions, title update and DLC code, the game's own fixes and enhancements, its tomls, the icon, the player's
        folder;
     b. general work the base already has in some form: left behind, with the base's form named (its port number);
     c. general work the base has in no form: grafted (and written up as a handoff for the base, step 11), or left
        behind with the reason.
   - The original project's work since the point the base last took anything from it: each piece sorted the same way.
   - The base's Katamari layer, which goes: app\src\katamari_keys.cpp and its hooks, the Katamari lists and natives,
     game-code batch 1's lists from Katamari's runs (app\indirect_promotions.txt, app\indirect_no_cache.txt,
     app\config\hot_edges.txt and hot_functions.txt, app\src\cpu\hot\localized*.txt, out\hot_insns.json and
     hot_entries.json; tools\ult_port_sync.py skips them since port 716), batch 3's rules of the memory predictor
     (docs\memory-predictor.md; app\src\cpu\hot\prefetch_ahead.txt and silent_stores.txt, skipped too: never merge them, keep the
     port's own files whole; pgr3-nx's three-way merge of its list wrote conflict markers into it that its script counted as none), pgo\ and pgo-inplace\, its tomls and
     tools\make_katamari_tomls.py, dist\switch\katamari-nx, its DLC pack list, its shader file records.
   Record the base commit the branch starts from (docs\ultimate-sync.md): later base ports come in with
   tools\ult_port_sync.py --range <that commit>..<base commit>, every one of them, without --skip. The tool leaves out docs\
   and lists conflicts and per-XDK files: copy the documents and finish the listed files by hand, all of them.
   The player's install (<PLAYER_FILES>) must keep working: keep the folder, the NRO's name and the toml's name. The
   base's keys have other names (banjo_*, blur_*, sasrt_*, ...): list each key of the last release, its base
   equivalent, and what the rebased build does with the old line (reads it, or ignores it with a log line). Write the
   table in docs\<SHORT>-ultimate-notes.md.
2. The modules and the generated tree. If the game's manifest has [[modules]] (a second XEX or a DLL), the generator
   writes a folder per module: the base's post-codegen works on one flat folder (Katamari has one module). Decide how
   the passes run on each (post_codegen.py --gen per folder, or the full passes on the main module only: say which and
   why), and check that they find the files by the project's name (port 186), that pointer_fixpoint and direct_calls
   see every module, and that the cross-module calls still resolve.
3. Code generation and the PC port: tools\codegen.ps1 with the game's manifest and config (on a new tree it also writes
   app\generated\rexglue.cmake, which the PC build's configure includes), then python tools\post_codegen.py in full (a run whose generator says "up to date" writes nothing: use rexglue codegen
   --ignore-stamp when the generated text must be fresh; for the tree a release is built from, one such run and then
   post_codegen.py once: a second post_codegen.py run on the same tree makes slightly more cautious code, and before
   port 739 could lose the guest stack pointer in a machine copy). PC build, to gameplay with the title update and DLC. Fix
   what stops it; record each fix in docs\<SHORT>-ultimate-notes.md. Then tools\run_pc_verify.ps1 on the machine
   copies: 0 differences. Then python tools\built_ptr_scan.py (port 191): every code address the game builds in code
   that no translated function starts at is a callback that stops the game the first time it runs; register each real
   one with its evidence.
4. Check the calling convention before trusting the machine copies' liveness: tools\cc_entry_census.py and
   tools\cc_exit_census.py on the generated tree (every module). The entry census must say none; every read the exit
   census lists must be value-independent (look at each). If not, generate with SASRT_REG_LIVENESS_EXIT_ABI=0 (and
   SASRT_REG_LIVENESS_HOOKS_ABI=0 for a vector hit) and write down why. If the game has a setjmp / longjmp pair, check that the machine
   copies keep it working.
5. The Switch build and Ryujinx: the NRO with the game's shader package (tools\switch_shaders.ps1, the DKSH cache with
   tools\deko3d_variant_cache.py; for a release, from the console's own pipeline_list.bin, deko3d_variants.txt and log: one from an
   emulator race had 699 of the 906 variants PGR3's console drew in the same race, nearly all the rest another on/off constant; since port 794
   with `--raw-inputs LIST` from a list this build wrote, and the shader package made again with the new passes: one from before the port
   works but has none of its GPU gains), run with tools\run_ryujinx.ps1 and <RYU_NEW>, to gameplay, captures every 15 s, the
   verify keys on. The picture must match the reference build's (the same scenes, and the PC build): every difference
   found in a RenderDoc capture first. Grep the codegen's log for "WARNING unhooked_d3d_check" (port 772): a
   D3DVertexDeclaration_GetDeclaration the game links has to be bound by the port, and a hook added needs
   tools/post_codegen.py again (the callers' calls are direct). When a hook is suspected, a build with RENUT_HOOK_BISECT=ON (CMake) switches
   single hooks off by key (renut_hooks_off, renut_hooks_only): halve the list. A game that runs per frame slows down at a lower frame rate: compare its scenes
   by frame, not by time. The base's off-by-default.md section 1 keys: turn one on in the game's toml only after its
   own A/B shows the same fault. Keys the last release had on and the base has off, and fixes the original project
   made for its own scenes: check each against the base's form, one by one. The base's rule: a key that breaks any
   game's picture is off in the base, and the game that needs it turns it on in its own toml.
   The device layout: d3d.h's Device is Beautiful Katamari's XDK's, and every delta path copies the float constants from
   where it puts them (m_Constants +0x480, VertexShaderF +0x300). If the game's XDK differs, its layout goes into d3d.h,
   the one place every path reads, never path by path (a Gears of War port fixed two paths and left a third reading the
   wrong place). Check the layout guard's line: "delta layout guard ... retired" is right; its error line means the
   constants are elsewhere (renut_delta_layout_guard, 0 once the layout is known right).
   The three keys decided from the log (the base's porting prompt, step 5) and the stereo check: from this port's own
   logs in gameplay windows (the channels the game fills from step 6 a's census run; audio_speaker_config = 1, which
   changes the mix, a run of its own).
6. The not-exact code generation, with its censuses (do it thoroughly). The PC build counts what each form would
   change while it runs the exact forms (banjo_diag_runtime_census = true: the "[census]" lines every 10 s), so each
   census is a PC run in gameplay, not menus: play (or script with input_script) <CENSUS_SCENES>.
   For each item: the census numbers per window, the sites when there are any, a verdict, and a table row in
   docs\<SHORT>-near-exact.md. Then build with the cleared ones on, PC verify (0 differences), Ryujinx to gameplay (the
   same picture), and leave the console measurement (an in-run A/B or ABBA order, my word) as a next step. Where the
   original project already made a not-exact choice of its own, its evidence counts: write it next to the census.
   a. CG-13 (BLUR_FPCR_ONE_MODE: ON in the Switch build, OFF on the PC so the census can count), in the one census run
      that takes the rest too. Run `tools\cg13_census.ps1 -Seconds 300 -Extra "--ssasr_renut_host50_census=true
      --ssasr_submit_worker=true --banjo_renut_snapshot_deltas_verify=true --renut_delta_layout_guard_looks=32
      --audio_channel_census=true --banjo_diag_indirect_census=<WORKTREE>\out\indirect_<scene>.txt"` in each of those
      scenes (a census file a scene). 0 in every window: keep it on. Any count: the script lists the sites
      (tools\census_sites.py --denormal); look at what each computes. A value decaying to zero is harmless; a division
      or normalisation of it, a guard against zero, or a physics step that depends on it is not. If one matters, the
      Switch build gets -DBLUR_FPCR_ONE_MODE=OFF (tell me in the report).
      Read the same logs for the rest now, and write each in the table; the items below decide from these numbers and
      build only what a census build or a guard has to add:
      - b's "[census] near-exact (cumulative)" line, and the r1 mirror line ("[verify] r1 mirror checked after N
        calls ... 0 differences": the forms this build has; c's BLUR_NX_R1_ASSUME is checked again with it on);
      - "[census] ssasr non-exact": i's single operations with an input that is not a single (how far the relaxed
        result lands) and j's denormal singles through float copies;
      - the delta chain's chunks: "delta layout guard ... retired" (an error line stops the work here: step 5's
        device layout), the snapshot verify ("verify: N draws checked, 0 differ"), the "N18 census" (no staged draw
        with a state tag means no tag narrowing) and the capture pool's line;
      - "stack forwards ... checked against the real load: N; 0 differences" (SSASR_CALL_RELOADS is checked again with
        it on), and the indirect call census: `python tools\indirect_promotions.py --census <every scene's file>
        --gen app\generated` makes this game's app\indirect_promotions.txt again (against the original project's
        list: the rebased code's call sites), and `python tools\indirect_no_cache.py <file> --out
        app\indirect_no_cache.txt` its polymorphic sites (game-code idea 72);
      - "[audio] channels with sound" (step 5's stereo check);
      - the threading keys (ports 401-404): the script's "Threading keys" line (handle lookups, critical-section
        waits, mutant waits, PulseEvent and SignalObjectAndWait on an event); l turns on each whose census is fine.
      - the lines of ports 413-459 (the fast path's epoch raises, the index-list cuts, the four-slot fallback, the
        lock checks, the record heap): m reads them, with the merged loads' own check run.
      The submit worker is on for these runs only, for the N18 line; they are censuses, not speed measurements. The
      census build runs at about a tenth of the plain build's speed (Beautiful Katamari: some 150 draws a second, a
      white loading screen still at 77 s), so the guard gets 32 looks and the input script's presses come later than
      in a plain run. Beautiful Katamari's run of it (2026-11-28, 300 s): CG-13 0 in 26 windows, denormal singles 0,
      17,120 of 31.6 M single operations with a non-single input, the guard retired after 32 looks (188 changed
      groups, all marked), the verify 0 of 1,472 draws differ, no state-tagged staged draw, FL FR C filled, the r1
      mirror 0 differences in 21.5 M calls, 860,933 stack forwards with 0 differences.
      What game-code batches 4 and 6 take for granted, looked at once in this game: a PC build with CMake
      RENUT_LATE_FORMS_CHECK=ON through <CENSUS_SCENES>. The line wanted, every 30 seconds: "[late forms] compared so far: ...;
      0 differences", with both counts above zero (before port 789 the PC build compared no stack vector and was silent: a run
      made then proves nothing, do it again). Any other "[late forms]" line names the switch to turn OFF for this game
      (RENUT_STACK_RANGE, RENUT_CARD_BIT_TEST, RENUT_STACK_VECTORS), after a look at why. After every Switch
      build `python tools\fixed_ctx_check.py app\out\switch\renut` has to say 0 and 0, and once a Switch build with
      RENUT_FIXED_CTX_CHECK=ON is played through menus and gameplay (Ryujinx will do): a "[fixed ctx]" line names a game function that
      host code entered without setting x27, always a call through a PPCFunc pointer of the port's own: write
      rex::ppc::CallGuest(function, ctx, base) there. Calls by name need nothing (sdk\include\rex\ppc\fixed_ctx.h).
      A port whose executable holds a second program that was built without this: --leave-out with its address range.
      "reference is ambiguous" in a Switch build: a game function is declared both in an unnamed namespace (REX_IMPORT) and at
      file scope (a hook). Its name is an object now, no longer one extern "C" function: move the REX_IMPORT out to file scope.
      The poison run of this step covers idea 271 too (an argument register that the last call destroyed is not handed to the next
      call through a pointer): if the game breaks there and not with RENUT_LIVENESS_LEFTOVERS=0 in the environment of
      tools\post_codegen.py, keep that for this port.
      Sound that loops: look at the "[xma] split" line in the heaviest scene. If the decoder takes more than a tenth of a core,
      banjo_xma_frame_cache = true (the base's default; Katamari's toml, which older ports copied, has false) and banjo_xma_frame_cache_mb = 128:
      it took Project Gotham Racing 3's from 0.9 of a core to 0.08.
      Not in this run, as each changes what runs or needs its own build: the stale-read and memo censuses (one PC
      census build can carry both, SSASR_STALE_CENSUS=ON and SSASR_MEMO_CENSUS=ON); the guard races (d, h, and i's
      SSASR_GUARD_RELAXED_FLAGS, a guard build of its own so its differences are the flags' alone); the poison race
      (k); the guard on ARM (Ryujinx); sasrt_test_vmx_fuzz; audio_speaker_config = 1.
   b. BLUR_NEAR_EXACT (CMake, off; port 140, blur-nx's): the "[census] near-exact (cumulative)" line counts each:
      #1 signalling NaNs at float copy stores (REX_NX_SNAN_PASS), #2 NaNs into float-to-integer conversions
      (REX_NX_FCTI_NO_NAN), #17 divisions by zero and INT_MIN / -1 (REX_NX_DIV_NO_CHECK), #41 float compares with a NaN
      (REX_NX_FCMP_NO_UN), #42 vector max/min lanes that differ (REX_NX_VMINMAX_FAST), #5 integer compares copying
      XER[SO] = 1 (REX_NX_XER_SO_ZERO), and #19 (REX_NX_NO_TRAPS: a trap only logs) by the trap lines. A switch whose
      count is 0 in every window is cleared; one that counts gets its sites looked at (what the game does with that
      value) before any decision. #2 and #42 only through BLUR_NX_ONLY (blur-nx took them out: 80 NaN conversions a
      second, 4 % of max/min lanes). Use BLUR_NX_ONLY / BLUR_NX_SKIP to build exactly the cleared set. The other
      "[census] near-exact" lines (#3 / #4 FPSCR writes and reads, #32 compare-and-swaps, #38 card marks) are the
      evidence for the related exact items: record them.
   c. BLUR_NX_R1_ASSUME=1 (post-codegen environment; #9, r1_preserve.py --near-exact): how many more functions it takes
      as preserving r1, then PC verify and the run: the r1 mirror check of the guard build must show 0 differences
      (ssasr-nx: 20,157 of 20,490 functions taken, against 8,264 proven; 391.6 M calls checked, 0 differences).
   d. BLUR_LOCALIZE_ABI_TRUST=1 (post-codegen environment; port 150): the machine copies trust the PowerPC ABI's
      non-volatile registers across calls. The case it changes is a callee that breaks the ABI (hand-written assembly,
      setjmp / longjmp): look for any in the game's code (step 4's censuses, the XDK's assembly routines), then the PC
      guard race with it on (banjo_cpu_verify, a dense guard): any non-volatile register difference fails it.
   e. The stack-frame elisions (BANJO_GEN_LR_MOVES_ELIDE, BANJO_GEN_NV_SAVES_ELIDE, BANJO_GEN_BACK_CHAIN_ELIDE;
      tools\frame_traffic.py) and SASRT_HOT_LR_ELIDE. sa2-nx's non-volatile saves elision tinted its characters: the
      game read a stack word it never wrote, every self-check passed, and only a lockstep frame comparison showed it.
      So these need a frame-exact test of every scene the PC can reach (a lockstep capture with and without, compared
      frame by frame), and SASRT_HOT_LR_ELIDE a guard run with 0 differences. The link register's half first; the
      non-volatile saves only if the capture is exact. First, the stale-read census (ssasr-nx's, port 380): a PC build
      with CMake SSASR_STALE_CENSUS=ON (tools\ssasr_stale_census.py) has the elided stores write 0xDEADBEEF and every
      4- and 8-byte guest load count reads of it; the "[census] ssasr stale" lines and RexStaleHit list the readers by
      return address (exit-block restores left out). Every reader must be a dead restore or the guard's own compare:
      classify all of them. One that uses the value (a stack walk through the back chain, a read of the link register)
      keeps that elision off.
   f. BANJO_GENERATED_NO_TRAPPING_MATH: -fno-trapping-math on the generated code. The files that write the guest FPSCR
      keep -ftrapping-math (tools\fp_env_files.py, app\generated\fp_env_files.txt): check that it lists every file
      where the host's float mode changes, in every module. PC verify and the census runs with it on.
   ssasr-nx's switches (ports 372-385; docs/off-by-default.md section 13, all off; its figures as examples):
   g. Loose loop barriers (CMake SSASR_NON_EXACT: REX_SSASR_LOOSE_BARRIERS, tools\ssasr_loose_barriers.py): run
      tools\find_self_loops.py on the Switch ELF and on one built with every barrier kept. A new branch to itself in a
      recompiled function is a poll GCC turned into an endless spin once its barrier was gone: a console hang. Put each
      such function in app\config\loose_barriers_keep.txt and build again until there are none (ssasr-nx had ten). The
      barrier is a compiler barrier only: the CPU's memory ordering does not change.
   h. NaN signs and loose stack forwarding (the same switch: REX_SSASR_NAN_SIGN_FREE, REX_SSASR_FWD_LOOSE): the guard
      race on the PC and the guard on ARM (tools\build_switch_guard.bat, in Ryujinx): x86 and ARM give a NaN its sign
      differently (ssasr-nx took two natives off for NaN signs only the ARM guard showed). The base's guard already
      shows a few NaN-sign-only differences in vector code (Beautiful Katamari: three, NaN inputs through vmaddfp /
      vnmsubfp): that class is known; any other difference is a fault.
   i. Relaxed floats (CMake SSASR_RELAXED_FLOATS: contraction, reciprocals, single operations in float, one Newton
      step on the VMX estimates). It can change the picture: my decision, after its censuses. Its count is a's run
      ("[census] ssasr non-exact": single operations whose inputs are not singles; ssasr-nx: 28,140 of 129 M, at most
      one ulp apart); what it adds here: CMake SSASR_GUARD_RELAXED_FLAGS=ON (the flags on the copies only, the guard
      against the exact originals; ssasr-nx: 72 differences in 67 copies, all a zero's sign) and sasrt_test_vmx_fuzz
      (vrsqrtefp within 196 ulp, vrefp within 129).
   j. The float copies' denormal flush (REX_SSASR_PURE_FLUSH): only where its census (REX_NX_CENSUS 40, a's run:
      "denormal singles through float copies") is 0 in every window; those copies move any 4 bytes, and a small
      integer is a denormal single (ssasr-nx: 467,812 a race: off).
   k. LiveOut trimming (exact by construction, but the liveness model has holes): the poison race
      (banjo_hot_poison_dead = true, banjo_hot_guard_calls = 0, banjo_hot_guard_period = 1048576), where registers
      dead after a return get garbage: the picture right to the end, only known artefacts.
   l. The threading keys (ports 400-404): off in the base; TURN EACH ON FOR THIS GAME WHEN ITS CENSUS IS FINE. a's
      census run sums up what each acts on (the script's "Threading keys" line, from the "[census] runtime calls" and
      "[census] threading" lines). Fine means both: the game uses it (the numbers below), and a check run with it on is
      clean (<CENSUS_SCENES> on the PC, then in Ryujinx: 0 errors, no guest thread stuck in a wait, the same picture).
      Then it goes on in this game's toml, and stays on; the console A/B afterwards only confirms it is not slower
      there (off again only if it is, with the numbers in the report). Write each key's numbers and verdict in the
      table.
      - kernel_handle_lookup_striped (port 401): handle lookups about 10,000 a second or more, or any that found the
        lock taken.
      - kernel_critsec_direct_futex (port 402; the Switch only): critical-section waits about 100 a second or more.
      - thread_mutant_acquire_fast (port 403): mutant waits about 1,000 a second or more (Tekken 6's console: 0.7 ->
        0.09 ms a frame).
      - thread_event_pulse_exact (port 404): PulseEvent and SignalObjectAndWait on an event both above 0 (condition
        variables built on events, as in Tekken 6). Here it is a fix, not only speed: the base's own wait on the Switch
        can lose such a wake (tools/tests/pulse_event_test.cpp parks both threads of its ping-pong), and nothing proves
        a game safe from it (a Set landing between a SignalObjectAndWait's signal and its wait leaves no count), so the
        two census calls are enough to turn it on. A Ryujinx run of <CENSUS_SCENES> with it off shows, per window, in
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
   m. The checks of ports 413-459 (2026-11-30). Write each line's numbers and verdict in the table. A rebase past port
      591 also takes the porting prompt's step 7 m (the marked deltas' warning and ssasr_renut_host50_always_compare,
      ssasr_oob_triangles off since port 600 (a port that needs it sets it on), sasrt_gpu_one_x and
      renut_dynamic_cpu_side under dynamic resolution, core 3).
      - The merged vector loads (port 438; ON in the base, app/CMakeLists.txt's set(THEFT4_HOT_MERGED_LOADS ON): an
        lvlx / lvrx / vor triple of the machine copies as one 16-byte load). The code generation's line says how many
        this game's copies have ("localize_native: merged vector loads ...: N triples in M copies"). Check them on this
        game's own code: configure the PC build with -DRENUT_HOT_MERGED_LOADS_VERIFY=ON, then a PLAIN run (run_pc.ps1,
        not run_pc_verify.ps1: the guard runs the copies' logged forms, which have none) of <CENSUS_SCENES> with
        --banjo_hot_merged_loads_verify=true: "[hot] merged loads (banjo_hot_merged_loads_verify): N checked, 0 differ".
        0 differ: keep them, and configure the option OFF again (it adds a call to every merged load). Any difference:
        THEFT4_HOT_MERGED_LOADS OFF (or THEFT4_LOCALIZE_MERGED_LOADS=0 for one generation), generate again, and the
        first DIFFERENCE lines in the report. Beautiful Katamari: 339 triples in 82 copies, 29,360,128 checked, 0 differ.
      - The guard's prefix re-run (port 439): the "[hot] native copies" summary of the verify run says "N not in 3
        passes in a row, M more not when made again". M are races (another thread's store between the guard's two
        runs). N are copies whose stores before a stop differ every time: look at each (the guard's first lines name
        them) before trusting that copy. Beautiful Katamari: N 2,983, M 31,143, differences 0.
      - From a's census run (each line logged at a power of two, so a count that grows fast shows):
        - "[renut] renut_color_info_epoch: N surface epoch raises" (port 449): the game binds a target again with
          another format or exponent bias. Each raise drops every surface's kept answers on the fast path, so thousands
          a second cost the render thread: write it in the report with the scene.
        - "[renut] ssasr_oob_triangles: ... kept whole, ... from the memo" (ports 394, 448; only with the key on: off
          since port 600): "kept whole" above 0 means
          index lists with a triangle in range after one that reads past the vertex buffer: drawn whole, as before;
          look at one in the draw log (it is not the particle batch the cut was made for).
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
   And the exact options that still need this game's check: SSASR_CALL_RELOADS=1 (post-codegen; checked with
   REX_STACK_FWD_VERIFY in the hooked builds); the submit worker (ssasr_submit_worker:
   banjo_renut_snapshot_deltas_verify 0 of the draws differ; it costs the render thread about 0.9 ms, so only where the
   game thread is the limit; ssasr-nx's console: -0.9 ms a frame at 1,200 draws); the setter log (ssasr_setter_log: the
   same check; ssasr-nx's console +1.2 ms a frame, so only with this game's own console A/B showing a gain);
   ssasr_draw_runs (Beautiful Katamari's PC renderer presented no frame with it: test it before anything else;
   ssasr-nx's console: +0.1 ms, nothing); ssasr_tags_narrow with this game's own ssasr_tags_narrow_map: first the
   "N18 census" line of a's run; no staged draw with a state tag (Beautiful Katamari: none)
   means nothing to narrow, so stop there. Otherwise it names the state tags that come alone; every store in the
   game's code that sets one gives its ranges; the D3D library's processors that set tags from run-time masks get a
   mid-asm hook calling native::MarkStateTagsWide; then the guard race with banjo_renut_tags_check = 1: no "changed
   without a mark" (ssasr-nx: no console gain). On by default, with a log line to check: ssasr_code_blocks_data
   (the data and bss on 2 MB blocks: "[code blocks] ... and data"; their size again in heap, so false in the player's
   toml for a game short of heap; ssasr-nx's console TLB test: no cost) and ssasr_capture_pool_mb (64; with
   ssasr_renut_host50_census its line shows whether the pool still makes and deletes captures).
   Less work on the PC is not a console gain: ssasr-nx's exact host changes (port 385) with N18 measured 30.6 against
   30.5 ms over four console races each. Take them for exactness and consistency, not speed.
   Also the measurement tools for where the generated code's time goes: tools\codegen_census.py and
   tools\generated_code_census.py (they want a console profile: list them for the console step) and
   tools\loop_body_census.py, tools\arm_cost_census.py on the build.
   n. The census of the features that cost every draw and act on few games (port 611; pgr4-nx's finding, 2026-12-08:
      in ~140 of its console logs, menus, loads, races, the DLC and my own runs, neither acted, and off they gave back
      ~1.4 % and ~0.4 % of its render thread). Every log says, every 10 s, what each did since the start: "[census]
      acted since the start (tools/acted_census.py): renut_edram_stencil N (M skipped, K depth-only stencil draws);
      sasrt_gpu_skip_cull_both N (P cull-both pipelines)", or "KEY off (why)" when it was not live in that run. Once
      <CENSUS_SCENES> and the rest of the game's scenes have run in Ryujinx and on the console (the original
      project's own console logs count: add their folders), run `python tools\acted_census.py <every
      folder of this game's logs>` and write its lines in the table:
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
      - NO EVIDENCE: not live in any log (only PC logs, or the key off): run <CENSUS_SCENES> in Ryujinx or on the
        console first.
      Logs from before port 611 count too: the cull-both total is in the old "[renut] untested GPU rows" line, and the
      EDRAM stencil printed "[estencil]" lines only when it acted, so a deko3d log without one is taken as 0 with its
      key assumed on. Run it again after the DLC, a new mode, or a base sync that adds a key to the line. Beautiful
      Katamari (160 PC and Ryujinx logs, 63 of them deko3d, 2026-12-08): neither acted.
      The original project may have turned either off already (pgr4-nx did, in its built-in settings): keep its choice
      when this census agrees, and tell me when it does not.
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
      - The original project's own forms of these (FNV-NX's split, Bink read-ahead and scene-depth handoff, F3NX's):
        keep its choices where the base's keys agree, and tell me where its form differs from the base's.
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
   Run a's census run (CG-13 and the rest) again after any large change to the code generation, and note in the report
   which forms are on.
7. Hot functions, by the base's optimising-functions.md: machine-optimise every function the game's profiles sample (the
   PC's profiler and Ryujinx now; the original project's console profiles and hot lists are evidence too), with
   tools\localize_native.py and tools\switch_hot_bulk.py --merge, verifying each (tools\run_pc_verify.ps1: 0
   differences, counts showing it was reached; a guard build with banjo_hot_poison_dead on). The original project's
   hand-written natives are grafted only where the base's machine copies do not already cover them, each checked
   against the generated code.
   - Then take every native the library has for this game: natives/ holds the hand-written natives of every port so far,
     and the aim is to use as many of them as possible. `python tools\natives_find.py out\renut_image.bin --xdk <build>
     --csv out\natives_found.csv` lists each one whose original function is in this game's code, with its address here.
     Put in every match the port does not have yet, then adapt the C runtime, Direct3D and XAudio2 natives it lists as
     "not matched, nearest". They need no console profile first; each goes in the way natives/README.md says, verified as
     above, and comes out if a check fails or a console A/B shows it slower. Report how many the library offered, how
     many went in and why each of the others did not. (The user, 2026-12-12.)
   - Short of the target frame rate on the console: when a console test shows the game below its target frame rate,
     write new hand-written natives too (the grafted ones count), from that console profile and past optimising-
     functions.md's gate, for the hot functions of the game thread that limits the frame, until at least 10 % of that
     thread's CPU time on the console is in native functions: `python tools\profile_by_thread.py PROFILE ELF`, that
     thread's samples in the hand-written natives (hand.txt's functions) against all of its samples. Each one verified
     as above and kept only after a console A/B; measure the share again from a new console profile after each batch.
     (The user, 2026-12-11.)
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
     - The indirect calls, refilled: a census (step 6 a's --banjo_diag_indirect_census) of the build that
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
8. Smaller game files, if the last release has not done them: the movies to H.265 and the audio to Opus
   (docs/media-compression.md, all of it, before any code). Each re-encode is a stand-in, NAME.x, that the SDK shows to
   the game as NAME: the same size, every header, index and table byte as the game reads it, only the picture or sound
   data replaced (ASF movies are rewritten instead: section 1). It changes the picture and the sound: an option for me,
   ticked by default in the installer.
   - Measure first (the files by kind and size), and keep the guide's order and rules: the movies, raw PCM music,
     compressed audio (XMA, ADX), then LZ4 / ZXC packing of what compresses; the 95 % and 5 % rules, not smaller means
     not changed, small files plain, default.xex (and .xexp) never packed, re-encoded movies ZXC-packed (my rule).
   - The runtime: the base reads every stand-in kind (section 9); the movie hook is each game's, from the port whose
     container matches (section 5's "Container by container" and section 9's table), with the decode at priority
     0x2C, read-ahead on a libnx thread, and nxvideo's VIC copy and clocks kept. Where the original project already
     has its own media code, check it against the base's readers.
   - Make each kind on the PC for a test into a copy of the game folder (never pack a linked folder in place; never
     leave a plain NAME beside its stand-in); test on the PC (libopus-0.dll beside renut.exe), in Ryujinx with the
     software decoder (no H.265 NVDEC there), and on the console for the real decode (rr6-nx: about 5.4 ms of NVDEC a
     frame); watch every movie and listen to a sample of the sounds, loops and seeks included.
   - The installer's part (game.json's movies and audio, the writers of the matching port, its output equal to the PC
     tools' byte for byte): list it with step 10's installer list; change nothing there in this session. Game data is
     never committed, uploaded or shared. Record each kind's size before and after, and the decode's cost.
9. PGO + LTO: the original project's profile does not fit the new code (and a compile-time switch from step 6 needs a
   new one too). Leave the tree ready for an instrumented build and my console session (building.md), and say so.
   Before a release goes on GitHub, remind me of this step (Rules).
   The instrumented and the optimised build need their sources at the same path (docs\building.md, section 4): built on
   another PC or in another folder, the profile is dropped without a word. Run tools\pgo_profile_check.py on the
   optimised build.
10. A package for my console, built and checked in Ryujinx:
   - the NRO in the same folder and under the same name as the last release (<PLAYER_FILES>), so a player's install
     keeps working
   - the toml with the shipped settings (prototype_report_seconds = 0 for players: no 10 s report, which the game
     thread builds), a play toml with the diagnostics off, an A/B toml with 30 s halves and a
     do-nothing control target
   - the ELF and a source snapshot, so a console profile maps to source lines
   - notes on what to test on the console (the last release against the rebased build, ABBA order) and how to turn on
     a profile
   The web installer (<PORT_INSTALLER>): list what it needs for the rebased build (the base's installer,
   <INSTALLER_DIR>, takes several games through game.json, title updates, and .lz4b packs, so the port could move onto
   it); change nothing there in this session.
11. Fixes that are not the game's own (an SDK bug, a renderer fault any game could hit, a faster exact form, a census
   finding that applies to all games, general work of list c): write a handoff for the ultimate base (a patch against
   <BASE_DIR> and a note: what, why, how it was tested, its key and default) in <WORKTREE>\out, and name it in the final
   report.

Rules
- Pixel-identical by default: the rebased build draws what the last release draws. Anything that changes the picture
  is a separate config and my decision.
- Not-exact forms only with their census done and written down; never on by guesswork. A form whose census counts is
  off until I decide, with the sites in the notes.
- The console decides performance. The PC and the emulator are proxies: record their numbers as such. Never compare
  load times or frame rates between emulator runs. A change the PC shows doing less work is a candidate, not a gain,
  until its console A/B (ssasr-nx's N18 took a tagged draw from 22 chunks to 13.6 and gained nothing there).
- Remove work, do not move it to another thread or core.
- The PC is shared with other port sessions. One Ryujinx run at a time, only when none runs (tools\run_ryujinx.ps1
  refuses to start beside another; never stop Ryujinx by name, only your own run's process). Check free commit memory
  (8 GB or more) before a run, and restore the emulator SD's toml after each run. Never run two builds, never build
  during an emulator run, never edit sources while a build compiles. A compile that runs out of memory beside another
  session's build: run it again with JOBS=6.
- Check disk space before code generation, builds and packages. If the disk is full, stop and tell me; do not delete
  anything outside this port's own folders.
- TOML: a key appended at the end of a file lands in its last table ([input_p2]); put top-level keys above the first
  table.
- A release on GitHub: when I ask for a release build to go on GitHub (a tagged release, its NRO, its installer
  page), first remind me to ask you for PGO + LTO (step 9), which makes the build much faster on the console, and
  wait for my answer. Ship a build without it only if I say so after the reminder.
- No downloads, no system or firewall setting changes, no git push without my say. Never commit a manifest with local
  paths in it, or anything from the game. Before anything is published, check it for personal details (names, email
  addresses, home or user paths, home-network addresses): commits use my GitHub noreply address.
- Bash heredocs mangle backslashes: write files with the editor tools.
- Credit Renut's renderer (its author permits reuse in my ports), reNut (masterspike52), the ultimate base and the
  ports whose fixes it carries (its README, THIRD_PARTY_NOTICES.md and docs\ultimate-fixes.md name them), and everything
  the original project's THIRD_PARTY_NOTICES.md credits for the parts grafted. GPL-3.0 where the sources are.
- Keep docs\ultimate-rebase-plan.md, docs\<SHORT>-ultimate-notes.md, docs\<SHORT>-near-exact.md and a progress log
  current as you go, so the final summary is accurate.

When done, report:
- the base commit the branch is at, that it is the base's newest, and the result of the check above: every commit taken, and
  each file of the base that differs, with its reason
- what works on the PC, in the emulator, and in the package, against the last release
- the inventory's outcome: what was grafted from the original project, what the base already had (in which form), what
  was left behind and why
- how the modules are generated and post-processed, if there is more than one
- each census: its numbers, the sites, the verdict, and which not-exact forms the build has on
- the media step (step 8): each kind's size before and after, the decode's cost, what the installer needs
- what was measured, and how (no console numbers unless I gave the word for a console run)
- what is next, with the console steps (the A/B of the rebased build against the last release, the cleared forms, PGO)
- the fixes handed off for the ultimate base
- anything that needs my decision
```
