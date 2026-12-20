# The shader variant predictor and the compressed DKSH cache

A guide for any port of the base and for its web installer (renut_nx_ultimate_installer). From ssasr-nx's write-up of
2026-12-02 (its session, at the user's word: "Write a guide on how to use the shader predictor + shader dictionary
compression and send it off for the ultimate base and ultimate base web installer to implement"), reviewed and merged
here as base ports 509 and 510 and the installer's matching commit. Where the base or its template differs from
ssasr-nx's tree, this page says so; the review notes are at the end.

Two independent features, shipped together in ssasr-nx 1.0.2 (github.com/ChanseyIsTheBest/ssasr-nx, tag v1.0.2) and
its installer:

1. **The variant predictor.** From a short play's pipeline list (one race was enough for ssasr-nx), the pipelines the
   rest of the game will ask for, compiled offline on the PC or in the installer's page, so the console compiles almost
   nothing. Plus copies for every internal resolution from 360p to 1080p and for a mid-session dock or undock.
2. **The compressed DKSH cache (version 2).** Every compiled variant is one zstd frame made against a dictionary
   trained on DKSH, unpacked by the NRO when its pipeline is built. About 6x smaller on the SD card.

## What was measured

ssasr-nx (Sonic & SEGA All-Stars Racing), on its console and PC:

- Over 25 courses, about 92 % of each course's new stage variants were on pixel shaders no earlier race drew, not new
  constants on known ones. So the work is guessing an unseen shader's draws, which the shaders' own data (fetch masks,
  float constant registers, GLSL) makes possible.
- One race on Ocean Ruin (1,240 pipeline records, 18 % of the known game's stage variants) plus the predictor: 90 % of
  the known game at 33,904 variants compiled (about 503 MB raw), 95 % at 39,744, 99 % at 72,246; all predictions
  together reach 99.2 %. "The known game" is everything ssasr-nx recorded (Sonic on 25 courses, five racers on five, a
  dock switch).
- Resolutions: console races at 720p and at 1080p (1920x1080 in handheld) asked only for variants in the predicted set
  with the resolution copies (929 of 929, 975 of 975; without the copies 132 and 190 were missing).
- Compression: 78,015 variants, 1,015 MB -> 162 MB (6.2x at zstd 19 with a 128 KB dictionary; 3.6x without one). The
  page compresses at about 9.5 ms a variant in wasm. On the console, 3,075 records unpacked in a race took 247 ms in
  all (about 0.1 ms each), none failed. ssasr-nx 1.0.2 (PGO+LTO) on the page's own 99 % files ran Sunshine Tour at
  58-60 fps.
- The installer's levels (the recorded list plus predictions from every recorded race, docked, every height, the
  shipped configuration only): 95 % = 84,295 variants (164 MB on the card), 99 % = 111,677 (201 MB). ssasr-nx 1.0.1
  shipped 70,007 at about 1 GB.

Beautiful Katamari, in the base (2026-12-02, the review's checks):

- Its emulator cache (1,135 variants, 6.58 MB) as version 2 with a dictionary trained on it: 0.95 MB (6.9x, the
  128 KB dictionary included); read back identical by the tools; the installer's own writer (lib/variants.js with
  wasm/zstd) made an identical cache. The NRO's reader, on that cache in Ryujinx (240 s, into a new game's opening):
  145 records unpacked in 12 ms in all, none failed, 0 errors, the picture as before.
