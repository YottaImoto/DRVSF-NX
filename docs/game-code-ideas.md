# Game-code ideas (renut-ultimate, from 2026-12-09)

The user's goal (2026-12-09): about 25 % less time in the game's own code (the generated code and the machine copies),
from many small universal ideas: about 223 of about 0.1 % each ((1 - 0.001)^223 = 0.80). No hand-written natives, no
game-specific code, nothing on the render thread or the GPU. Each idea is exact (the 360's results, as the generated
code already gives them) and has its own switch; OFF gives the form before.

## Method

- Where the time goes: the 1,387 hot functions of `app/src/cpu/hot/localized_bulk.txt` (every function with console
  samples), which the Switch build runs as in-place machine copies (port 81). Their compiled code is read from the
  Switch ELF (objdump) and weighted by each function's console samples.
- A static proxy screens each idea before a console run: the 12 copy shards and `banjo_hot_guest.cpp` compiled with
  the Switch build's own command, each hot function's instructions counted and weighted by its samples. A form that
  adds instructions on the hot paths is dropped or reworked. The proxy cannot see scheduling or cache effects, so it
  only filters.
- Snippets of generated code are compiled alone with the real `renut_pch.h` and the Switch flags to compare forms
  instruction by instruction.
- Exactness: the PC guard and verify runs (the copies against the original statements; the forwarding checks against
  the real loads), Ryujinx runs, and the tests under `tools/tests`.