- The predictor on its emulator list (1,061 records, 27 of 57 pixel shaders drawn): 1,799 pipelines predicted in
  11 s; with the list, `--shipped-only --code-copy 4:6 --res-copies --res-odd-heights`: 4,169 pipelines, 1,282 stage
  variants (the emulator's cache holds 1,135). Not yet calibrated against a wider Katamari list.

## Part 1: the base

### Files

- `tools/deko3d_variant_predict.py` (new; port 509): the predictor. It reads a sample list with
  `read_list(..., primary_only=True)`, the shader table source (`shader_cache_*.cpp`: textureFetchMask,
  floatConstants) and the GLSL folder, and writes one predicted pipeline a line: `vs HASH ps HASH score=S id=value ...`
  (read_list's ids, with the flags -1..-3). The model, in full in the file's header:
  - Each record is split into the draw's state (STATE: the flags, 901, 903, 909, 910, 924-929, 975-977, 990, 1360,
    1378, 1403-1409, plus a 1x or scaled context, bit 31 of 926) and its fetch slots' words (`slot_fields`: bit r of
    926 / 934 / 935 / 936 / 1401 / 1402, the conversion words 950+r / 958+r / 966+r for r < 8 and 1300+r / 1316+r /
    1332+r for 8 <= r < 16, the three scale nibbles of 1350-1355).
  - An unseen pixel shader gets the states of its 10 nearest drawn shaders (Jaccard of the float constant registers,
    plus fetch-mask equality and overlap), each from the nearest that has it, moved onto its own fetch mask (slots it
    does not sample emptied; slots the template lacked filled with the slot's most common words in that context). Its
    score is the state's share of the similarity-weighted votes. The sample's 8 most common states are added at a
    quarter of their share.
  - The vertex shader is the template's if it writes every input the pixel shader reads and none as a constant zero
    (constant 906 is in no recorded pairing); else the first that does among the neighbours', the sample's, then
    every vertex shader.
  - Every vertex shader is paired with the pixel input sets it can feed (905), most common first (24 groups), its
    words its own or its nearest drawn vertex shader's.
  - Every record also gets its bare twin (the key before the draw's spec words: -1..-3, 901, 929).
- `tools/deko3d_variant_cache.py` (ports 509 and 510):
  - `read_list(path, blend_skip_on, alpha_guess, primary_only=False)`: primary_only keeps each record's own pipeline,
    none of the A/B halves, guesses or generic pipelines read_list adds after it.
  - `--predicted FILE` (repeatable) and `--predicted-min-score S`: the predictor's pipelines, compiled with the lists'
    own; they get only config_specs' first variant (the shipped configuration's).
  - `--shipped-only`: the lists the same way (no A/B halves, no configuration alternates, no generic tails: see the
    review notes).
  - `--res-copies`, `--res-odd-heights` and `res_copies()`: see "Resolutions" below.
  - `--raw-inputs LIST` (repeatable; pgr3-nx, 2026-12-15, for `pgr3_gpu_raw_vertex_inputs`): constants 1430 + location and 1470 + n come from the
    vertex layout, which the key does not hold. They are worked out from a list the current build wrote and given to every pipeline with the same
    vertex shader, predicted ones too. A list from before the packed vertices has other layouts: use it for `--list` only.
  - `--generic` with `--shipped-only`: the versions the game draws with while a pipeline's own is compiled. Without them each one is a wait.
  - `--dksh-dict FILE` and `--dksh-level N` (19): write a version 2 cache. `read_cache` reads both versions (frames
    unpacked: the entries are DKSH either way, so `--merge` and the append tools work unchanged); `write_cache()`.
    Needs Python 3.14 (`compression.zstd`; the base's tools already use C:\Python314).
- `tools/deko3d_dksh_dict.py` (new; port 510): trains the dictionary on a DKSH cache's own variants (4,000 samples,
  128 KB) and prints the ratio on 2,000 others.
- `app/src/renut_engine/gpu/banjo_renut_deko3d.cpp` (port 510): the NRO's version 2 reader.
  - The file: `"BDKC"`, u32 version (1 or 2), the 16-byte tag, then in version 2 a u32 dictionary size and the
    dictionary (8 bytes to 4 MB). Records follow (`c.records_at`): u64 key, u32 size, then the data, a DKSH ("DKSH") or
    one zstd frame (`0xFD2FB528`), told apart by the first word (`RecordMagicOk`: DKSH at least 64 bytes, a frame at
    least 16).
  - `LoadCache` makes the `ZSTD_DDict` and `ZSTD_DCtx`; the index (.idx) and the walk accept both record kinds.
  - The cache read callback unpacks a frame (`ZSTD_getFrameContentSize`, `ZSTD_decompress_usingDDict`, under the
    cache's lock), checks the DKSH magic and counts what it unpacked, with the bytes and the time (the deko3d stats
    line: "N unpacked (X MB in Y ms)"). A frame that fails is logged, dropped from the index and compiled again.
  - The console's own records (a run's compiles) are written raw in either version: its CPU never compresses. A
    version 1 cache reads as before, and a fresh cache is version 1.
- `tools/switch_remote.py` (port 510): `raw touchCancel` (tried on a stuck HOME menu; it did not help there).

### Resolutions (--res-copies)

The rule comes from render/surfaces.cpp `CodeForHeightLocked`: 720 lines take scale code 0 (1x), 1080 lines code 2
(3/2, not an exact code: no scale nibble), and every other height code 4 or 6 (the handheld and docked codes), whose
variants do not depend on the height except through the texel step words. So each pipeline with a fetch at code 4 or 6
is also made as:

- 720 lines: those nibbles as code 0, and bit 31 of 926 (the draw at 1x) for every draw whose fetches are then all
  code 0. Every draw with only code-0 fetches also gets the bit-31 copy (at 720 every target is 1x); the first form
  missed 23 variants on ssasr-nx's console, all of this kind.
- 1080 lines: those nibbles left out.
- `--res-odd-heights`: the scaled fetches' texel step bits (1401 bit r for the 2D word, 1402 for the 3D one) cleared,
  for the heights where plume's `Deko3DTexelStepSize` cannot know the size: for the targets' sizes (`RenderScale::Size`
  of 1280x720 and its halvings) only 480, 640 and 641 lines, and odd guest sizes at 38 heights in 360-1080 (576 the
  only multiple of 9). The rule is in the `--res-copies` comment.

A port whose renderer lacks these constants gets no copies (nothing to change). A port with other scale rules adjusts
`res_copies()`.

### Using it on a port

1. **Record a sample.** One level or race of the game (or more) on the console with a separate list file, so the
   shipped list is untouched: the player's toml plus `renut_pipeline_list = "pipeline_list_sample.bin"`; fetch it. For
   the installer use every recorded session instead (the best sample there is).
2. **Predict.**
   `python tools/deko3d_variant_predict.py --sample LIST [--sample LIST2] --table out/deko3d_shaders/shader_cache_deko3d.cpp --glsl out/deko3d_shaders/glsl_opt --out predicted.txt`
   (options: `--min-score`, `--vs-pairings 24`, `--neighbours 10`, `--no-extra-for-seen`).
3. **Calibrate the score cuts for the game.** ssasr-nx's are 95 %: 0.0908 and 99 %: 0.0063, read off its Ocean Ruin
   curve; they are not universal. Record two samples (a short one and a wider one, or the full list cut into its
   sessions), then `tools/predict_curve.py --sample SHORT --truth WIDE [--truth ...]` prints the variants and MB needed
   for 80-99 % of the truth and the score at each. `tools/res_check.py LIST...` checks a session at another height
   against the set with and without the resolution copies. Both are ssasr-nx's scratch tools with its paths at the top:
   set them for the port first.
4. **Train the dictionary** once per cache tag (the uam version and flags). A DKSH dictionary is not game-specific in
   content, but train it on the port's own cache:
   `python tools/deko3d_dksh_dict.py <a DKSH cache> out/deko3d_shaders.dict`