- Performance: a batch of about 20 ideas at a time (one idea is below the console's 1-2 % spread), the batch's build
  against the build before it in the same console session (ABBA order), game-thread time from the 10 s lines. Every
  batch changes the generated code, so a release build needs a fresh PGO profile afterwards.

## Batch 1: 100 ideas (the user, 2026-12-09: "I'd prefer if the first batch has 50 ideas", then "once you finish the first 50 ideas I want you to do another batch of 50 ideas for a total of 100 for the first batch before you test on console make sure you refill ideas that are bad/don't work"; a dropped idea is replaced)

Status: **in** (implemented, switch and test), **todo**, **dropped -> replaced by N**. Size: S small, M medium, L large
(the user: "it's OK to do large difficult long ideas"). Source: where the idea was written down first (blur-nx's #NNN /
VS-NN, sasrt-nx's CM20 #N, ssasr-nx's CNN), or "here".

| # | Idea | Size | Source | Status |
|---|---|---|---|---|
| 4 | Card runs in the hand-picked copies | S | here | in |
| 5 | The dispatch table read base-relative | S | here | in |
| 6 | Call reloads on by default | S | ssasr-nx M16 | in |
| 8 | Stores through a function's frame pointer are stack stores | S | here (blur-nx VS-13's D-form part) | in |
| 10 | A card run's test as one shifted compare, the page change out of line | S | here | in |
| 11 | One card run across the members taking registers by reference | M | blur-nx VS-17 | in |
| 13 | Two-register stack bases (`ea = (r11 + r12) & ~0xF`, r12 = r1 - N): no card | S | blur-nx VS-13 | in |
| 15 | A store group spanning less than a page marks one card (Renut counts page P+1 written when card P is zero) | S | here | in |
| 16 | Card runs in the generated tree (the functions with no copy) | M | here | in |
| 18 | The hot flags the copies read through the GOT declared hidden on the Switch (one adrp + load, no pointer load) | S | here | in |
| 20 | No stub branch in front of an in-place copy (sub_X = `b` to its clone) | S | blur-nx #217 | in |
| 23 | The callers of the copies become copies from a lower PGO share (0.01 %: 35 functions), so the copy joins their closure | M | blur-nx #238 | in |
| 24 | The bulk list from the 1.0.2 console PGO run's counts as well as the samples (tools/pgo_activity.py maps each .gcda record to its function by GCC's profile_id: no .gcno; 29 functions, 24.5 % of the run's arc activity, sub_826A13D8 alone 12 %) | M | blur-nx #242 | in |
| 25 | The copies the 1.0.2 console PGO run never entered (292 of 1,499) stay out of .text.hot (idea 60 places only the ones that run) | S | sasrt-nx (a current profile) | in |
| 27 | Bigger closures (24,000 lines, members 4,800) for the busiest copies whose closure grows with them (4: sub_822889D8, 1.7 % of the PGO run, from 1 member to 12) | S | blur-nx #177 | in |
| 41 | The stack pointer's update forms write the whole register (`r1.u64 = ea`, zero-extended: r1's high half is always zero): no bit-field insert in a register, no 4-byte store into ctx.r1 that the callee's 8-byte load cannot take forwarded (31,959 sites) | M | blur-nx #139 | in |
| 51 | Unused return values dropped (r3 written back only where a caller reads it) | M | ssasr-nx C54 | in |
| 55 | The card mark's page test with "no run" as page 0 and the first range's upper bound dropped (pages are 20 bits): two instructions fewer per mark, no table load | S | here | in |
| 56 | The dispatch range test as an encodable immediate (cmp w, #0x810, lsl #12), the table's reservation padded with null entries up to it: no mov / movk at each indirect call | M | here | in |
| 57 | A merged unaligned vector store (stvlx + stvrx) marks one card, not two (card P covers P+1) | S | blur-nx VS-16 | in |
| 58 | A root keeps as its own locals the registers its by-reference members need at two or more call sites (no context temporary at each call; 5,926 temporaries in the hot copies, 2,134 of them vectors) | M | here | in |
| 59 | The C runtime's memcpy / memset found by their code for the inline constant-size calls (Katamari's 335 calls of 1-64 bytes were never inline: the pass knew N&B's addresses only) | S | here | in |
| 60 | Every in-place copy in .text.hot (together, not among ~60 MB of cold generated code) | S | here (blur-nx #211) | in |
| 62 | Indirect-call promotions for this game from a PC census (407 sites, 83.5 % of 1.74 billion calls; the list was empty) | S | blur-nx CG-06 method | in |
| 63 | The 518 bctr tail calls through a function pointer tagged like the bctrl sites: the census, the one-entry site cache and promotions for them too (the top hot function, 82288400, is one) | S | here | in |
| 64 | Constant-size memcpy / memset inline up to 256 bytes (rex/ppc/memcalls.h: up to sixteen 16-byte chunks, every load before every store; 570 calls inline here instead of 335) | S | here | in |
| 65 | The card group store through the groups' base and index, the card's zero ordered by a volatile store instead of an "m" operand: two adds fewer per mark (copies, hand natives, generated tree) | S | here | in |
| 66 | Promoted targets keep the exit bound of a function entered through a pointer (reg_liveness.py): the 407 promotions had made 219 functions read as live in every register after their return; 236 copies write back fewer volatile registers | S | here | in |
| 67 | The non-copy generated functions the 1.0.2 console PGO run entered declared hot (hot_layout.py --make-list-pgo: 1,865 functions, 99.9 % of their activity), so the linker gathers them; the list was empty | S | here | in |
| 68 | Functions entered only through pointers (no direct or tail caller): ctr, xer and the volatile CR fields (cr0, cr1, cr5-cr7) not written back at a copy's return, the convention's exit bound as for r0 and r5-r12 (the hottest copy loaded and stored four of them around its tail call) | M | here | in |
| 69 | blur-nx's CG-11 rule for a copy's real calls too: no card flush before a direct call whose callee's tree cannot synchronise | S | here (blur-nx CG-11) | in |
| 70 | The copies' card mark out of line and cold, a flush with no run pending one test (static weighted -12.6 % in the copies' proxy) | S | here | in |
| 71 | app/config/hot_edges.txt from the 1.0.2 console PGO run: the busy leaves of 13-128 instructions copied into their callers' files (342 edges, 24 leaves; inline_leaves.py --hot), the list was empty | S | here (banjo-nx's proposal 7) | in |
| 72 | The polymorphic indirect call sites of the PC census (39 sites, 13.5 % of the indirect calls; the busiest target under half) without the one-entry site cache, whose compare they pay at nearly every call | S | here (blur-nx CG-08) | in |
| 73 | blur-nx's CG-11 rule in the generated tree's card runs: no flush before a direct call of one of the 10,180 functions whose tree cannot synchronise (a whole-tree analysis in gen_card_runs.py); a promoted call judged by its target, its fallback flushes | S | here (blur-nx CG-11) | in |
| 74 | The indirect-call promotions and the no-cache list made again from a census of the build that has idea 62's: 600 s of title and attract demos (361 million indirect calls) plus the menu runs. A promoted site's hits never reach the census, so the lists are merged, not replaced: every old promotion stays, a site the census shows gets its miss targets chained after its own (three at most), and 700 sites only it shows are added (1,107 in all, the tail sites of idea 63 among them: sub_82275268's site 1002 sends 94 % of its 40 million calls to sub_822752F0); the no-cache list takes the union (47 sites) | M | here (ideas 62, 63, 72) | in |
| 75 | A generated function with one carded store inside a loop takes the card runs too (957 more functions) | S | here | in |
| 77 | A store to a constant address (lis / addi / ori on its straight line) on a page Renut never reads keeps no card: the game's globals in the image's data (4,173 stores) | S | here | in |
| 78 | The guest compare-and-swap's relaxed form (its key's default) without its run-time test: no flag load and branch at every compare-and-swap | S | here | in |
| 79 | The guest fences' split forms (their key's default) without their run-time test: no load of g_rex_guest_fence_full (through the GOT: it had no hidden declaration) and branch at every lwsync and eieio | S | here | in |
| 80 | The 96 busiest copies of the 1.0.2 PGO run all in shard 0, so the code that runs most lies together in one object's .text.hot (and GCC may inline across them) | S | here | in |
| 81 | After a copy's real direct call of a function the strict r1 proof shows preserving r1 (no hook), r1 is not loaded back (211 calls) | S | here | in |
| 82 | Time-base reads (mftb) admitted into copies as the atomics are, the guard's stop in front: the game's QueryPerformanceCounter (4 % of the PGO run's arc activity) joins its callers' closures instead of a real call | M | here | in |
| 83 | Float copies (lfs then stfs) keep a signalling NaN's bits, as the Xenon's pair does: blur-nx's near-exact #1 on by default alone, by the user's closer-to-the-360 rule (QuietSingleBits the identity at 14,472 copies; -0.7 to -0.95 % instructions per generated file) | S | blur-nx #1 | in |
| 85 | The inline leaf copies (inl_sub_X) take the generated tree's card runs too: a leaf with two carded stores keeps one run, flushed at its returns, also where GCC inlines it into a caller (1,045 leaf copies) | S | here | in |
| 86 | A stfd's double stored from the vector unit (rev64, str d: no fmov to an integer register), blur-nx #231's store counterpart; not where the register was just set as an integer (a conversion through the stack): 1,108 genuine stores (2,907 more are dead saves of a constant) | S | here (blur-nx #231) | in |
| 87 | rex::ppc::FloatToBigEndian swaps the register the value is in (an asm rev32; a constant takes the integer immediate): the lane form made GCC clear the upper lanes first (fmov s, s / dup), so every vector-unit single store (blur-nx M-23's F32ANY forms) took as many instructions as the integer form | S | here (blur-nx M-23) | in |
| 88 | A plain conversion's stfs (temp.f32 = float(fN); store of temp.u32) stored from the vector unit (fcvt; rev32; str s): no fmov to an integer register; not where temp is read again (a forwarded load) | S | here (blur-nx M-23) | in |
| 89 | The CR fields and CTR in the whole-program liveness (tools/reg_liveness.py): compares, record forms, conditional branches and returns, bdnz, bctr, mtctr, the CR logic and move forms; the copies drop the write-backs and direct-call hand-overs of those no caller or callee reads (idea 68 covered functions entered through a pointer only; the hottest copy, a table dispatcher with two direct callers, kept four of each) | L | here | in |
| 91 | Indirect calls and calls into hooks or imports hand over no volatile CR field (cr0, cr5-cr7) or CTR: their targets follow the convention, checked per game by a settled assumption over every pointer-reached and hooked function's upward-exposed reads (Beautiful Katamari: cr0, cr5, cr6, cr7, ctr hold; cr1 is read by one cror's partial write). With it the analysis counts setjmp / longjmp as reading no CR field or CTR (longjmp discards them; setjmp's snapshot needs only what is live after it) and knows nand (it read everything) | M | here (sasrt-nx stage 1d) | in |
| 92 | Stores into the stack through a pointer other than r1 keep no card: a whole-program must-analysis of stack-derived registers (r1 plus constants through addi / mr / update forms, and argument registers every direct caller fills with a stack address, a greatest fixpoint) marks their base REX_SD(...), which store_cards.py takes as the stack (9 % of the carded stores in Beautiful Katamari, 3.6 % weighted in sampled functions; a stack store between two heap stores no longer switches the card run away and back) | M | here (blur-nx #215) | in |
| 93 | Every link-register write-back proven to store the value ctx.lr already holds compiles to nothing (REX_LR_WRITE_SAME: the epilogue's slot reload and the store to ctx.lr go), for all proven sites before the copies are made, not cpu_aggressive D's per-function list after them (empty here). The indirect-call assumption of the proof is checked: it holds when every function reached through a pointer or a hook is itself proven to preserve ctx.lr, otherwise the strict proof is taken (Beautiful Katamari: 92 such functions do not, exception funclets that restore their parent's link register and the C runtime's context and longjmp helpers, so the strict proof: 26,911 functions preserve ctx.lr, 4,815 of 19,019 write-back sites proven). A promoted call's fallback and further targets now count as calls | M | here (banjo-nx's cpu_aggressive D) | in |
| 94 | A callee whose call tree makes an indirect call may come along as a member of a copy (blur-nx #236): the indirect call stays a real call inside it, handed over and taken back as any real call of a copy, and the guard stops there as at the root's real calls; 27 % of the hot copies' real direct calls (weighted) went to callees that make one. Plain indirect calls only: a promoted call keeps M-25's rule (blur-nx parked promoted targets inside closures after guarded boots hung; the first form of this idea let them in through its promoted calls, and was narrowed before any test) | M | here (blur-nx #236) | in |
| 95 | A copy's closure budget spent on the busiest callees first (their activity in the PGO run), not in the order the root's text calls them: in 64 of the 75 hot roots that have both, a real-call callee was busier than one of the members | S | here | in |
| 96 | Kernel imports a copy's member may call: the critical sections (enter, try-enter, leave), the spin locks and the IRQL calls (KfAcquire / KfReleaseSpinLock, KeAcquireSpinLockAtRaisedIrql / KeReleaseSpinLockFromRaisedIrql, KeRaiseIrqlToDpcLevel, KfLowerIrql), KeTlsGetValue / KeTlsSetValue, KeGetCurrentProcessType, and the plain exports KeBugCheckEx (assertion stops), DbgBreakPoint, NtSetEvent / KeSetEvent, KeDelayExecutionThread, RtlNtStatusToDosError, NtAllocate / NtFreeVirtualMemory and RtlInitAnsiString inside a callee's tree no longer keep it out of its root's closure (296 refusals); they are real calls there, as at the root, with the reach their host code has (r3 and r13 read, r3 written; the TLS calls their arguments), which also bounds every copy's hand-over around them | M | here | in |
| 97 | Pure D3D hooks a copy's member may call: a callee whose tree calls one of Renut's pure D3D setters (PURE_HOOK_FAMILIES, whose reach is their arguments and result) no longer stays a real call of its root; the hook is a real call inside the member, as at the root | S | here | in |
| 98 | A callee at least a quarter as busy as its root in the PGO run may bring a call tree of up to four times the member cap into the root's closure (the closure's own cap still holds): 162 callees stayed real calls for being over the cap | S | here | in |
| 99 | A copy's returns without the r1 write-back where the context still holds the value: when the root preserves r1 (the strict proof) and nothing in its copy writes ctx.r1 otherwise (no real call hands it over, no member in the context form takes it), the write-back stores what is there (221 hot copies without a real call wrote r1 back at 315 returns; r1 was a fifth of the hot copies' return write-backs) | S | here | in |
| 100 | The functions app/overrides.toml names (its [functions] table: the code pointers tools/pointer_fixpoint.py found in data or built in code) take the exit bound of functions entered through a pointer: 200 of them wrote back every volatile register at a return, and their callees took that on through their tail positions; the same for app/renut_config.toml's mentions (comments and the generator's lists: a toml calls nothing) | S | here (sasrt-nx stage 1c) | in |
| 101 | A promoted call inside a member's tree with its targets left out (the narrow part of blur-nx's parked M-25): the function joins its root's closure, a target called only through promoted sites stays a real call, as the fallback does; 1,095 callees stay out of closures for a promoted call under them. On since idea 94's guarded PC run (b2verify) booted and played the attract demos without a hang; its own guarded runs follow | M | here (blur-nx M-25) | in |
| 102 | A function no direct call reaches and whose address nothing names takes the convention's exit bound (it is entered, if at all, through a pointer the scans do not see: an exception table's handler, an address computed another way) instead of everything, which its tail-called callees took on; it is checked with the pointer-reached ones for idea 91's entry reads and listed with them for idea 68's exits | S | here (sasrt-nx stage 1c) | in |
| 103 | A hand native's guest call adds no caller to the liveness beyond its guest original's call site (the natives are written from those originals and checked against them): the 23 functions banjo_hand_natives.h names take the exit bound plus their direct sites instead of everything (sub_82275268, called by sub_82277E70's native, made the hot dispatcher chain sub_822752F0 -> sub_822744E8 write r11 back at every return) | S | here | in |
| 104 | A by-reference member's temporary (a register its caller keeps no local for) neither loaded from the context before the call nor stored back after it where the call site's liveness mask (tools/reg_liveness.py) says the callee's tree does not read it before writing it and nothing reads it after the call: 2,597 such temporaries at 486 member calls of the hot copies, mostly volatile float and vector registers a callee uses as scratch (27 at one call in sub_82538628) | S | here | in |
| 105 | A kernel / XAM / CRT import's call reads what its host code reads (tools/import_reads.py: the parameters its definition marshals, integer ones from r3 and float ones from f1 apart; a raw hook's ctx registers, followed into the helpers it hands ctx to; nothing for a stub), plus the non-volatile registers, instead of every argument register: 2,869 of 2,875 exports known (the variadic ones stay unknown). Skippable hand-over register-sites program-wide: general 289,848 to 306,991, float 71,719 to 78,546 | M | here | in |
| 106 | Port 121's call-site hand-over rule (a register the callee's tree does not read before writing it and nothing reads after the call is not stored to the context) at a member's call in the context form and at a hand native's call too, not only at real calls: those carried the hottest hand-overs of the counted session (r1, r3-r10 stored before the native n_827E6F50 in sub_82263390's tree: 5.3 % of the copies' weighted context accesses) | S | here | in |
| 107 | A call of a hooked guest function (written sub_X(ctx, base)) reads what its hooks read (tools/import_reads.py's hook_reads: Renut's typed D3D hooks their marshaled parameters, raw hook bodies their ctx registers and the BANJO_RENUT_YIELD sides they run), plus the guest original's upward-exposed reads (the hooks run it when Renut's renderer is off), plus the non-volatile registers, instead of every argument register: 354 of 368 hooked addresses; skippable general hand-over sites 360,590 to 364,453 | S | here | in |
| 108 | RtlCompareMemoryUlong (source, length, pattern: it counts matching words of guest memory and returns the count) joins idea 96's imports a member may call: 152 callees stayed out of closures for it in pass 3; the listed imports' reach is now checked against tools/import_reads.py's reading of their host code | S | here | in |
| 109 | RtlRaiseException joins idea 96's imports a member may call: the runtime's export reads the record in r3, names the thread or looks at a C++ exception's throw info, and returns (or stops at a debug break); it does not unwind and runs no guest code. A throw helper under operator new and the containers kept 266 callees out of closures in pass 3 | S | here | in |
| 110 | Eight more of Renut's hooks that are host code only join idea 97's pure hooks (a resource's AddRef / Release / GetType, a texture's surface level and dimensions, a surface's description, a format's block size): a member may call them and their hand-over is their arguments; Release had 72 call sites in the game code. Every pure hook's call hands r1 over too: with Renut's renderer not chosen a hook runs the game's original, which builds its frame below ctx.r1 (a latent fault of the twelve setters' rule) | S | here | in |
| 111 | The copies' r1 rules (idea 81: no r1 reload after a real call of a preserving callee; idea 99: no r1 write-back at a preserving root's returns) take the r1 proof made under the generated code's own assumption (indirect calls, imports and hooks return with r1 unchanged: REX_R1_ASSUMED, empty on the Switch, checked on PC by REX_R1_CHECK at every such call, 670 million in b2verify, none differed), made before the copies: 36,470 preserving functions instead of the strict 13,705. Not provable statically (239 pointer-reached functions move r1: exception funclets the dispatcher enters) | S | here | in |
| 112 | Indirect-call promotions refilled from the census of pass 3's build (b3census: 300 s of attract demos, 34 million calls the guards missed), at a 90 % bar for two or three targets: 10 sites added and 7 targets added to old sites, whose guards catch 28.9 % of those calls (about 33,000 calls a second); a promoted fast path also hands over only what its target reads (the site's liveness) | S | here | in |
| 113 | A register that only guest instructions the last counted PC run never executed name stays in the context in that function (blur-nx's #240): no local, entry load, hand-over or write-back; those cold statements read and write ctx.X as the generated code does. Roots and context-form members the run entered; never r1, r2, r13 or a register a by-reference member called on an executed line takes. tools/hot_insns.py turns the counted run's block counts and the copies' maps into executed guest instructions per function (robust to block renumbering). The busiest copy spent 5.7 % of its instructions on the host stack | M | here (blur-nx #240) | in |
| 114 | Four more kernel imports a member may call, the next ones pass 4's closures stopped at, all host code reading only their arguments and running no guest code: KeBugCheck (77 callees), NtClearEvent (62), NtFlushBuffersFile (42), MmFreePhysicalMemory (8), NtReleaseSemaphore (4, 1.3 % of the refused callees' activity), and NtWaitForSingleObjectEx with r1 handed over (idea 96 had left it out for Renut's block hook, which is host code; an alertable wait's APCs build their frames below ctx.r1: 15 callees, 2.4 %) | S | here | in |
| 115 | Every typed Renut hook (BANJO_RENUT_HOOK of a C++ function, HostToGuestFunction: it reads the function's parameters and writes r3 or f1, nothing else) is treated as idea 97's pure hooks are, not only the 24 listed families: a call of one hands over its parameters and r1 and takes back r3 and f1, and a member may call it (a real call there). 80 more hooks (KickOff 82 call sites in the game code); raw and shared hooks keep the unknown reach. The closures' 'an app hook may replace' refusals held 18 % of the PGO run's activity at their callees in pass 4 | S | here | in |
| 116 | Every kernel / XAM / CRT import whose host code tools/import_reads.py reads (2,764 of them) has the reach the listed ones have: it mentions what it reads plus r1 (an alertable wait's APCs, guest code host code runs on this thread), r3 and f1, and changes what it reads plus r3 and f1. Each such call in a copy hands over only that instead of every dirty register, and a member may call it. Variadic imports and those that capture, unwind, raise, make threads or queue APCs / DPCs keep everything | S | here | in |
| 117 | The closures' activity (ideas 95 and 98) has its gaps filled from the last counted PC run: tools/hot_insns.py also writes out/hot_entries.json (how often each function the copies hold was entered), and a function with no activity in the PGO run (a profile of an older build) gets its entries times the median activity per entry of the functions that have both. 30 roots the PC run entered had none (sub_8227A280: 23 million entries in 420 s), so the busiest-first order and the bigger trees for busy callees passed them by | S | here | in |
| 118 | A shared exit (a block several paths enter that runs straight to a return: no call, jump, switch, other label) writes back only what every incoming edge left dirty and what the block itself writes; each edge writes back its own others just before it enters (a goto as { ctx.X = l_X; goto L; }, a fall-through after its last statement), their final values. The union at the exit made a path that changed only r3 load r5-r10 at entry to store them back unchanged (the bit reader sub_824B3340, ~3 % of executed instructions: two ldp and two stp a call). 1,876 such exits with two or more gotos in the hot copies (the batch ledger's H, never built by the peers) | M | here (ledger H) | in |
| 119 | A member copy in the context form is called only from its own closure, so its returns write back only what is live after its call sites there (tools/reg_liveness.py's site rows now carry each site's after mask) instead of its program-wide LiveOut; r1, r2 and r13 kept; a member with a call site the analysis has no row for keeps its LiveOut | S | here | in |
| 120 | Idea 118's rule at a join that runs straight into a call: a register the call hands over that only some incoming edges leave dirty is stored on those edges (a forward goto as { ctx.X = l_X; goto L; }, the fall-through after its last statement) instead of at the call, so a path that had not changed it needs no entry load and store; nothing between the join and the call writes it | S | here | in |
| 121 | The bulk copy list refilled from the PGO run's activity: 7 busy functions still without a copy (at least 0.02 % of the arc activity each, 0.30 % together; not hooked or named by a source, not a member of a copy, over 12 instructions), sub_82530B60 the busiest | S | here | in |
| 122 | A member the compiler inlines takes its registers by reference even when its tree reaches something unknown (an indirect call, a hook): its references are what its own functions in the closure mention (64 at most), and the unknown is handled at its call (the caller hands over its other dirty registers before and takes back its other locals after; inside, a real call hands over and takes back the references as before). Such a member was in the context form: a hand-over, an entry load of each register, a write-back at each return and a reload per call. The busiest: the bit reader sub_824B3340, called by sub_824B35D8 every few bits, whose rarely run refill makes a virtual call | M | here | in |
| 123 | A call of a member that shares its caller's card run (idea 11) has no card flush in front of it: every place in its tree that can tell another thread flushes the shared run first (real, hook, import and context-form calls that can synchronise, fences; a compare-and-swap marks its page itself). The flush marked the caller's last page at every call of a member whose rarely run part can synchronise, now many more since idea 122 (the bit reader after each byte store of its caller) | S | here | in |
| 124 | XER in the whole-program liveness by its carry bit (bit 201: what sets and reads CA), so the copies hand it over at a call, reload it after one and write it back at a return only where it is live (the convention makes XER volatile; the generator's own form already keeps it in a fresh local in most functions). Its summary-overflow bit, which every compare and record form copies, is never set in the tree (no overflow-recording form; the one mtxer, the context restore, returns first), so it is 0 in every value XER holds: checked over the whole tree, else XER stays as before. The guard poisons a dead XER's CA and OV, not SO | M | here | in |
| 125 | A by-reference member starts its dirty set from its callers': what is dirty in a caller at one of its call sites (and whatever a caller passes through a temporary), the functions of a closure taken callers first. Its real calls (an indirect call, a promoted call's fallback, an import, a hook) then store only the references that can differ from the context; each stored every reference the call could reach (r13, the non-volatile registers it only passes on). A member on a cycle of calls keeps every reference dirty | M | here | in |
| 126 | The checked indirect-call assumption of idea 91 for every volatile register (r0, r3-r12, f0-f13, v0-v13, v32-v63): an indirect call, a hook's or an import's call reads only those some function a pointer can reach (or no call reaches) reads on entry; the check drops the rest round by round. Each such call handed over every one of them (the polymorphic calls of the busiest copies stored v0-v13 and f1-f13 at every call), and every function whose tree made an indirect call read them on entry, so its direct callers and the members holding it handed them over too (b5count's busiest hand-over lines) | M | here | in |
| 127 | A member the last counted PC run entered at least a million times is inlined (by reference) at up to four call sites when it has at most four times the inline limit's lines; it had stayed out of line in the context form (over 300 lines with two or more call sites), handing r1 and r3-r10 over through ctx both ways at every call (sub_8278B2B8 and sub_8278B190, promoted targets of sub_827A5B00, 19 million entries each in b5count). Only an inlining decision | S | here | in |
| 128 | Indirect-call promotions refilled from the census of pass 5's build (b5census: 300 s of attract demos, the calls the guards missed) at the 90 % bar: 11 targets added to 7 sites whose misses had moved (their callers' code changed with the closures since pass 3) and 2 new sites (sub_827E6A38's 386,000 missed calls, 90.65 % caught) | S | here | in |
| 130 | A trap reads r3 / r4 only when it is a service trap (types 20 and 26: the generator passes the trap's immediate as ppc_trap's type, and only those print the string at r3 / r4); the 826 divide-by-zero checks (twllei rN,0 / twlgei rN,-1, type 0) read just their operand. Every trap had kept r3 and r4 live at each check, so the copies handed them over and wrote them back around it | S | here | in |
| 131 | Imports the context pattern of tools/reg_liveness.py caught by a word in their name (KeRaiseIrqlToDpcLevel matched "Dpc": 86 calls on the spin-lock paths; the thread-scheduling, XMA-context and sleep calls) read only their parameters and the non-volatile registers, as the other imports tools/import_reads.py knows: none runs guest code on the caller's context. Each had read every register, so every function whose tree reached one read everything on entry and its callers handed everything over. RtlCaptureContext, RtlUnwind, RtlRaiseException, ExCreateThread and the jmp / Continue ones keep the old bound | S | here | in |
| 132 | Imports whose host code runs no guest code at all (the spin locks, IRQL changes, critical sections, TLS, events, semaphores, virtual-memory and a few more of ideas 96, 108 and 114's list; checked in Renut's sources: KfLowerIrql only stores the IRQL byte) read their parameters and r1, r2, r13, not the non-volatile registers an import is otherwise given for a guest callback that would save them. A copy then stores no dirty r14-r31, f14-f31, v14-v31 or v64-v127 in front of one. The alertable waits, RtlRaiseException and the bug checks stay out | S | here | in |
| 133 | A function the host sources name (a hooked D3D original, a guest function host code calls) takes the exit bound like a pointer's target, and a plain sub_X(ctx, base) call of a hooked X adds its after-set and the hooks' known reads to X's LiveOut instead of making it everything (the hook may run the original and return to that caller). The functions whose LiveOut was everything went from 385 to 60, so their write-backs and the call chains under them narrowed (direct-call register-sites that need no hand-over +2 %); a hook whose reads are not known keeps everything, and copies keep the strict rule | S | here | in |
| 134 | tools/dead_ctx_defs.py takes an import's reads from tools/reg_liveness.py (import_use: the parameters tools/import_reads.py finds, without the non-volatile registers for the imports that run no guest code) instead of every argument register, and its context test from reg_liveness.context_import (its own pattern also matched "Raise": KeRaiseIrqlToDpcLevel and KfRaiseIrql kept everything before them). A register definition in front of an import that reads only r3 is then dead when nothing else reads it and is removed from the generated code and the copies made from it; an unknown import keeps ABI_IN | S | here | in |
| 135 | The generator's may-be-MMIO loads and stores (REX_MM_LOAD / REX_MM_STORE: a device register through Renut's MMIO handler, else a volatile guest access) admitted into copies as the atomics and the time base are: the running form makes the same access, the guard stops in front (a device access can be neither repeated nor rolled back), the pending card run is flushed first (a register write can make the GPU read guest memory), and a callee tree with one counts as synchronising. They had kept four of idea 121's seven PGO picks out of the copies (sub_82530B60, 0.11 % of the arc activity, the busiest) and five callees out of their callers' closures | S | here | in |
| 136 | A callee whose tree calls its root back (recursion through the root: a tree walk) joins the root's closure instead of staying a real call; the call back itself stays a real call of the root's symbol, which runs the same copy (the root's own function is inlined into that symbol in place and cannot be called recursively), so the members on the way are copies like any other. 11 busy callees had stayed out (1.2 % of the callees' PGO activity; sub_827A5B00 from sub_8279AFA8, 0.55 %) | S | here | in |
| 137 | A by-reference member's only call site inside a loop counts as two for idea 58's rule, so a register the member needs and its caller keeps no local for becomes the caller's own local (one load at entry) instead of a temporary loaded from ctx before the call and stored back after it on every way round the loop. Only the choice of locals | S | here | in |
| 138 | A by-reference member's temporary (a register its caller keeps no local for) that the member can change is not stored back after the call when nothing reads the register after it (the site's after mask, idea 119's fourth field); it is still loaded before the call when the member may read it. Idea 104 left out both only when the register was neither read by the member nor live after | S | here | in |
| 139 | The bulk copy list refilled again from the PGO run's activity at a lower bar: the 18 functions with 0.005-0.02 % of the arc activity each (0.14 % together) still without a copy (not hooked, not a member of a copy, over 12 instructions), sub_82264360 the busiest | S | here | in |
| 140 | blur-nx's CG-11 rule (ideas 69 / 73: a card flush before a call only when the callee's tree can let another thread see this thread's stores) for the kernel imports that cannot: the TLS reads and writes, the IRQL changes, the acquire side of a spin lock or a critical section (the next release flushes the whole pending run), and the status and string helpers. Every import had counted as synchronising, so a call of one, and of every function whose tree made one, flushed the run; release sides, events, semaphores, waits and memory frees still flush | S | here | in |
| 141 | Idea 140's imports in the generated tree's own card runs (ideas 16 / 73, tools/gen_card_runs.py): a call of one is no flush point, and a function whose tree makes only such import calls is quiet, so its callers keep their run across a call of it; one list for both tools (gen_card_runs.py reads localize_native.py's). Every import had been a flush point and made every function above it synchronising | S | here | in |
| 142 | A callee at least a quarter as busy as its root in the PGO run (idea 98's measure) may take a full closure up to twice its line budget: pass 7's closures refused busy callees as "the closure is full" 47 times (0.46 % of the callees' activity; sub_8279F0B0's closure reached sub_827A5D58, 0.30 %). Only an inlining decision | S | here | in |

Dropped (replaced): 129 (Checked, holds nothing in Beautiful Katamari: every margin register is read after some indirect call (sub_822A6E68 reads r4 after one; sub_82213058's three callers read f2-f4 and v2-v4, a float-aggregate result through its indirect call; sub_82826878's LiveOut is everything). The check stays in tools/reg_liveness.py behind RENUT_LIVENESS_EXIT_MARGIN for games where it holds; refilled.), 53 (GCC pairs the adjacent loads and stores itself (the peers' #213), and the copies' card groups (idea 15) mark such a copy once), 52 (port 74's idea 34 already forces members with a literal argument inline (1 left in this tree); in the generated tree a clone per constant only grows the code), 50 (it needs an SMT solver download, and GCC already turns the guest's rotate-and-mask idioms into one bit-field instruction each), 42 (a 32-bit index costs nothing in AArch64 addressing (the uxtw extend in the load or store)), 38 (the A57's stride prefetchers cover constant strides and pointer chases are prefetched already (port 74's idea 52: 63 sites); address traces would need a guest-memory trace), 37 (a polling loop waits on another thread: fewer instructions per spin do not end the wait sooner), 36 (tools/ro_constants.py and ro_constants_cfg.py already fold the read-only loads of known addresses (8,127 + 2,704 here); the rest have variable indexes, a load either way), 34 (callees write their caller's parameter save area and argument pointers reach the caller's frame, so stack and heap accesses alias without a per-access frame-bound proof), 31 (a bail-out cannot enter the generated function in its middle (no label across C++ functions)), 30 (GCC already places a copy's cold paths at its end (the card marks now out of line: idea 70), and the release build's PGO splits them into .text.unlikely), 29 (code size alone, and a shared member would lose the by-reference register hand-over the inlined members get), 28 (the 516 members left out of line are the large ones called from several sites, whose context hand-over is a small part of their cost; past five registers by value they would go through the stack anyway), 39 (GCC's own dead-store elimination already removed those stores: the copy with them compiles to the same 15,335 instructions either way), 49 (no scalar float loop in the copies: the game's math runs in VMX), 40 (383 byte loops in functions with 0.13 % of the PGO run's activity, most of it the C runtime's memcpy, whose constant-size calls are inline), 35 (20 branches over one load in all the copies), 32 (no store-free leaf is called twice with unchanged arguments and no store between (0 sites)), 22 (only 9 direct call sites reach the 81 functions that start with a load, compare and return; the two busy ones are entered through pointers and copies), 44 (every vector register's layout and every lane-indexed helper would change across 37,763 functions for about one micro-op per vector load or store (tbl against rev32)), 33 (303 functions store into their caller's parameter save area (above their entry r1), so a caller's slot can change across a call without its address escaping; 180 straight-line sites), 21 (the same machinery as promoted members in a closure, which hung blur-nx's guarded boots), 26 (the one refused function the 1.0.2 console run entered is a 9-instruction time-base read, a tiny leaf whose cost is the SDK clock), 54 (each return already writes back its own set of registers), 46 (the dot products already compile to fmul and two faddp), 14 (7 back-to-back dcbz in the whole tree), 45 (the vperm controls are run-time values: lvsl results and loaded vectors, nothing for GCC to fold), 19 (a call right before a return: 46 sites, the liveness already writes nothing back there), 43 (no fres in this game), 47 (bctr sites are not tagged for a census), 48 (two- and three-target sites are what the promotions' multi-target guards already take); VS-15 (marks before the stores: Renut could prove a page in between, not exact); 1, 2, 3 (ssasr-nx's L101, no gain; more guest loads here), 7 (more card-line
loads), 9 (= 54), 12 (no sites in this game).

### The ideas in, in detail

| # | Idea | Where | Switch (OFF: as before) |
|---|---|---|---|
| 4 | The hand-picked copies (`banjo_hot_guest.cpp`, `hot/localized.txt`) mark their store cards per run of stores to a page, as the bulk shards do: they were written with the runs but marked at every store | `cpu/banjo_hot_card_runs.h` (new), `cpu/banjo_hot_guest.cpp` | CMake `RENUT_HAND_CARD_RUNS` |
| 5 | The indirect-call dispatch table read base-relative: `(uintptr_t)base + (IMAGE_BASE + IMAGE_SIZE - 2 * CODE_BASE) + 2 * target`, one `add x, x, w, uxtw #1`, four instructions instead of five at every indirect call | `sdk/resources/templates/codegen/_indirect_call.inja` | CMake `RENUT_LOOKUP_BASE_RELATIVE` (`REX_LOOKUP_FUNC_PLAIN`) |
| 6 | The reloads after calls forwarded by the call write summaries (ssasr-nx's `tools/call_reloads.py`, port 379) on by default | `tools/post_codegen.py` | `SSASR_CALL_RELOADS=0` at post-codegen |
| 8 | A function's frame pointer: a local register written once, as r1 (plus a constant), before the function's first label and never handed on by reference, makes the stores through it stack stores (no card), as a store through r1 is. 224 card marks of the hot copies went through one, some in loops, where the card run's page then changed at every turn (the existing rule saw only `ea` stores on one straight line) | `tools/store_cards.py` | `RENUT_CARDS_FRAME_POINTERS=0` at post-codegen |
| 10 | A card run's test at each store is one compare with the page shift folded in (`cmp wRun, wEa, lsr #12`) and the page change out of line: two instructions a store where there were three, and a same-page store falls through | `cpu/banjo_hot_card_runs.h` | CMake `RENUT_CARD_RUN_COMPARE` (`REX_CARD_RUN_PLAIN_COMPARE`) |
| 11 | A member taking its registers by reference takes its caller's card run by reference too (`u32& rex_card_run`): no run of its own, no flush at its returns and end; its stores continue the caller's run, which the caller flushes at its own synchronising calls, fences, atomics and returns | `tools/localize_native.py`, `cpu/banjo_hot_common.h` (the run's variable in every build) | `RENUT_LOCALIZE_SHARED_CARD_RUN=0` at post-codegen |
| 13 | The XDK's register save helpers (`__savevmx_N`, `__savefpr_N`, `__savegpr_N` and their copies' members) store at r12 + r11, which the compiler-made caller set into its own frame: stack stores, no card (2,289 vector stores) | `tools/store_cards.py` | `RENUT_CARDS_SAVE_HELPERS=0` |
| 15 | A card group whose bytes lie within 4096 of its lowest store marks one card (Renut counts page P + 1 written when card P is zero: `PagesCleanImpl` reads a range's cards from the page before its first) | `tools/card_groups.py` | `RENUT_CARD_GROUPS_ONE=0` |
| 16 | The generated functions without a copy (13,035) mark their store cards by runs: the function between `push_macro` / `pop_macro` of REX_CARD and REX_GUEST_CAS_C, the run declared after the prologue, every return, call, fence, trap and inline memcall statement wrapped as `{ REX_CARD_FLUSH_G(); <statement> }`, the mark a cold call | `tools/gen_card_runs.py` (last step; `--restore` first), `tools/store_cards.py` (the pch's run forms) | `RENUT_GEN_CARD_RUNS=0`; CMake `RENUT_GEN_CARD_RUNS` (`RENUT_GEN_CARD_RUNS_OFF`) |
| 18 | The globals the copies read on hot paths declared hidden on the Switch (adrp + add, no load from the GOT): the card groups, the guest compare-and-swap's flags, the site caches' dirty flag, the A/B word, the hand natives' states | `cpu/banjo_hot_common.h`; `tools/guest_cas.py`, `tools/indirect_calls.py`, `tools/store_cards.py` (their pch declarations) | CMake `RENUT_GOT_FREE_GLOBALS` (`REX_GLOBALS_VIA_GOT`) |
| 20 | In place, a copy's root always inline into the generated function's symbol: no `b` to an IPA-SRA clone in front (175 of 1,387 hot functions had one) | `tools/localize_native.py` (`BANJO_HOT_ROOT_SPEC` on roots that cannot reach themselves), `cpu/banjo_hot_guest.h` | CMake `RENUT_HOT_ROOT_INLINE` (`RENUT_HOT_ROOT_STUB`); `RENUT_LOCALIZE_ROOT_SPEC=0` |
| 23 | A function that calls a listed copy directly joins the bulk list from 0.01 % of the PGO run's arc activity | `tools/switch_hot_bulk.py --pgo` (`--pgo-caller-share`), `app/src/cpu/hot/localized_bulk.txt` | the list's lines; `--pgo-caller-share 0` |
| 24 | The 1.0.2 console PGO run (pgo-inplace/) as a profile: each record's ident is GCC's profile_id, crc32 of the symbol's name, so no .gcno is needed | `tools/pgo_activity.py`, `tools/switch_hot_bulk.py --pgo` | the list's lines |
| 25 | The copies the PGO run never entered keep no hot declaration (the preprocessor's "is it defined" on `RENUT_COLD_sub_X`) | `tools/pgo_cold_copies.py` (writes `hot/banjo_hot_cold.h`), `cpu/banjo_hot_guest.h` | `RENUT_PGO_COLD_COPIES=0`; CMake `RENUT_HOT_COPIES_TEXT_HOT` |
| 27 | `closure=24000 member=4800` on the lines of the busiest copies whose closure grows with them | `tools/switch_hot_bulk.py --pgo` (`--pgo-closure-share`), `localized.txt`, `localized_bulk.txt` | the options on the line |
| 41 | r1's update forms write the whole register (`.u64 = ea`) in the r1 local, the copies and ctx | `tools/r1_full_writes.py` (before tail_calls; `--restore` first) | `RENUT_R1_FULL_WRITES=0` |
| 51 | r3 and f1 follow the analyses' LiveOut at a copy's returns (a function entered through a pointer keeps them by its exit bound) | `tools/localize_native.py` (`live_out_keep`) | `RENUT_LOCALIZE_RESULTS_LIVE_OUT=0` |
| 55 | "No run" is page 0; a page Renut reads is `page > 0x9FFFE || page - 0x7EFFF <= 0x1000` (pages are 20 bits): the copies' marks, the generated tree's every store, the hand natives' ranges | `cpu/banjo_hot_card_runs.h`, `tools/store_cards.py`, `cpu/banjo_hot_common.h` | CMake `RENUT_CARD_RANGE_ONE_COMPARE` (`REX_CARD_RANGE_PLAIN`) |
| 56 | An indirect call's range check against the checked size rounded up to 4 KB (one encodable compare); the runtime's dispatch table covers the rounded range, its tail null | `_indirect_call.inja`, `rex/system/function_dispatcher.h` (`DispatchCheckSize`), `xmemory.cpp`, `function_dispatcher.cpp`, `tools/indirect_calls.py` (`RexSiteMiss`) | CMake `RENUT_DISPATCH_CHECK_ROUNDED` (`REX_DISPATCH_CHECK_EXACT`) |
| 57 | A merged unaligned vector store marks one card (its 16 bytes lie in page(ea) and the next) | `tools/localize_native.py` | `RENUT_MERGED_STORE_ONE_CARD=0` |
| 58 | A root keeps as its own locals the registers its by-reference members need at two or more call sites, not a context temporary at each call | `tools/localize_native.py` | `RENUT_LOCALIZE_MEMBER_LOCALS=0` |
| 59 | The C runtime's memcpy and memset found by their first 14 instructions (branch targets from the function's start; the same in N&B and Katamari), so the inline constant-size calls act in every port | `tools/inline_memcalls.py` | `RENUT_MEMCALLS_AUTO=0` |
| 60 | Every in-place copy declared hot: GCC puts it in `.text.hot.<name>`, which devkitA64's `switch.ld` gathers ahead of the rest of `.text` | `cpu/banjo_hot_guest.h` | CMake `RENUT_HOT_COPIES_TEXT_HOT` (`RENUT_HOT_COPIES_PLAIN_SECTION`) |
| 62 | This game's indirect-call promotions from a PC census (407 sites; the guards catch 83.5 % of 1.74 billion calls) | `app/indirect_promotions.txt` | `REX_PROMOTED_CALLS_OFF`; an empty list |
| 63 | The 518 tail calls through ctr (bctr) tagged as call sites (from 1000): census, site cache and promotions reach them | `tools/indirect_calls.py` | `RENUT_INDIRECT_TAIL_SITES=0` |
| 64 | Constant-size memcpy / memset inline up to 256 bytes: every 16-byte chunk loaded, then stored (570 calls inline, 335 before) | `sdk/include/rex/ppc/memcalls.h`, `tools/inline_memcalls.py` | `RENUT_MEMCALLS_MAX=64` |
| 65 | The card group's byte stored as `strb wzr, [xg, xi]`, the card's zero ordered by a volatile store | `cpu/banjo_hot_card_runs.h`, `cpu/banjo_hot_common.h`, `tools/store_cards.py` | CMake `RENUT_CARD_GROUP_INDEXED` (`REX_CARD_GROUP_PLAIN_ASM`) |
| 66 | A promoted target is a pointer reason in the liveness's exit bound | `tools/reg_liveness.py` | `RENUT_LIVENESS_PROMOTED_POINTER=0` |
| 67 | `app/config/hot_functions.txt` from the PGO run: the non-copy functions it entered, busiest first, to 99.9 % of their activity | `tools/hot_layout.py --make-list-pgo` | CMake `BANJO_GEN_HOT_LAYOUT` (`REX_HOT_LAYOUT_OFF`); an empty list |
| 68 | ctr, xer, cr0, cr1, cr5-cr7 dead at the exit of a function entered only through pointers (reg_liveness's exit_abi list) | `tools/reg_liveness.py`, `tools/localize_native.py` (`live_out_keep`) | `RENUT_LOCALIZE_EXIT_ABI_CR=0` |
| 69 | A copy's real direct call of a function whose tree cannot synchronise leaves the card run pending | `tools/localize_native.py` (`call_text`) | `RENUT_LOCALIZE_OPEN_CALL_SYNCS=0` |
| 70 | The copies' card mark a cold out-of-line call, a flush with no run pending one test (a compare-and-swap's own page stays inline) | `cpu/banjo_hot_card_runs.h` | CMake `RENUT_CARD_MARK_COLD` (`REX_CARD_MARK_INLINE`) |
| 71 | `app/config/hot_edges.txt` from the PGO run (busy leaves of 13-128 instructions, their callers in other files) | `tools/pgo_hot_edges.py`, `tools/inline_leaves.py --hot` | an empty list; CMake `BANJO_GEN_INLINE_LEAVES` |
| 72 | The census's polymorphic sites as `REX_CALL_INDIRECT_FUNC_AT_NC` (no one-entry cache); the bctr tail sites too until a census (idea 63) | `tools/indirect_no_cache.py` (`app/indirect_no_cache.txt`), `tools/indirect_calls.py` | `RENUT_INDIRECT_NO_CACHE=0`; CMake `REX_SITE_CACHE_OFF` |
| 73 | gen_card_runs.py's whole-tree analysis: a function whose body has no fence, atomic, indirect or promoted call, trap, import or memory-mapped access, and whose direct callees are such functions (a hooked callee counts as one that can synchronise, a machine copy by its generated body); calls of them keep the run pending | `tools/gen_card_runs.py` | `RENUT_GEN_CARD_RUNS_CALL_SYNCS=0` |
| 74 | The promotions and the no-cache list from the census of the build that has idea 62's, merged: every old promotion kept, the census's miss targets chained after a site's own (three at most), the new sites added | `app/indirect_promotions.txt`, `app/indirect_no_cache.txt` (made with `tools/indirect_promotions.py`, `tools/indirect_no_cache.py`) | the two lists of idea 62 / 72 back |
| 75 | One carded store inside a loop (a backward goto) is enough for the runs | `tools/gen_card_runs.py` | `RENUT_GEN_CARD_RUNS_LOOP_ONE=0` |
| 77 | A store whose base register is a constant on its straight line and whose first byte is on a page Renut never reads stays plain | `tools/store_cards.py` (`const_unread`) | `RENUT_CARDS_CONST_ADDR=0` |
| 78 | `RexGuestCas` returns the relaxed exchange without testing `g_rex_guest_cas_seq_cst` | `tools/guest_cas.py` (pch) | CMake `RENUT_GUEST_CAS_FIXED` (`REX_GUEST_CAS_RUNTIME_SWITCH`) |
| 79 | `REX_GUEST_LWSYNC` / `REX_GUEST_EIEIO` are the split barriers without testing `g_rex_guest_fence_full` | `tools/guest_fences.py` (pch) | CMake `RENUT_GUEST_FENCES_FIXED` (`REX_GUEST_FENCES_RUNTIME_SWITCH`) |
| 80 | The bulk shards take the PGO run's 96 busiest copies into shard 0 first, the rest by the size balance as before | `tools/localize_native.py` (`PGO_SHARD`, pgo-inplace/) | `RENUT_LOCALIZE_PGO_SHARD=0` |
| 81 | A real direct call's reload list leaves r1 out when the callee is in the strict r1 proof (made right before the copies) and has no hook | `tools/localize_native.py` (`r1_preserving`), `tools/post_codegen.py` (the early `r1_preserve.py`) | `RENUT_LOCALIZE_R1_KEEP=0` |
| 82 | `REX_QUERY_TIMEBASE` no longer refuses a function; its read gets `if (s.Open()) return;` in front, as an atomic does (the index format 13 recomputes the refusals) | `tools/localize_native.py` (`TIMEBASE`, `atomic_stop`) | `RENUT_LOCALIZE_TIMEBASE=0` |
| 83 | REX_NX_SNAN_PASS on by default (QuietSingleBits returns the bits as they are) | `app/CMakeLists.txt` (`RENUT_SNAN_PASS`), `rex/ppc/diet_ops.h` | CMake `RENUT_SNAN_PASS=OFF` |
| 85 | The inline leaf copies (`inl_sub_X`) take the generated tree's card runs: a leaf's carded stores share one run, flushed at its returns | `tools/gen_card_runs.py` (`LEAVES`, the `inl_` form in `FUNC`) | `RENUT_GEN_CARD_RUNS=0` |
| 86 | A stfd of a float register's bits as `REX_STORE_D_F64BE` (`rex::ppc::DoubleToBigEndian`: rev64, str d); not where the register was set as an integer on the same straight stretch | `tools/double_stores.py`, `rex/ppc/float_be.h`, `cpu/banjo_hot_common.h` (`BANJO_HOT_STORE_D_F64BE[_C]`), `tools/post_codegen.py` (a late step) | `RENUT_DOUBLE_STORES=0`; CMake `RENUT_DOUBLE_STORES_VECTOR=OFF` (`REX_DOUBLE_STORES_INTEGER`) |
| 87 | `rex::ppc::FloatToBigEndian` swaps the register the value is in (asm `rev32`; a constant as an immediate) | `rex/ppc/float_be.h`, `cpu/banjo_forms_selfcheck.cpp` (constant and the double store checked) | CMake `RENUT_FLOAT_BE_REG_FORM=OFF` (`REX_FLOAT_BE_LANE_FORM`) |
| 88 | A plain conversion's stfs (`temp.f32 = float(fN)` and its store) as `REX_STORE[_D]_F32BE`; not where `temp` is read again | `tools/single_stores.py`, `cpu/banjo_hot_common.h` (`BANJO_HOT_STORE[_D]_F32BE[_C]`), `tools/gen_card_runs.py` (`CARDED`) | `RENUT_SINGLE_STORES=0`; CMake `RENUT_SINGLE_STORES_VECTOR=OFF` |
| 89 | The CR fields and CTR in the whole-program liveness (bits 192-200); the copies' write-backs and direct-call hand-overs of them follow it (only from an analysis that wrote the bits) | `tools/reg_liveness.py` (`cr_ctr_defuse`, `CR_CTR`), `tools/localize_native.py` (`reg_bit`, `live_out_keep`), `cpu/banjo_hot_guest.cpp` (`PoisonDead` poisons CR, CTR and XER too) | `RENUT_LIVENESS_CR_CTR=0`, `RENUT_LOCALIZE_CR_CTR=0` |
| 91 | Indirect calls and hook / import calls read no volatile CR field or CTR: a settled assumption over every pointer-reached, hooked and entry-less function's upward-exposed reads; setjmp / longjmp read no CR field or CTR; `nand` known | `tools/reg_liveness.py` (`settle_indirect_assumption`, `NodeX.own` / `hook`) | `RENUT_LIVENESS_INDIRECT_CR_CTR=0` |
| 92 | Stores into the stack through a pointer other than r1 marked `REX_SD(base)`, which `store_cards.py` leaves uncarded (a must-analysis with a greatest fixpoint over the call graph for the arguments) | `tools/stack_stores.py` (before the stamped steps), `tools/store_cards.py` (`stack_arg`), `tools/double_stores.py` | `RENUT_STACK_STORES=0` |
| 93 | Every link-register write-back the proof shows storing ctx.lr's value compiles to nothing, made before the copies; the indirect-call assumption checked (`--validate-indirect`), promoted calls' fallbacks and further targets counted | `tools/lr_preserve.py`, `tools/post_codegen.py` | `RENUT_LR_WRITE_SAME_ALL=0` (the per-function list after the copies, as before) |
| 94 | A callee whose tree makes a plain indirect call may be a member (the call stays a real call there; a promoted call keeps M-25's rule) | `tools/localize_native.py` (`closed_tree`, `INDIRECT_MEMBERS`) | `RENUT_LOCALIZE_INDIRECT_MEMBERS=0` |
| 95 | The closure's budget spent on the busiest callees first (the PGO run's activity) | `tools/localize_native.py` (`closure_of`, `pgo_callee_activity`) | `RENUT_LOCALIZE_CLOSURE_PGO=0` |
| 96 | Listed kernel imports (critical sections, spin locks, IRQL, TLS, events, delay, KeBugCheckEx ...) inside a member's tree, real calls there with their host code's reach (which bounds every hand-over around them) | `tools/localize_native.py` (`IMPORT_REACH`, `import_reach`, `Reach.own`) | `RENUT_LOCALIZE_IMPORT_MEMBERS=0` |
| 97 | A pure D3D hook inside a member's tree is a real call there | `tools/localize_native.py` (`closed_tree`) | `RENUT_LOCALIZE_PURE_HOOK_MEMBERS=0` |
| 98 | A callee at least a quarter as busy as its root may bring a tree of four times the member cap | `tools/localize_native.py` (`closure_of`, `HOT_MEMBER_FACTOR`) | `RENUT_LOCALIZE_HOT_MEMBER_FACTOR=1` |
| 99 | A copy's returns without the r1 write-back where the context still holds r1 (the root preserves it by the strict proof, nothing else in the copy writes ctx.r1) | `tools/r1_same_returns.py` (a late step) | `RENUT_R1_SAME_RETURNS=0` |
| 100 | app/overrides.toml's and app/renut_config.toml's mentions are pointer reasons (the convention's exit bound) | `tools/reg_liveness.py` (`POINTER_REASONS`) | `RENUT_LIVENESS_OVERRIDES_POINTER=0` |
| 101 | A promoted call inside a member's tree: the function joins the closure, a target called only through promoted sites stays a real call, as the fallback does (the index records those targets: format 14) | `tools/localize_native.py` (`summarise` `promoted_only`, `closed_tree`) | `RENUT_LOCALIZE_PROMOTED_CALL_MEMBERS=0` |
| 102 | A function no direct call reaches and nothing names takes the convention's exit bound and joins idea 91's check and idea 68's exits | `tools/reg_liveness.py` (`NO_ENTRY_POINTER`) | `RENUT_LIVENESS_NO_ENTRY_POINTER=0` |
| 103 | A hand native's guest call adds no caller beyond its original's site: banjo_hand_natives.h's mentions are pointer reasons (the exit bound plus the direct sites) | `tools/reg_liveness.py` (`POINTER_REASONS`) | `RENUT_LIVENESS_NATIVE_CALLS_MIRROR=0` |
| 104 | A by-reference member's temporary of a register its caller keeps no local for: neither loaded before the call nor stored back after it where the call site's liveness mask names the register (the callee's tree does not read it before writing it, nothing reads it after) | `tools/localize_native.py` (`member_temp`) | `RENUT_LOCALIZE_MEMBER_TEMPS_LIVE=0` |
| 105 | A kernel / XAM / CRT import's call reads what its host code reads (the parameters its definition marshals, a raw hook's ctx registers through its helpers, nothing for a stub) plus the non-volatile registers; variadic imports, those handing ctx on unseen, and those that capture, unwind or raise keep the old bound | `tools/import_reads.py` (new), `tools/reg_liveness.py` (`import_use`) | `RENUT_LIVENESS_IMPORT_ARGS=0` |
| 106 | Port 121's call-site hand-over rule at a member's call in the context form and at a hand native's call too | `tools/localize_native.py` (`CLOSED_CALL_LIVENESS`) | `RENUT_LOCALIZE_CLOSED_CALL_LIVENESS=0` |
| 107 | A hooked guest function's call reads its hooks' reads (typed parameters, raw bodies' ctx registers, the YIELD sides), its guest original's upward-exposed reads and the non-volatile registers | `tools/import_reads.py` (`hook_reads`), `tools/reg_liveness.py` (`hook_known`, `hook_mask`) | `RENUT_LIVENESS_HOOK_ARGS=0` |
| 108 | RtlCompareMemoryUlong among the imports a member may call (idea 96's list, now checked against `tools/import_reads.py` by the test) | `tools/localize_native.py` (`IMPORT_REACH`) | `RENUT_LOCALIZE_IMPORT_MEMBERS=0` (all listed imports) |
| 109 | RtlRaiseException among the imports a member may call (the runtime's export reads r3 and returns: no unwinding, no guest code) | `tools/localize_native.py` (`IMPORT_REACH`) | `RENUT_LOCALIZE_IMPORT_MEMBERS=0` (all listed imports) |
| 110 | Eight more host-only Renut hooks are pure (AddRef, Release, GetType, surface level, dimensions, description, block size); every pure hook's call hands r1 over for the original's fallback | `tools/localize_native.py` (`PURE_HOOK_FAMILIES`, `pure_hook_reach`) | `RENUT_LOCALIZE_PURE_HOOKS_MORE=0` |
| 111 | The copies' r1 rules (ideas 81, 99) take the r1 proof under the generated code's own assumption (REX_R1_ASSUMED), made before the copies | `tools/post_codegen.py` (`assumed_early`), `tools/localize_native.py` (`R1_PROOF_ASSUMED`) | `RENUT_LOCALIZE_R1_ASSUMED=0` |
| 112 | Indirect-call promotions refilled from pass 3's census at a 90 % bar for two or three targets (10 sites, 7 targets added) | `app/indirect_promotions.txt` (`tools/indirect_promotions.py --min-single 90`, merged) | the list of ideas 62 / 74 back (scratch copy kept) |
| 113 | A register named only by guest instructions the last counted run never executed stays in ctx in that function (no local), roots and context-form members | `tools/hot_insns.py` (new: out/hot_insns.json), `tools/localize_native.py` (`cold_registers`) | `RENUT_LOCALIZE_COLD_REGS=0` |
| 114 | KeBugCheck, NtClearEvent, NtFlushBuffersFile, MmFreePhysicalMemory and NtReleaseSemaphore among the imports a member may call | `tools/localize_native.py` (`IMPORT_REACH`) | `RENUT_LOCALIZE_IMPORT_MEMBERS=0` (all listed imports) |
| 115 | Every typed Renut hook (not a raw or shared one) reaches its parameters, r1, r3 and f1, as the listed pure hooks do: smaller hand-overs at its calls, and members may call it | `tools/localize_native.py` (`pure_hook_reach`) | `RENUT_LOCALIZE_PURE_HOOKS_ALL=0` |
| 116 | Every import the scanner reads reaches its reads, r1, r3 and f1 (changes its reads, r3, f1): small hand-overs at every import call, and members may call them | `tools/localize_native.py` (`import_reach`, `IMPORTS_ALL`) | `RENUT_LOCALIZE_IMPORTS_ALL=0` |
| 117 | The closures' PGO activity gaps filled from the counted PC run's entries (median activity per entry) | `tools/hot_insns.py` (out/hot_entries.json), `tools/localize_native.py` (`pgo_callee_activity`) | `RENUT_LOCALIZE_ACTIVITY_FILL=0` |
| 118 | A shared exit writes back what every incoming edge left dirty and what it writes; each edge writes back its own others before it enters | `tools/localize_native.py` (`dirty_sets` outs, `shared_returns`) | `RENUT_LOCALIZE_SHARED_RETURNS=0` |
| 119 | A context-form member copy's write-backs narrowed to what is live after its call sites in its closure | `tools/reg_liveness.py` (site rows' after mask), `tools/localize_native.py` (`site_after_union`) | `RENUT_LOCALIZE_MEMBER_SITE_KEEP=0`, `RENUT_LIVENESS_SITE_AFTER=0` |
| 120 | At a join running straight into a call, a hand-over store only some edges need moves onto those edges | `tools/localize_native.py` (`call_joins`) | `RENUT_LOCALIZE_CALL_JOINS=0` |
| 121 | Seven busy functions still without a copy join the bulk list (PGO activity, unhooked, not members) | `app/src/cpu/hot/localized_bulk.txt` | their lines in the list (or `banjo_cpu_native_bulk` / their own keys) |
| 122 | An inlined member whose tree reaches the unknown takes its own functions' registers by reference; its caller hands over and takes back the rest around the call | `tools/localize_native.py` (`refs_ctx`, `dirty_sets` 'refsctx') | `RENUT_LOCALIZE_REFS_WITH_CTX=0` |
| 123 | No card flush in front of a call of a member sharing the caller's card run (its tree's sync points flush it) | `tools/localize_native.py` (member call text) | `RENUT_LOCALIZE_MEMBER_RUN_FLUSH=1` |
| 124 | XER's carry bit in the liveness (bit 201); its SO checked never set; hand-overs, reloads and write-backs of XER only where live | `tools/reg_liveness.py` (`CA_WRITE`, `CA_READ`, `xer_so_constant`), `tools/localize_native.py` (`reg_bit`), `app/src/cpu/banjo_hot_guest.cpp` (poison) | `RENUT_LIVENESS_XER=0`, `RENUT_LOCALIZE_XER_LIVE=0` |
| 125 | A by-reference member's real calls store only the references dirty at one of its call sites or changed in it since (dirty_sets' entry set, callers first) | `tools/localize_native.py` (`dirty_sets(entry=)`, the closure's order, `call_text`) | `RENUT_LOCALIZE_MEMBER_ENTRY_DIRTY=0` |
| 126 | Idea 91's checked assumption for every volatile register (an indirect call, hook or import reads only those a pointer's target reads on entry) | `tools/reg_liveness.py` (`INDIRECT_VOLATILE`, main()) | `RENUT_LIVENESS_INDIRECT_VOLATILE=0` |
| 127 | Busy members (a million entries in the counted run) inlined at up to four call sites with up to four times the inline limit | `tools/localize_native.py` (`hot_entries`, the forced set) | `RENUT_LOCALIZE_HOT_INLINE=0` |
| 128 | Indirect-call promotions refilled from pass 5's census at the 90 % bar (11 targets on 7 sites, 2 sites) | `app/indirect_promotions.txt` (`tools/indirect_promotions.py --min-single 90`, merged) | the list of idea 112 back (scratch copy kept) |
| 130 | A trap reads r3 / r4 only as a service trap (types 20 / 26); the divide-by-zero checks read their operand | `tools/reg_liveness.py` (`trap_use`, `trap_line_use`) | `RENUT_LIVENESS_TRAP_TYPES=0` |
| 131 | The context pattern's false matches (KeRaiseIrqlToDpcLevel and other argument-only imports) read their parameters | `tools/reg_liveness.py` (`ARGS_ONLY_IMPORTS`, `context_import`), `tools/localize_native.py` | `RENUT_LIVENESS_CONTEXT_NAMES=0` |
| 132 | Imports that run no guest code read their parameters and r1 / r2 / r13, not the non-volatile registers | `tools/reg_liveness.py` (`PURE_IMPORTS`, `import_use`) | `RENUT_LIVENESS_PURE_IMPORTS=0` |
| 133 | Host-named functions take the exit bound; a hooked callee's plain call sites feed its LiveOut (385 everything-LiveOuts to 60) | `tools/reg_liveness.py` (`HOOK_EXIT`, `pointer_only`, `hook_exit`) | `RENUT_LIVENESS_HOOK_EXIT=0` |
| 134 | dead_ctx_defs.py takes an import's reads and context test from reg_liveness.py (not ABI_IN and its own pattern) | `tools/dead_ctx_defs.py` (`import_in`, `context_export`) | `BANJO_DEAD_DEFS_IMPORT_READS=0` |
| 135 | MMIO loads and stores admitted into copies, the guard stopping and the card run flushing in front | `tools/localize_native.py` (`MMIO_COPIES`, `MMIO_LINE`, `atomic_stop`, `call_syncs`) | `RENUT_LOCALIZE_MMIO=0` |
| 136 | A callee that calls its root back joins the closure; the call back stays a real call of the root's symbol | `tools/localize_native.py` (`CALL_BACK`, `closure_of`, `call_reach`) | `RENUT_LOCALIZE_CALL_BACK=0` |
| 137 | A member's only call site inside a loop counts as two for idea 58's own locals (no temporary round trip per iteration) | `tools/localize_native.py` (`in_loop_call`, the member-locals rule) | `RENUT_LOCALIZE_MEMBER_LOCALS_LOOPS=0` |
| 138 | A changed by-reference temporary dead after the call is not stored back (the site's after mask) | `tools/localize_native.py` (`member_temp`) | `RENUT_LOCALIZE_TEMP_DEAD_STORE=0` |
| 139 | The bulk copy list refilled at 0.005 % of the PGO activity (18 functions, 0.14 % together) | `app/src/cpu/hot/localized_bulk.txt` | the lines marked (idea 139) taken out (scratch copy of idea 121's list kept) |
| 140 | No card flush before an import that cannot synchronise (TLS, IRQL, the acquire sides, status helpers) | `tools/localize_native.py` (`NO_FLUSH_IMPORTS`, `syncing_import`, `call_syncs`) | `RENUT_LOCALIZE_NO_FLUSH_IMPORTS=0` |
| 141 | Idea 140's imports are no flush points in the generated tree's card runs and leave callers quiet | `tools/gen_card_runs.py` (`no_flush_imports`, `syncing_imports`, `wrap_line`) | `RENUT_GEN_CARD_NO_FLUSH_IMPORTS=0` |
| 142 | A busy callee may take a full closure up to twice its line budget (idea 98's measure) | `tools/localize_native.py` (`closure_of`, `HOT_CLOSURE_FACTOR`) | `RENUT_LOCALIZE_HOT_CLOSURE_FACTOR=1` |

Tests: `tools/tests/store_cards_frame_pointer_test.py` (ideas 8 and 13), `tools/tests/inline_memcalls_signature_test.py` (idea 59), `sdk/tests/memcalls_test.cpp` (idea 64: 65-256 bytes), `tools/tests/card_range_test.py` (ideas 55, 65), `tools/tests/gen_card_runs_test.py` (16), `tools/tests/card_rules_batch1_test.py` (73, 75, 77, 78, 79), `tools/tests/localize_batch1_test.py` (80, 81), `tools/tests/r1_full_writes_test.py` (41), `tools/tests/pgo_hot_edges_test.py` (71), `tools/tests/indirect_no_cache_test.py` (72), `tools/tests/results_live_out_test.py` (51), `tools/tests/liveness_promoted_test.py` (66), `tools/tests/pgo_activity_test.py` (24), `tools/tests/switch_hot_bulk_pgo_test.py` (23, 24, 27), `tools/tests/pgo_cold_copies_test.py` (25), `tools/tests/hot_layout_pgo_test.py` (67), `tools/tests/card_groups_writers_test.py` (idea 4:
the hand-picked copies take the runs only through their header; every card writer still zeroes its group).

### Bugs the batch's checks found (fixed)

- Idea 99's step (`tools/r1_same_returns.py`) took out every `ctx.r1 = l_r1;` of a preserving root's running form when
  it made no real call, the hand-overs before members called in the context form included: those members then read a
  stale ctx.r1 (and with r1 handed over, ctx.r1 no longer holds the entry value at a return either). Idea 111's larger
  proof let sub_82536F90 qualify, and the guarded run b4verify caught its first call: sub_82536A38, a member in the
  context form, stored its float-to-integer conversion below the wrong stack pointer (memory 0x7031b490, copy 0xbe..,
  original 0x00..). The step now leaves a root alone unless every one is a return's write-back or the body's
  trailing one (`tools/tests/r1_same_returns_test.py` has the case).
- Ideas 63 and 72 tag indirect call sites `REX_CALL_INDIRECT_FUNC_AT_NC`, which `tools/localize_native.py`'s `CALL`
  and `ONLY_CALL` did not take for calls: in the copies those calls got no hand-over before them and no reload after
  (found 2026-12-09 reading the hottest copy, sub_82288400; every proxy number before batch1g was measured with it).
  Both now take every form `tools/indirect_calls.py` writes (`tools/tests/localize_batch1_test.py` checks them all),
  as do `tools/generated_code_census.py` and `tools/ssasr_native_gen.py`.
- A call and a return on one line (the generator's `REX_MUSTTAIL return f(ctx, base);`, which the copies split into
  `{ f(ctx, base); return; }`): the return wrote back only what was changed before the line, not what a member taking
  registers by reference changed in that call. The PC guard (run b1verify, 299 million calls compared) found it in
  sub_824AB7E0 (r3) and sub_82722768 (r4). The return now writes those back too (`RENUT_LOCALIZE_TAIL_REFS=0`: as
  before).
- The PC guard over the attract demos (run b2verify: 1,230 of 1,451 copies reached, 357 million calls compared;
  idea 92's store-card verify 0 changed under clean cards, idea 93's 87.7 million proven write-backs checked, 0
  differences) reported three collision routines (sub_8221AE70, sub_8221AC68, sub_8221BC58) storing a NaN with the
  other sign (0x7f.. against 0xff..). Their copies' statements are the originals' (compared line by line); the PC
  compiles the same vector float statements differently in the two forms (which NaN operand x86 passes on), the
  NaN-sign family sasrt-nx documented for registers. Not a batch change: no verify run had reached the game's levels
  before (docs/katamari-notes.md).
- The poison run over the attract demos (b2poison: banjo_hot_poison_dead, which now poisons the CR fields, CTR and XER
  the skip sets call dead too; 1,078 copies reached) played and drew the demos as before, with only those three
  NaN-sign reports: the dead-after-return claims of ideas 51, 68, 89, 91, 100 and 102 held.
- Pass 3 (ideas 101 and 104-106 built; 2026-12-10, b3verify / b3poison): the guard reached 1,231 of the 1,451 copies,
  compared 418 million calls and saw only the three NaN-sign reports above; the store-card verify, the r1 mirror and
  107 million link-register checks found nothing. The poison run found a gap in the guard itself: sub_8278B2B8's
  original called a copy that, poison on, filled its dead r4 with garbage, which nothing reads after the root either;
  the copy (that callee inlined as a member) kept r4's input, and the guard compared r4 because it skipped only the
  dead registers some member writes. It now skips every register dead after the root (RENUT_GUARD_SKIP_ALL_DEAD=0:
  as before). Idea 105's smaller LiveOut made that callee's poison reach r4.
- Pass 4 (ideas 107-112; b4verify / b4poison): 1,230 copies reached, 341 million calls compared; besides the NaN-sign
  trio, two copies differed (sub_82536F90, sub_822652E8): idea 99's step had taken out their r1 hand-overs (see the
  bugs below), fixed for pass 5. The poison run played the demos; it reported r7, r11 and r12 at four roots' exits
  (sub_822297E8, sub_8275FBC0, sub_8259BC10, sub_827A6740). The cause, found in pass 5 (below): each of those roots
  has a member that is a copy of its own, whose skip set calls the register dead after it; the guard's original run
  calls that member as its hooked copy, which poisons the register at its return, while the copy inlines the member
  and poisons nothing. The register is written at the guest level before the root returns, but the generator keeps
  that write in a leaf-local (r11 / r12 / a CR field as scratch), so its value at the root's exit is whatever the
  callees left in the reference code too; the root's LiveOut compares it only because its callers' liveness is
  conservative. Not a fault of the copies.
- Pass 5's copies (ideas 111 and 114-122): idea 122 put 8,072 members (each header counted) that had been in the
  context form for something unknown in their trees into the reference form, which left no member for "mentions or
  changes everything" (the rest: 9,436 by reference as before, 2,030 not inlined); idea 118 wrote 851 shared exits
  back per edge (1,479 edges with their own write-backs); idea 120 moved 1,143 hand-over stores onto the edges of 189
  joins; idea 119 left 385 write-back registers out of 193 member copies; idea 111 kept r1 after 5,055 real calls
  (287 with the strict proof); idea 117 gave 477 functions the counted run's activity; the import refusals of the
  closures went from hundreds to 4 (ExTerminateThread). The first try stopped: idea 119's union met a save helper
  member (__savevmx_123, no address) and is now told it is unknown.
  b5verify (720 s of the attract demos with every copy guarded): no difference besides the NaN-sign trio of the hand
  natives (as in passes 2-4); pass 4's two are gone. The "stores before the stop" warnings are the known kind (the
  same roots since pass 2: a global another thread changes between the passes; not acted on). b5poison: the four of
  pass 4 and five more of the same cause (r11 at sub_82681300, r12 at sub_82720850 and sub_82421400, cr6 at
  sub_826CAA58 and sub_826CE6B8): each root has a member that is a copy of its own and poisons that register when the
  original run calls it (checked for all nine). Ideas 111 and 114-122 in.
- Pass 6's copies (ideas 113, 123-125; 126 inert, see below): idea 125 found 19,265 references clean on entry in 17,508
  member copies and left 108,552 hand-over stores out of their real calls; idea 123 took the flush from in front of
  20,348 member calls; idea 113 left 1,485 registers in ctx in 451 functions (b5count's executed instructions, 2,113
  functions entered); idea 124's whole-tree check held (XER's SO never set) and XER's write-backs in the copies went
  from 1,408 to 498. b5count's hand-over statements (ctx loads and stores in the headers, each weighted by
  its block's entries over 420 s): 20.9 billion register loads and 19.7 billion stores of general registers, 6.2 / 3.6
  billion of vector ones, 3.9 / 3.1 billion of float ones; the busiest lines are polymorphic calls and calls into
  functions whose trees make one (v0-v13, f1-f13 handed over at each), which is what idea 126 goes after.
- Idea 126's first check kept nothing: every volatile register was read on entry by some function a pointer reaches.
  The readers were three precision gaps of the liveness, not real reads: sub_828AE568's setjmp counted as reading
  every register (reached by a chain of 21 calls from such a function: f0-f13, v1-v4, v32-v63), and lvlx / lvrx and 34
  vector forms such as vmrghw counted as reading their destination (sub_8250B1B8: v0, v8-v13; sub_82759780: v5-v7). A
  setjmp's snapshot is a host copy (`env = ctx`), so it needs a register exactly when it is live after the call; the
  forms write their whole destination from their listed operands (checked against the generated code). Fixed in
  tools/reg_liveness.py (each with a key), for pass 7; vupkd3d128 and three rare forms joined the list after a second
  look. With them the check keeps f0, f7-f13, v0, v2-v8 and v10-v13 (r0 and r3-r12, f1-f6, v1, v9 and v32-v63 are read
  on entry by some function a pointer reaches); the register-sites a direct call need not hand over went from 79k to
  822k float and 2.67M to 4.11M vector, an indirect call's from 415k to 651k. v32-v63 are read by sub_829E70A8, which
  stores all 128 vector registers to a buffer (a full context save, reached from sub_82594988 through four calls).
  The base's older, unchecked assumption (port 121: no pointer target reads v0 or v32-v63 on entry) rests for this
  game only on that snapshot, whose saved values are garbage by the convention; noted, not changed.
- Pass 6's PC runs did not happen: the drive that holds the only copy of the game data
  went offline between 11:53 and 13:18 on 2026-12-10, and b6verify only
  logged "--game_data_root does not exist". The chain was stopped before tools/hot_insns.py could pair pass 5's
  counts with pass 6's maps. Pass 7 (ideas 126-128 on top of pass 6) is generated and built with pass 5's executed
  instructions and entries; its PC runs cover passes 6 and 7 together once the drive is back.
- Pass 7's copies (ideas 126-129 on top of pass 6): idea 126's check in the pipeline kept the same registers as the
  diagnostic runs (f0, f7-f13, v0, v2-v8, v10-v13); the register-sites a direct call need not hand over went to 948k
  float and 4.74M vector (pass 6: 79k and 3.15M), an indirect call's to 651k (415k). Idea 127 inlined 17 busy members
  at 42 call sites. Idea 129's check kept the whole margin (every one of r4, f2-f4 and v2-v4 is read after some
  indirect call); see below. Idea 130 came after the pipeline's liveness step and waits for pass 8.
- Idea 121 took effect for three of its seven functions only: sub_82530B60, sub_82530A10, sub_825308C8 and
  sub_82530948 were refused as copies ("cannot be a copy: REX_MM_STORE_U32" / "REX_MM_LOAD_U16": their may-be-MMIO
  accesses), which the pipeline only logged. Idea 135 admits those forms; until a pass with it runs they stay out.
- Pass 8's copies (ideas 130-142 on top of passes 6 and 7; generated 2026-12-10 14:58, the PC runs still waiting for
  drive E:): every idea of the pass changed the output. Idea 135 put 276 MMIO accesses into copies (the four functions of
  idea 121 are copies now: 1,476 bulk copies, none left out); idea 136 let 10 callees that call their root back join;
  idea 137 counted 806 single call sites inside loops as two; idea 138 left 215 dead temporaries unstored; idea 142
  took 55 busy callees past a full budget; idea 127 inlined 20 members at 51 sites; idea 125 left out 117,268 hand-over
  stores; idea 140 took the flush from 118 more real calls (3,648); idea 141 made 20 more generated functions quiet
  (10,200); the liveness (ideas 130-133) let a direct call skip 370k general, 979k float, 4.84M vector and 727k CR / CTR
  register-sites (pass 7: 364k, 948k, 4.74M, 710k) and an indirect call 660k (651k). Members by reference: 9,783 plus
  8,425 with the unknown at their calls (pass 7: 9,440 and 8,082).
- Pass 8's PC checks (b8verify / b8poison / b8count, 2026-12-10 16:21-16:53, drive E: back): b8verify reached 1,354
  copies and compared 472 million calls (pass 5: 1,335 and 474 million) with no copy difference; only two of the hand
  natives' NaN-sign trio showed. b8poison: the known kind only, three new of the same cause (r0 at sub_822440C0 and
  sub_82246A98 through their members sub_8221AC68 / sub_8221AE70; r4 at sub_8278B2B8 through sub_8278B190, one of idea
  127's newly inlined members). b8count's hand-over stores per member entry against b5count's: vector 1.22 -> 0.33,
  float 1.08 -> 0.47, XER 0.069 -> 0.015, general 6.7 -> 6.3 (all together -22 %); the text-level loads per entry rose
  (dead reloads GCC drops are counted, and b8count ran beside the proxy's compile: 1.86 billion member entries against
  2.92). Ideas 113, 123-128 and 130-142 in: batch 1 holds 100.

- Looked at and left (2026-12-10): bounding an indirect call's argument registers by the targets possible at its
  vtable slot (lwz r11,0(r3); lwz r11,N(r11); bctrl, 10,777 of the 12,610 indirect sites). The ceiling is large
  (skippable hand-over register-sites, general 318k to 596k, float 79k to 749k, if no pointer target read r5-r10 or
  f1-f13), but the game has no RTTI of its own (107 CRT type names), so table starts are unknown: with any start
  inside a run of code pointers in data (one run is 1,033 entries) every slot's possible targets read every argument
  register, and the 5,833 functions whose addresses code builds (lis pairs) do too. 2,221 functions genuinely read r7
  on entry. Variadic prologues (57: `std r4-r10` into the caller's save area) were the other source of r5-r10 reads;
  leaving them out needs each call site's format string counted (+3.6 % skippable general sites), not done.

- The register analyses saw no call in tools/inline_leaves.py's `REX_INL(sub_X)(ctx, base);` (leaf_dead_stores.py's
  CALL pattern), so a standalone run on a finished tree missed what a tiny leaf reads (found by the audit of the
  blacklight_reswitch ports: that tree lost a `lis r4,1` in front of one and crashed at boot). post_codegen.py takes the
  form back out before every analysis, so the pipeline was not hit; this batch's diagnostic runs of
  tools/reg_liveness.py on the finished tree were. Fixed: the pattern takes the form as a call of sub_X
  (tools/tests/lds_inline_leaf_call_test.py).
- The copies grew past what GCC can build in reasonable time (found 2026-12-11, when the batch's Switch build ran for
  hours): every member of at most the inline limit's lines is forced inline at each of its call sites, and each copy
  of a forced member copies its own forced members again. The batch's bigger closures (ideas 27, 98, 127, 142) took
  in trees where that multiplies: sub_8279F0B0's 15,002 header lines came to 176,492 once inlined (sub_82681300's 64
  lines 637 times), 30 copies passed 30,000 lines, banjo_hot_guest.cpp ran four hours under GCC (two minutes before
  the batch) and one of its copies alone over 30 minutes. Fixed: tools/localize_native.py holds every function a
  header emits (its root, each member kept out of line) to 24,000 inlined lines; while one is over, the forced member
  with the most duplicated lines in it is kept out of line instead (called in the context form, compiled once). 32
  headers kept 40 members out of line; their largest functions came to 422,494 lines from 1,600,917. A member
  inlined once is never taken out. `RENUT_LOCALIZE_INLINED_CAP` (0: no cap); tools/tests/localize_inlined_cap_test.py
  checks every header the tool wrote.

## Batch 1 on the console (2026-12-11)

The batch's Switch build (pass 9 plus the inlined-size cap; ports 670-708 merged; plain, no PGO or LTO) against the
NRO before the batch (base of 2026-12-09), Beautiful Katamari's attract loop with no input, handheld (CPU 1020 MHz),
log and profiler on in both. ABBA (runs 1-4, 5 min each), then runs 5-7 (the batch build with port 674's
`thread_condition_lock_spin` 0, 64, 0) and runs 8-9 (both builds with `switch_profile_stacks`). The 10 s windows lined
up by time (both builds play the same attract sequence), a thread's CPU a frame = its CPU in the window / the frames:

| Stretch | Frame rate | Main XThread | XT@82225E10 (draw and job work) | XT@8252F298 | renut render | all threads |
|---|---|---|---|---|---|---|
| Demo 1 (windows 14-18) | +0.5 % | +1.2 % | +12.9 % | +1.4 % | -17.4 % | -0.9 % |
| Demo 2 (windows 23-25) | -0.7 % | +0.9 % | +12.6 % | +10.5 % | -18.1 % | +2.0 % |
| Menus (windows 1-9) | +0.2 % | -11.7 % | +5.4 % | +7.3 % | -1.6 % | -11.9 % |

- Port 674's lock spinning is not it: with it off (runs 5 and 7) XT@82225E10 is +12.4 %, with it on +12.7 %.
- The sampled runs (8 A, 9 B) by kind of code: on XT@82225E10 the copies and the generated code took 27.4 points of
  a core in A and 30.4 in B (+11 %), Renut's host code 10.5 and 11.2; on the main thread the game code went from 54.2
  to 53.1 points (-2 %). The closures moved code between symbols (sub_82738260 now inside sub_82746B70, which went
  from 2.0 to 7.6 points), so a function-by-function reading needs builds with parts of the batch switched off.
- `rex_card_mark_cold` (idea 70's out-of-line card mark) took 1.2 points of the main thread and 0.6 of XT@82225E10:
  the marks it was made cold for are not rare there.
- The render thread's -17 % is the merged render-thread ports (670-708), not this batch.

So the batch as built gave the game code nothing net: about 2 % less on the main thread, about 11 % more on the
thread that runs the game's draw and job work.

**The fix (port 709, 2026-12-11; the user: "give up on batch 2 and try to fix this issue").** Two builds against
the batch's (B), in one session, B C D D C B, two runs each: C = B with the closure growth off (ideas 98, 142,
127), D = C with idea 70's card mark inline. sub_82746B70 is 16 KB in C (157 KB in B), the NRO 76 MB (93 MB).

| Stretch | Build | Frame rate | Main XThread | XT@82225E10 | XT@8252F298 |
|---|---|---|---|---|---|
| Demo 1 (windows 14-18) | C vs B | +2.2 % | -2.2 % | -12.2 % | +1.4 % |
| Demo 1 | D vs B | +3.1 % | -4.2 % | -14.1 % | -13.2 % |
| Demo 2 (windows 23-25) | C vs B | +1.0 % | -5.1 % | -15.3 % | +2.5 % |
| Demo 2 | D vs B | +1.7 % | -6.1 % | -17.9 % | -3.2 % |

Each pair of runs agreed within about 1 %. Against the NRO before the batch (the first session's runs 1 and 4) D's
main thread is 3-5 % lower a frame and XT@82225E10 4-8 % lower: with those four parts off, batch 1 is a gain. Port
709 turns them off by default (their keys stay; docs/off-by-default.md section 18). Batch 2's work so far (ideas
143-145) is set aside, untested, outside this repository.

Port 709's build (the same code as D, byte for byte: post-codegen left all 1,872 generated files as C had them)
on the PC: the verify run compared 555 million calls of 1,355 copies with the three known NaN-sign differences
only; the poison run showed the guard's artifacts seen before and one new of the same kind, sub_82536F90's v31
(its call back to itself, idea 136, goes through the hook in the original form, where a poison run fills the
nested call's dead registers, and straight to the copy in the copy's; nothing is poisoned in a normal run).
Ryujinx: 60 fps into the save menu, the picture right.

## Batch 3: 39 ideas (the user, 2026-12-13: "work on a batch of another 100 codegen improvements"; ended the same day at the user's word)

Batch 2 was given up (branch batch2-parked). Batch 3 starts from better measurements than batch 1 had, and they moved it:

- **Exact run counts.** Every instruction of the PGO + LTO build, counted on the console by a BOLT-instrumented build
  (docs/bolt-switch.md): 6.1e11 instructions of game code in 24 minutes of title and demos, 7.35e11 with the hand natives.
- **The A57 model.** Those blocks through llvm-mca: 70 % of the core's cycles wait on dependence chains, not on the width;
  a fifth of them are the XDK's dot products and the shuffles around them.
- **Where the console's samples are** (the release build, CPU at 1963.5 MHz): 59 % of the main thread's at loads, 12 % at
  stores, 11 % integer, 10 % floating point. About twenty loads alone hold 30 %: the game waits for memory.
- **A cache-miss census** (idea 173, below), which says which pointers those loads follow and what would have fetched them.

| # | Idea | What it does here |
|---|---|---|
| 146 | Dot products merged into vectors whatever register holds them (`tools/dot_merge.py`) | The XDK's matrix code makes each element as a broadcast dot product and merges four. `vec_dp_merge.py` needs the registers dead and matched none of Katamari's 5,632; here the products stay in a temporary and the compiler drops the sums nothing reads: 1,146 pairs, 15 quads |
| 147 | The hand natives' matrix products without the transposition and the pairwise adds (`rex/ppc/vec_matrix.h`) | A row of the product is four multiplies and three adds of whole lanes, the same products and sums in the same order: three chained products 308 -> 107 modelled cycles; the transform chain's 480 pairwise adds -> 60 |
| 148 | The natives' signalling-NaN tests on whole vectors | 2.8e9 lane moves to integer registers gone |
| 149 | Idea 147's form found in generated code: the lanes of every register followed through the transposing merges | 396 matrix rows; `if`s, `else`s, `#if` parts and plain blocks in between are read through |
| 159 | Unaligned vector loads (lvlx, lvrx, vor) whose two addresses are in different registers as one load (`tools/vec_unaligned_loads.py`) | `tools/guest_values.py` follows the integer registers as symbols through the whole function, loops included: 797 more loads than port 438's 452 |
| 160 | Store cards: each store tests its own address, no card run, no flush at calls and returns | Counted: 8.2 G range tests for 14 G stores, seven in ten on a page whose card is never read; 11.4 % of all instructions |
| 162 | Five passes over the machine copies saw none of their roots (the line opens with `BANJO_HOT_ROOT_SPEC` since batch 1) | Card groups: 26,658 stores share 5,385 checks (11,590 shared 2,816); vector copies as bytes 6 -> 530; stack round trips forwarded 302 -> 1,074 |
| 163, 164, 195 | The page test as one compare with an encodable constant, made once, not ahead of a page compare | `lsr; cmp #0x7f, lsl #12; b.cc` |
| 168 | No test of the flush mode in front of vector code: with the one mode every guest thread sets it at its start | 0.9 G tests |
| 169 | The guest clock (mftb) read inline: one cache line of shared state, no call | 3,700 reads a frame |
| 173 | The cache-miss census: a PC build (`RENUT_MISS_CENSUS`) with the Switch's caches modelled under every guest access, each miss charged to the load that fetched the pointer (`app/src/cpu/miss_census.h`, `tools/miss_report.py`) | Katamari's object list is walked several times a frame and lies 1,840 bytes apart, always: 26 % of the misses a stride prefetcher does not cover are behind one `lwz r31,1500(r31)` |
| 174-177 | What a pointer's target is about to miss, asked for ahead (`tools/prefetch_ahead.py`): the object a fixed distance on, the array's entry further on, the list's next node, or the target's own lines together | The rules come from the census (`miss_report.py --rules`), a game's own file (`app/src/cpu/hot/prefetch_ahead.txt`); nothing without it. The biggest single gain of the batch ("What the prefetches taught", below) |
| 197 | Prefetch through an array's entries: rule `via <step> <field> <offsets>`, the next entry's pointer at <field> followed, its line asked for a visit earlier | Found where a pointer's own place is a fixed field of an array's entry |
| 203 | A visit's lines split by the A57's miss buffers (`2032f`): the first needed into the L1, the rest into the L2 only | Samples on prefetches 7.1 -> 3.1 % of the main thread |
| 204 | The census as a timing model (`app/src/cpu/miss_model.h`): the window, six line fill buffers, lines on their way, chains of pointers; what is counted is the time a thread stands still | Fitted to five builds on the console: the main thread's time to 0.2 % of a core ("How good the model is", below) |
| 205 | Console samples named by guest instruction (`tools/console_waits.py`, CMake `BANJO_SWITCH_GAME_LINES`) | Found idea 207 |
| 206 | Traces of the game replayed through that model with any rules (`tools/miss_replay.cpp`, a second a set), and the rules searched for by themselves (`tools/prefetch_tune.py`) | "Tuning a game's prefetches", below |
| 207 | The interlocked loops (`lwarx; addi; stwcx.; bne-`: reference counts, locks) as one exclusive load and store, the line asked for to be written (`tools/interlocked.py`, `rex/ppc/interlocked.h`) | 3,732 adds and 28 exchanges, nearly every lwarx loop of the game; 3 to 4 % of the draw thread's samples were on them |
| 208 | A walk's own next lines (rule `ahead`), for any plain load | Most of the search's rules are these |
| 215 | Stores that change nothing are not made (`tools/silent_stores.py`): the census counts how often each store finds its value in place; at a game's list of those the word is compared first | 69 % of the stores' L2 misses are at such stores; a loop that clears a flag in every object (99 % already clear) 2.15 -> 1.56-1.70 % of a core |
| 222 | The text loops (181 to 183) look at eight bytes in place; what goes on from there, strlen and memcmp are one function each | 81 % of 100 million compares end within three bytes (a search through a table of names): the loop pasted into 779 places cost the large functions around them registers for nothing |
| 223 | A guess into a page that is only not mapped in its view maps it, and the report counts the guesses that fault | 1,000 to 4,400 faults a second gone; draw thread about -9 -> -11 % |
| 227 | Rules along a path of two or three pointers from an array's entry (`path2`, `path3`) | The search takes few; nothing that shows alone |
| 230 | One test of the address view for all lines of a target, not one a line | Two to three instructions fewer for each further line of every rule |
| 218 | The search leaves out the threads that hardly wait and keeps the traces loaded | Four times as fast |
| 179 | A float spread over a vector (lvlx, vspltw) as one word load | 283 |
| 181-185 | The compiler's inlined strcmp, strlen, memcmp, memcpy and strcpy loops eight bytes at a time (`tools/byte_loops.py`) | 1,629 loops; the loop stays and makes its last turn itself, so its registers and its way out are its own |
| 189 | A float store swaps its bytes into a register of its own | Tied to the value's, GCC copied a value used again first: `fmov s, s`, 0.28 % of all instructions |
| 190 | The hand natives' barriers that kept arithmetic on its side of a flush-mode switch, empty where there is no switch | 99 % of the game code's vector register copies were theirs; with 147 and 188 the transform chain went from 4,359 instructions to 2,961 |
| 188 | The hand natives leave the registers something reads after them (`tools/hand_live_out.py`, the whole-program liveness) and no dead stack frame | The transform chain -14 % instructions, the box test -30 %; the box test's matrix from the registers instead of through the stack (a 16-byte load of two 8-byte stores waits on the A57) |

### What the prefetches taught (console, 2026-12-13)

1. **Count exact byte offsets, not lines.** Objects 1,840 bytes apart lie on 64-byte lines in four different ways; an offset
   rounded down to 64 asks for the line before the one the game reads more often than not.
2. **Only loads.** The A57's store buffer hides a missed store; a prefetch of it waits for one of the few miss buffers, and the
   wait shows on the `prfm` itself. A loop that only writes (11 accesses a turn) got slower, 19 entries ahead too (build B5:
   3.7 % of the main thread on that one prefetch, nothing saved). But a load that follows a missed store onto the same line
   waits for it, so it counts as a miss.
3. **The A57 has six line fill buffers, and a prefetch that finds them full waits.** Seven lines asked for at once at each object put
   7.1 % of the main thread's samples on prefetches, ten put 11 % there. The lines an object needs first go into the L1, the others into
   the L2 only (`f`, idea 203): 3.1 %, and 4 % less time in the thread.
4. **A rule inside a function that a hand native replaces never runs.** `REX_PF_SITE_<address>` hands it to the native.
5. **A guess must not be able to do harm.** `list`, `array` and `via` read a word the game has not read yet. Build B7 ended two minutes in:
   an array's entry behind its last one held 0xFFE2C3A2, and its field was read. Now a guess is followed only where a guest object can
   lie (aligned, 0xA0000000 to 0xFFCFFFFF), and its load is in a table the Switch's exception handler knows (`rex_spec_load`,
   `SkipSpeculativeLoad`): if it faults it gets 0, nothing is committed and the program goes on. And a fault is dear: in builds B8 and B9
   1,000 to 4,400 guesses a second met a page that was there but not mapped in that view, each a way through the kernel, and ate some
   of what the rules saved the draw thread. The handler maps such a page now, so it happens once; the report
   (logs/rex/rex_profile.log, "look-aheads' reads") says which load's guesses still fault. The first frame makes one such read on
   purpose and logs it ("[prefetch] a look-ahead's read where nothing is"). The PC reads no guess at all.
6. **What the last walk had there does not pay,** though seven to nine of ten pointers come again in the same order: a table by
   node (32 KB) missed the cache as often as the nodes; a record of the order, edited as the list changes, cost 12 % of a
   core on a draw list that reorders; the order alone saved less than its upkeep. Taken out. (228, later the same day: a log that
   is only written at its end and read back a round later, for the loads no fixed distance reaches. No gain that shows either: 228 below.)

### Tuning a game's prefetches (any game, on the PC)

The guide for a port, with every command: [memory-predictor.md](memory-predictor.md). In short:

1. A census build: `cmake -DRENUT_MISS_CENSUS=ON` in a PC build folder of its own, the Switch's processed `app/generated`. Run it
   with `--banjo_cpu_enhancements=false` (the copies are not counted) to a busy place in the game; it runs at a few frames a second.
2. `touch logs/miss_trace.go` beside the program: some seconds later `logs/miss_trace_1.bin` holds 36 million accesses (432 MB).
   Two or three at different places, the last one for the test.
3. `clang++ -std=c++23 -O3 -static -Iapp/src tools/miss_replay.cpp -o miss_replay.exe`, then
   `python tools/prefetch_tune.py trace_1.bin trace_2.bin trace_3.bin --sites logs/miss_trace_sites.txt --gen app/generated --raw
   <the raw generated code> --replay miss_replay.exe --out app/src/cpu/hot/prefetch_ahead.txt` (half an hour on 16 threads).
   It prints what the rules are worth on the trace the search did not see.
4. `tools/post_codegen.py`, the Switch build, and the console has the last word.

**How good the model is.** With 10 lines on their way into the L1, 8 into the L2, 160 cycles for a trip to the memory, a window
of 16 accesses and 6 of the L2's 16 ways for the game, it says for the main thread, in % of a core:

| | no rules | B4 | B5 | B6 | B8 |
|---|---|---|---|---|---|
| console | 30.5 (estimated) | 27.0 | 27.2 | 25.9 | 25.2 |
| model | 30.5 | 26.9 | 27.3 | 26.0 | 25.1 |

Of the draw thread it promises too much (B8: -13 %; the console: nothing that shows over the noise). There the rules do empty the loads
they aim at (two loads of one function 0.86 -> 0.22 % of a core), but most of that wait moves into the look-ahead's own reads.

### What is universal, and what the write checks cost (console, 2026-12-13)

Plain builds, CPU 1963.5 / GPU 691.2 / memory 2733 MHz, handheld. CPU seconds of each thread over 190 s of the title's attract loop, from just
before its first gameplay demo to just after its third, the title screens between them included:

| Build | Main thread | Draw and job thread | All threads |
|---|---|---|---|
| A, before batch 3 (two runs) | 76.8, 75.7 | 56.5, 56.4 | 181.1, 179.1 |
| U, the universal ideas alone: no prefetch rules, the hand natives' 147, 148 and 188 off; before 207 and 215 | 71.0 (-7 %) | 52.5 (-7 %) | 167.9 (-7 %) |
| B4, the first rules that held | 59.7 (-22 %) | 51.0 (-10 %) | 155.8 (-13 %) |
| B6, the lines split between L1 and L2 (203) | 56.8 (-25 %) | 52.4 (-7 %) | 154.8 (-14 %) |
| B8, rules found by the search (206), interlocked loops (207), safe guesses | 55.5 (-27 %) | 51.8 (-8 %) | 151.7 (-16 %) |
| B9, the search with the fitted model, silent stores (215) (two runs) | 54.9, 54.2 (-28 %) | 51.9, 51.0 (-9 %) | 153.8, 150.1 (-16 %) |
| B9f, the guesses' pages mapped at the first fault | 55.5 (-27 %) | 50.3 (-11 %) | 150.7 (-16 %) |
| B11n, rules along paths (227), one view test a target (230), the text loops (222) (two runs) | 54.8, 54.2 (-28 %) | 50.6, 50.4 (-11 %) | 150.5, 149.6 (-17 %) |
| B11, the same with 20 learned rules (228, 229) (two runs) | 53.6, 54.8 (-29 %) | 49.7, 50.4 (-11 %) | 147.9, 151.1 (-17 %) |

- **Two runs of one build are up to 2.4 % apart** on the main thread, and from B8 on all builds lie within that. The renderer's code is the same in all of them, and its
  thread lies between 0 and +5 % of A's, by where the linker put it. No change of a per cent or two can be judged from one run.
- **A first version of this table was wrong.** It took CPU milliseconds a frame from the 10 s reports that lay wholly inside a demo (-30 % on the main thread, -13 % on
  the draw thread for B9f). A demo's load runs from 6.4 to 9.6 ms a frame, so what such a report says depends on where in the demo it falls: the same
  file, started some seconds later, read +3 % on the main thread and +4 % in all. Whole scenes only.
- A limit test, build N (B5 without a single store card; the renderer then hashes what the cards told it, render thread +61 %): the main
  thread 2 to 3 % lower, nothing elsewhere.
- The hand natives are Katamari's alone and do not count for the batch (the user: no hand-written natives).
- Samples of build B8's main thread: 75 % at loads and stores, 15 % at all arithmetic together. What is left to win is memory.
- **A limit test first.** Build N has the store cards' whole cost taken out, and it is worth 2 to 3 % of the main thread and
  nothing elsewhere, though the cards were 11 % of the instructions: the processor does them while it waits for memory. The
  ideas for cheaper cards (161: marks at a loop's exit; 165: fewer tests) could not have paid and were dropped unwritten.

- Waiting for *code* is real too: samples pile up on the last and first instructions of a 64-byte line and at function entries, about
  12 % of the draw and render threads and 6 % of the main thread. But it is spread over hundreds of functions, half of it in the
  renderer and the system's code, and 9 MB less code (build N) changed nothing: no idea for the generator in it (219, dropped). Nor in the registers the compiler runs out of (5 % of the
  instructions are accesses to its stack, 1 % in inner loops: 221), the calls through pointers (nine instructions each: 225) or
  the second swap of a word (0.8 %: 224).

Tried on the console without a gain, left behind a switch: 228 and 229, the learned rules (`log`, `logat`; [memory-predictor.md](memory-predictor.md)): the pointers of a load
written down in the order of the visits and read back a round later, 80 to 100 % right up to eight visits ahead. The model said -2.7 % for the main thread, the console -0.6 %
(two runs of each build).

Dropped: 150 (the vector compares' record form: port 71 has it), 178 (the remembered orders, above; before that: one transposition shared by several rows: no
instance), 180 (cards shared between registers that point into one object: 10 of 3,771 in straight code), 187 (the double
byte swap where a word is used as 32 and as 64 bits, 0.7 %: the compiler's own doing, an opaque swap loses more), 167 (the
address mask of vector accesses to the stack: a fifth of them, 0.1 %), 161 and 165 (build N, above), 198 to 201 (the C runtime's fill, copy
and search loops eight or sixteen bytes at a time: they run 0.1 % of the accesses here).

## Batch 4: 26 ideas (the user, 2026-12-14: "work on a batch of 50 cpu codegen improvements, no improvements to the predictor or hand written natives only universal improvements"; "add more assembly in places"; from the middle on the shared runtime too; ended the same day at the user's word)

Base ports 764 (the generated code) and 765 (the runtime). Everything is exact and on; each has a switch. Evidence: 36,000 console samples of
the build before, every running instruction counted by the statement it came from (`tools/hot_arm_compare.py`), and the same samples
by host function.

| # | Idea | What it does here | Switch |
|---|---|---|---|
| 231, 232 | The stack pointer's arithmetic in 64 bits, its range and its alignment told to the compiler (`tools/late_forms.py`, `stack`) | Two ways to the same stack slot are one address again: instructions of the busy functions -0.9 %, their code -0.9 % | CMake `RENUT_STACK_RANGE`, `RENUT_LATE_FORMS` (environment); `RENUT_LATE_FORMS_CHECK` looks in a PC build whether the range holds |
| 233, 249 | The text loops' shared halves in assembly that changes seven registers (`sdk/src/core/quiet_calls_switch.cpp`, `rex/ppc/byte_loops.h`) | A name search -9 % code; all -1.0 % | CMake `RENUT_QUIET_TEXT` |
| 234, 245, 247 | A store's card test as a sign bit; the marking once, in assembly with an entry for each register; the compare-and-swaps' cards the same way | -3.4 %, code -2.1 % | CMake `RENUT_CARD_BIT_TEST`, `RENUT_QUIET_CARDS` |
| 235, 236 | slw, srw, sraw as one 64-bit shift; cntlzw as CLZ | code -0.3 % | `RENUT_LATE_FORMS` |
| 238, 239 | The guest clock's numbers on one line by one pointer, both products at once (`rex/chrono/guest_clock.h`) | -0.4 %; its busiest function -15 % cycles | - (the same counts: tools/tests/guest_clock_line_test.cpp) |
| 244, 246, 248 | One call a site for an indirect call, the search shared; a promoted call's last branch out of line (`tools/indirect_calls.py`) | -5.5 %, code -12 % | CMake `RENUT_INDIRECT_SHARED`; `RENUT_LATE_FORMS` |
| 250, 251 | A plain range test in two compares; the natives' card marks by the short test | - | - |
| 252 | The second and third target of a promoted call hand over only what they read (`tools/reg_liveness.py`, `tools/localize_native.py`) | 4,287 register stores there were unfiltered | `RENUT_LOCALIZE_EXTRA_TARGETS=0` |
| 253 | An interlocked add gives its old word and its sum out of one loop (`rex/ppc/interlocked.h`) | - | CMake `RENUT_INTERLOCKED_PAIR` |
| 254 | Calls of tiny functions as their text in the machine copies (`tools/tiny_calls.py`) | 1,463 calls of 103 functions, a quarter of the busy functions' real calls; one in ten was to a function that only returns | `RENUT_TINY_CALLS=0` (environment), CMake `RENUT_TINY_CALLS` |
| 261 | The two interrupt-level changes around every spin lock inline (`rex/kernel/level_imports.h`) | 255 sites, less code than the calls | with 254 |
| 255 | A semaphore's count and its slow waiters in one atomic word (`rex/thread/semaphore_word.h`) | A wait that finds a unit, a poll that finds none and a release nobody waits for take no mutex | key `thread_semaphore_fast` |
| 256, 257 | NtWaitForSingleObjectEx and NtReleaseSemaphore answered at the import when there is nothing else to do: one gate word holds every reason not to | Katamari's job system polls a semaphore 30,000 to 200,000 times a second, 58 % of the busy functions' kernel calls: ~700 instructions and ten atomic operations -> ~50 and three | key `kernel_wait_fast` |
| 258 | Every declaration after rex/platform.h hidden on the Switch | No address table (GOT) in front of a variable of another file: one file 426 -> 6. It was 5 % of the render thread's samples and 1.3 % of the draw thread's. An LTO build does it by itself | CMake `RENUT_HIDDEN_SYMBOLS` |
| 259 | The runtime's busy variables side by side, by who uses them (`tools/hot_data.py`, `tools/hot_data_ld.py`, `app/config/hot_data.txt`) | 713 variables that lay on some 440 cache lines in 9 KB; a variable one thread writes and another uses stays where it was (false sharing). Loads of globals were 15 % of the render thread's samples, 4 % of the draw thread's, 1 % of the main thread's | CMake `RENUT_HOT_DATA` |
| 260 | The profiler's counters looked at before the call that adds to them | One call less a lookup in a release | - |

All of the generated code's together: the busy functions' instructions -8.4 %, their code -18.5 %, all game code 38.2 -> 32.1 MB (-16 %), the
NRO 78.5 -> 72.2 MB.

**On the console** (Beautiful Katamari, handheld, plain builds, CPU 1963.5 / memory 2733 MHz, 2026-12-14): CPU seconds of each thread over the
same 190 s of the title's attract loop with its three demos (the method of batch 3). The old build ran twice, each new one once; two runs of
one build are up to 2.4 % apart. The GPU clock differed (it does not change these threads' work: the demos ran at 60 to 61 fps in every run).

| CPU seconds | Before (two runs, GPU 691) | 231-251 (GPU 691) | 231-261, the import path shut (GPU 922) | All 26 (GPU 614) | Change |
| --- | --- | --- | --- | --- | --- |
| Main thread | 54.83, 54.24 | 53.71 | 52.15 | 51.85 | -4.9 % |
| Draw thread | 50.59, 50.37 | 49.93 | 49.19 | 45.95 | -9.0 % |
| Job thread | 9.73, 9.07 | 9.03 | 8.68 | 8.20 | -13 % |
| All threads | 150.47, 149.61 | 148.40 | 146.34 | 140.95 | -6.1 % |

The generated code's sixteen ideas of the second column give about one per cent, inside the noise, for 16 % less code. The runtime's ideas give
the rest: the last column differs from the one before it only in the job system's polls going through the import's own path (handle lookups 40,000
to 200,000 a second -> 2,000). In the third column they did not yet: the path waited for `kernel_handle_lookup_striped`, which is off by default; it no
longer needs it. That run showed it in the profile's lookup count: look there first when a port gains nothing from idea 256.

**Why so little for so much code.** Half of the main thread's samples are at loads of the game's own data, its own hand natives
aside another 2.4 % at the runtime's. Instructions that go were mostly ones the core did while it waited. What is left to win in the generated
code is small; a game's own rules for the memory predictor ([memory-predictor.md](memory-predictor.md)) go at the waiting itself.

**Tried and dropped:** one byte swap for a value used as address and as number (GCC makes two; no gain by hand); r1 and r3 to r7 passed in registers
between copies (+0.3 to +0.8 %); the context and the base handed back by a callee (+2.8 %); other ways to write the card test (the same
code); float compares in single precision and integer to single without the double (GCC does both where it can see them); critical sections
and spin locks inline at their sites (+0.3 to +0.6 % code, too rare to show); the 360 compiler's fabsf through memory as FABS (473 sites, no change).

**Found on the way, not done:** two thirds of the link register's write-backs at a function's end (idea 93 proves one third) fail the proof because 92
functions reached through pointers do not preserve it; if those are only C++ exception funclets, the rest can go too (about one per cent of the
busy functions' instructions). Dead saves and back-chain stores are 2.4 % of them and stay: they are not exact to drop.

## Batch 5: five ideas and a search (the user, 2026-12-14: "continue to grind out universal improvements for any form of guest (game) code on katamari inclding codegen among others")

Base port 771. Measured at the console's **normal clocks** (CPU 1020, GPU 460.8, memory 1600 MHz, handheld), where players are; the batches before
ran at 1963.5 and 2733 MHz. It matters: a trip to the memory costs about 200 cycles there (160 boosted), but the same work takes 1.9 times as
long, so instructions count again. And a run repeats better: `tools/console_scenes.py` adds up each thread's CPU seconds over whole demos, and two
runs of one build came out **0.3 %** apart (2.4 % before), so an idea of half a per cent can be judged by two runs.

| # | Idea | What it does here | Switch |
|---|---|---|---|
| 262 | A store's card without a test in front: shift, load, branch in a straight line | The test (is the address at 0x80000000 and up?) was to spare most stores the card's load, but **85 % of this game's accesses lie there** (a 360 game's heap is physical memory), and GCC takes "below zero" for unlikely: the card's load stood at the function's far end, two taken branches and another line of code at nearly every store. 2.4 % of the main thread's samples stood at the first instruction there. Even the trained release had 51,657 of its 73,410 checks out of line. Exact: the cards of all other pages lie in the same committed megabyte and are zero | CMake `RENUT_CARD_STRAIGHT` |
| 263 | A machine copy of at most 11,000 lines once inlined (24,000) | The seven copies over 25,000 instructions spent 34 % of their time at their own stack frame, the others 5 to 10 %: out of registers, even the memory's base was loaded again at each access. Those functions 278 -> 247 samples a run, 0.3 % of the game threads; the NRO 0.85 MB smaller | environment `RENUT_LOCALIZE_INLINED_CAP` |
| 264 | The shared text compare's first eight bytes in a straight line, one test for both pages (`sdk/src/core/quiet_calls_switch.cpp`) | 21 -> 17 instructions, one taken branch less; nothing to see on the console. Its first test of its own: `tools/tests/quiet_text_test.py` runs the assembly out of the source file | - (the same results) |
| 265 | The block copies' and natives' card check says which way is the usual one (`Card()`, `cpu/banjo_hot_common.h`), and asks nothing about the length where it is a constant | GCC guessed even odds and put the first page's check far away in places. The busy functions' running instructions -2.3 %, their code -2.5 %, for three hints | - (the same checks) |
| 266 | vrsqrtefp (every vector length and normalise of XNAMath): FMULX, which gives 2 for 0 * inf, in the two steps, and no selection of the special inputs after them | The same numbers for every input, 12 -> 7 instructions, no constant from memory; the functions that use it -3.5 to -4.5 % cycles. And closer to the 360: a NaN keeps its sign, also in vrefp, which lost it always (GCC swaps the factors of an FMUL, and of two NaNs the first wins; it may not swap FMULX's). Found by the console's own test (`sasrt_test_vmx_fuzz`), which the first form of this idea failed | CMake `RENUT_VRSQRTEFP_MULX` |
| - | Katamari's early-fetch rules searched again for the normal clocks (`prefetch_tune.py --start RULES --model "--memory 200"`; `--rounds 0` only judges a set) | 48 -> 66 rules; the model promised 1.2 % less on the main thread, **the console gave nothing** (95.94 s against 96.28 and 95.77): the 48 old ones stayed | - |

**On the console** (Beautiful Katamari, handheld, normal clocks, plain builds; CPU seconds over the first three demos of the attract loop):

| CPU seconds | Before (two runs) | 262 (two runs) | 262-264 | 262-265 (two runs) | 262-266 |
| --- | --- | --- | --- | --- | --- |
| Main thread | 101.83, 101.55 | 100.12, 98.95 | 98.56 | 96.28, 95.77 (-5.6 %) | 96.49 |
| Draw thread | 88.21, 88.04 | 85.11, 85.72 | 86.46 | 83.12, 82.68 (-6.0 %) | 82.70 |
| Job thread | 18.53, 18.38 | 19.89, 18.63 | 18.82 | 19.36, 19.79 | 19.55 |
| All threads | 276.27, 275.34 | 274.05, 270.75 | 271.43 | 266.82, 267.58 (-3.1 %) | 267.08 |

Over the three runs of the last two columns: main thread **-5.4 %**, draw thread **-6.0 %**, all threads **-3.1 %**. Ideas 263, 264 and 266 do not show.
(The job thread takes work from the same queue as the draw thread: look at the two together.)

**What a release gets.** The 1.0.3 release (PGO and LTO) in the same demos: main 91.40, draw 72.80, all 233.51 s. The training had mended most of the
layout 262 and 265 mend by hand (1.8 % of its samples stand behind far jumps, 8.0 % in the plain build before; its store cards cost 1.8 % of the main
thread, 3.5 % there), so expect about half of their gain. 62 % of its main thread's samples are at loads and early fetches of the game's
data. And in its demos the **GPU** is the limit: 19.6 ms a frame against about 16 ms of the main thread.

**How these were found:** the share of samples at the first instruction of a block that only a jump from far away enters. Time stands there when
code that runs nearly always was put out of the way: look at that list first in a build without a profile, and give the condition a
`__builtin_expect`. After 265 no statement stands out in it any more.

**Ruled out by measuring, without a build:** the game threads on cores of their own (a setting; main +0.5, draw -0.9, all -0.4 %: nothing); one
base + pointer for all fields of an object (GCC does it: 0.2 % left); loads from the stack that wait for two smaller stores (0.4 %, nearly all in one
hand native); the first letter before the text compare is called (16 % end there, 51 % at the third); register copies (5 % of the
instructions: call arguments); vcmpbfp's two bits with BIT (three places in the game); store cards looked at twice (the checks are 2.0 % of the
running instructions now); big pages (there since November, and this game's data is in the view that has them). **The processor's own
counters** (cache misses, mispredicted branches): PMUSERENR_EL0 is 0 on every core, Horizon keeps them to itself.

## Batch 6: the main thread (the user, 2026-12-14: "keep grinding out universal performance improvements on the cpu for guest (Game) code even if they are small"; "main thread game code"; "you can do deep and complex changes")

Base port 778. Normal clocks, as batch 5. Three ideas, all exact, all on:

| # | Idea | What it does here | Switch |
|---|---|---|---|
| 267 | The guest registers' place (`PPCContext*`) in x27 for all game code (`rex/ppc/fixed_ctx.h`, `tools/fixed_ctx.py`): no game function takes, saves or hands on that argument any more, and host code enters the game through one gate (`RexGuestCall`) | 37,900 functions a pushed register and a move shorter; a frame's calls 5 % fewer instructions | CMake `RENUT_FIXED_CTX`; `RENUT_FIXED_CTX_CHECK` compares it at every call; `tools/fixed_ctx_check.py` reads the finished program |
| 268 | A vector's stack slot addressed by the stack pointer as it is, and a float read back out of a vector's slot taken from the vector's register (`tools/stack_vectors.py`); a single's conversion that only looks at zeros (`SingleToDoublePure`) | 2,043 accesses, 111 lanes; a load of four bytes out of a vector just stored waited for the store | CMake `RENUT_STACK_VECTORS` (`RENUT_LATE_FORMS_CHECK` compares, in a PC or a Switch build; since port 789) |
| 271 | An argument is a value somebody put there (`tools/reg_liveness.py`): a volatile register that the last call destroyed, and nobody wrote since, is not read by the next call through a pointer | The copies loaded r4 to r10 back after a call and stored them before the next, garbage both times: register hand-overs left out 363,000 -> 537,000 (general), 962,000 -> 1,105,000 (float) | environment `RENUT_LIVENESS_LEFTOVERS=0` |

| CPU seconds, three demos | Before | 267 (two runs) | 267, 268 | 267, 268, 271 |
| --- | --- | --- | --- | --- |
| Main thread | 96.60 | 96.25, 96.41 (-0.3 %) | 96.02 (-0.6 %) | 95.54 (-1.1 %) |
| Draw thread | 82.66 | 82.47, 85.30 | 82.80 | 82.53 |
| All threads | 266.38 | 265.65, 268.94 | 266.42 | 264.89 (-0.6 %) |

**The lesson: instructions are no longer what the main thread waits for.** The model had promised 2 to 5 % for 267 alone. Of 4,400 samples of the main
thread, taken where the oldest unfinished instruction stands, **62 % are at loads** (43 % words of the game's data, 11 % vectors, 8 % store
cards), and integer work, 39 % of the instructions, has 11 %. What is saved at a call ran beside something that waited anyway.

Traps of 267, each with its test (`tools/tests/fixed_ctx_test.py`): GCC 16 forgets that a register is taken when its declaration comes out of a
precompiled header; `__restrict` on a context argument lets it assume that the register's way to the same memory does not exist; an LTO link needs
`-ffixed-x27`.

**Tried and dropped** (the model, some of them built): `preserve_none` for every guest function (+0.5 to +1.4 %); the memory's base or r1 in a fixed register
too (+0.6, -0.3 %); every loop's barrier out (nothing in sum: some loops -19 %, others +21 %: out of registers); mispredicted branches (5 % at most, a
long tail); r1 and r3 to r7 in registers between copies (no cycles in the model).

## Batch 7: the hottest loops (2026-12-15)

Base port 786. 145,000 samples of the main thread at normal clocks, added up by machine loop instead of by function: 88 % are in loops, the ten
hottest have a third. Three general shapes came out of reading them:

| # | Idea | What it does here | Switch |
|---|---|---|---|
| 272 | A loop whose only stores are checked ones (idea 215): neighbouring checks make one branch, the card is marked only with a store made, and what the loop loads from a place that stays the same is kept in a local and loaded again after a store (`tools/silent_stores.py`, `loops`) | The second hottest loop, 5.9 % of the main thread: "clear a byte and a word in each of 750 objects". 33 instructions a round -> 22, eight loads -> four; 13.1 -> 9.1 cycles in the processor's model | environment `RENUT_SILENT_LOOPS` |
| 273 | A whole-number word read back from a vector just stored on the stack is the vector's lane (`tools/stack_vectors.py`, `REX_STACK_WORD`) | The flags of a vector comparison, read as three words: the words at 4 and 12 waited until the store was in the cache, three quarters of the loop's time | CMake `RENUT_STACK_VECTORS` |
| 274 | A vector made of two or three words just stored, and one that lay there, is put together from the registers and a load of four bytes (`tools/stack_forward.py`) | 24 -> 39 places; x, y and z worked out, w stays | environment `RENUT_STACK_FORWARD_FOUR=1`: four words only |

**What a prefetch costs** (`tools/prefetch_price.py`): 6.9 % of those samples are at prefetch instructions, 3.7 % at loads made only for one. (Not a gain to
have: without them the main thread was 11.7 % slower, port 790.)
docs/memory-predictor.md, "Checking on the console".

## What the other ports found (2026-12-09)

Read before each batch, so an idea another port measured as no gain is not tried again: blur-nx, sasrt-nx, ssasr-nx
and banjo-nx's notes. The lessons that shape the choice of ideas:
- blur-nx's console census: 56.5 % of the samples on loads, 0.6 % on byte swaps. The game code waits on memory, so an
  idea that only removes instructions pays little (swap-folded tests measured 0.08 %); ideas that take loads, stores
  or misses away pay more.
- Store cards are near their floor (marks only for Renut's views, written only when set, runs, groups): of billions of
  run checks a race, about 200,000 wrote a card. What is left is the test at each store, which no port isolated.
- Not to try again: relaxed atomics and split fences (in, no measurable gain), the frame elisions (not exact), a
  narrower loop barrier through an asm on base, the guest window at a constant address, narrow rotate forms,
  swap-folded tests, adjacent loads as pairs (GCC pairs them), frames or context registers as host locals, hooked
  copies of small functions, `-Os` shards, a site cache that replaces its entry, promoted targets inside the copies'
  closures (guarded boots hung), the any-mode look-ahead runs, the near-exact switches. No compiler flag changes to
  the NRO's build (the user, 2026-12-09).

Looked at and not taken here:
- Ideas 1-3, a card mark's stores in one asm through base + page (no address worked out ahead of the test, the group's
  index made in the asm, the card store outside the compiler's view of guest memory): ssasr-nx's L101 is the same card
  store and measured no gain there (loads +0.2 %, instructions +0.6 % on one shard); the counted PC session gave this
  form 6 % more guest loads in the copies (the card read volatile). Taken out before the batch's build.
- Idea 12, the read-only constants kept across direct calls in the registers a function keeps as its own locals
  (tools/ro_constants_cfg.py forgets r0-r13 at every call): no further fold in Beautiful Katamari (the base registers
  kept across calls point at writable data).
- Dropping the range test in front of a card's read (the card byte alone; the cards outside Renut's views stay zero):
  exact, but it reads a card line for every page change outside the views, more loads in a memory-bound game.
- The second `rev` of a loaded word used both as a 64-bit address and a 32-bit value: GCC trades the zero-extension
  for it (the same count either way).
- r0, r11 and r12 as unread on entry by a pointer's target (as the volatile CR fields, idea 91): the check refuses
  them (sub_822100E0 stores r12 at its first instruction, sub_82443960 reads r11; r0 through a chain of 18 calls), so
  an indirect call still hands them over where live.
- blur-nx's #237, a callee's early-exit test at its call sites: of the 2,142 callees of the copies' real calls, 33
  start with a test and a return before any store or call, nearly all called from one place. Not worth a form.
- blur-nx's #229, X-form index split: near-exact (differs when rA + rB crosses 4 GB), so off by default here; not
  in this batch.
- Bigger closures for the busy callees pass 5 still refused as too big ("its call tree is over 4800 lines", 8 % of
  the callees' PGO activity): their trees are 60,000-200,000 lines (most share one 59,000-line, 260-function subtree:
  sub_826D2620's), so no cap of a sensible size takes them in. A member form that keeps its deepest calls as real calls
  (cut points) would; not in this batch.