5. **Compile on the PC** (the card's cache, for a test):
   `python tools/deko3d_variant_cache.py --list LIST --predicted predicted.txt --predicted-min-score S --shipped-only --code-copy 4:6 --res-copies --res-odd-heights --dksh-dict out/deko3d_shaders.dict --glsl out/deko3d_shaders/glsl_opt --out deko3d_shaders.bin`
   (`--dry-run` counts first). The PC cache's keys are the FNV of the native GLSL, so it goes with the native package.

## Part 2: the web installer

### Files

The installer's commit brings ssasr-nx-installer's 1.0.2 work and the two earlier pieces it builds on (the GLSL
package compressed against a dictionary, with `lib/zstd.js` and `wasm/zstd`, and `--variant-arg`). ssasr-nx's guide
calls the zstd packer "already in the template"; it was only in ssasr-nx-installer until this merge.

- `tools/make_release.py`: `--predicted FILE`; `--coverage NAME:MIN_SCORE` (repeatable: the first level is
  `variants.txt`, each further level's `variants_NAME.txt` holds only what it adds, and the manifest gets
  `build.coverage = [{name, file, min_score, sha256, variants, total, card_bytes}]`); `--variant-bytes` (the page's
  size estimate; ssasr-nx's means are 13,645 raw and 2,190 compressed); `--dksh-dict FILE` (copied to
  `release/deko3d_shaders.dict`, `build.dksh_dict_sha256`, `build.dksh_level`); `--glsl-dict FILE`
  (`release/deko3d_glsl.dict`, `build.glsl_dict_sha256`); and `--variant-arg` for the port's tool (pass
  `--shipped-only`, `--code-copy 4:6`, `--res-copies`, `--res-odd-heights`).
- `lib/pool.js`: `workerPool().broadcast(message)` (one message to every worker, resolved when all answer) and
  `uamCompile(pool).setPack(dict, level)`.
- `uam_worker.js`, `test/uam_worker_node.mjs`: `{ id, pack: { dict, level } }` loads wasm/zstd and `zstdPacker`; then
  each DKSH is answered as one zstd frame (raw where the frame would not be smaller).
- `lib/variants.js`: `writeCache(entries, dict = null)` writes version 2 with a dictionary.
- `lib/build.js`: `compileVariants(jobs, compile, parallel, progress, dict = null)`; the GLSL package compressed when
  the release has a GLSL dictionary.
- `lib/install.js`: the levels up to the player's `options.coverage` (variants.txt plus each further file, fetched by
  its SHA-256); the dictionary fetched and given to the workers when `build.dksh_dict_sha256` is set; the reference
  check against the chosen level's (`build.coverage[i].deko3d_shaders_sha256` for a further level, else the build's);
  logs "Shader coverage: ..." and "The shader variants compressed: N MB". Also a title update's game_root files (its
  default.xexp) kept out of the game folder's copy and put in the folder index.
- `index.html` (`#coverage-row`, `#coverage-choices`, `.coverage` CSS) and `app.js` (radio buttons from
  `manifest.builds[0].coverage`, the first chosen and labelled "recommended", disabled with the compile unticked;
  `options.coverage` to the worker).
- `test/full_node.mjs`: `--coverage=NAME`; `--reference` writes that level's cache hash into its coverage entry.
- `test/check_zip.py`: a further level's cache passes as that level's reference. `test/check_release.py`: checks the
  dictionaries and the further levels' files too.

### Releasing a port with it

```
python tools/make_release.py --port <port> --nro <NRO> --game <game> --records <records.json> \
    --pipeline-list <the recorded list> --version X --update <update> --glsl <port>/out/deko3d_shaders/glsl_opt \
    --glsl-dict <glsl dict> --variant-arg=--shipped-only --variant-arg=--code-copy --variant-arg=4:6 \
    --variant-arg=--res-copies --variant-arg=--res-odd-heights \
    --predicted <predicted from every recorded session> --coverage 95:<score> --coverage 99:<score> \
    --dksh-dict <port>/out/deko3d_shaders.dict
node test/full_node.mjs <game> <out.zip> [--dlc=...] --update=... --native-glsl=... --reference              # level 1
node test/full_node.mjs <game> <out.zip> [--dlc=...] --update=... --native-glsl=... --reference --coverage=99  # level 2
python test/check_zip.py <out.zip> <game> <update>
python test/check_release.py            (after the commit; then with the live URL after the push)
```

**The NRO must have the version 2 reader (base port 510) before a release's page compresses.** An older NRO's
`LoadCache` checks only "BDKC" and the tag, not the version: it walks from byte 24 into the dictionary, finds no whole
record and cuts the file to its head (the cache lost; the variants then compile on the console again). So the NRO and
the page's compression ship in the same release, and the installer always writes its own NRO beside the cache. A
release without `--dksh-dict` writes version 1 as before; a release without `--coverage` has one variants.txt and no
choice on the page.

## Pitfalls seen

- **The page's cache goes with the page's GLSL package.** The keys are the FNV of each variant's exact text, and the
  page's translator (DXC v2025.1) differs from the native build's for many shaders (ssasr-nx: 2,202 of 5,980). The
  page's cache with the card's native `deko3d_glsl.bin` compiled 451 variants in menus alone. An install writes both; a
  test must use both files from full_node's zip.
- **The first boot with a new cache** walks it and writes its .idx (3.4 s for 78,015 records) and loads slowly: a
  scripted console run pressed through the title before it was up. Retry, or wait for the title screen.
- **A tapped drive longer than a race** (`DRIVE_TAP=B`, the game's A) kept tapping after the finish, into the shop.
  Keep tapped drives shorter than the session.
- **The score cuts and the coverage names are ssasr-nx's.** Re-measure per game (Part 1 step 3), and name the levels
  by what they measured.
- **Python 3.14** for `compression.zstd` (the PC tools); the page uses wasm/zstd.
- **The bare twins.** ssasr-nx's renderer records each pipeline key before its spec words; a renderer that does not
  gets harmless extra predictions.

## Review notes (the base, 2026-12-02)

- **The constant ids need no mapping in the base.** The predictor's slot fields and `res_copies()` use ssasr-nx's ids
  1300-1409 and sasrt-nx's 926 / 934-936 / 950-973. The base took those words as ssasr-nx allocated them (ports 461,
  462 and 478), so they match. A fork that allocated other ids changes `slot_fields`, `conv_ids`, `SLOT_BITS`,
  `STATE` and `res_copies` to match render/draw.cpp `SasrtSpecWordsOf` and `read_list`.
- **`--shipped-only` drops the generic tails too.** `primary_only` returns before read_list's A/B halves, its
  configuration alternates and the generic pipelines (the tail, and dmc_devil-nx's `GENERIC_TARGETS` form) a
  specialised key draws with until its own pipeline is built. ssasr-nx's console found nothing missing with its NRO,
  but a port whose NRO draws with the generic pipeline first will compile those generics on the console. Check the
  console's own records after a session before relying on it, and leave `--shipped-only` off if they are generics.
- **The dictionary tool's ratio needs 6,000 variants.** With fewer (Katamari has 1,135), `deko3d_dksh_dict.py` trains
  on every variant and measures on the same ones: it printed 8.1x where the real file is 6.9x. Measure on the written
  cache.
- **The cache tag is unchanged** (`uam110-sw8-bnx4`; `bnx5` since port 521's uam patch 9, `bnx6` since port 535's uam patch 10): a version 2 cache is told apart only by its version word, which
  older NROs do not read (the bold warning above). The installer writes its own NRO beside the cache, so a release
  made from a base before port 510 must not pass `--dksh-dict`.
- **The base NRO already reads the page's compressed GLSL package** (banjo-nx's version 2 package with a dictionary,
  OpenInstalled), so the GLSL compression the merge brings to the template works with base ports as they are.
- **Not checked here:** a calibration of the score cuts for any base game, and a full installer release with
  coverage levels (ssasr-nx-installer's 1.0.2 is the one made so far).
