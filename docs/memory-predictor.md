# The memory predictor: fetching a game's data before it asks

A guide for any port of the base: what the predictor is, what it is worth, how to make a game's own rules for it, what it
costs, and what has been tried and lost. The short form of the steps is in both prompts
([porting](porting-a-360-game-prompt.md), [rebasing](rebasing-a-port-prompt.md)); the numbers behind it are in
[game-code-ideas.md](game-code-ideas.md), batch 3.

Not to be confused with the [shader variant predictor](shader-variant-predictor.md), which is about shaders.

## In short

- Game code stands still for a good part of its time on the Switch, waiting for memory: Katamari's main thread 43 %, Project Gotham Racing 4's 26 %
  (both in the model). That share is the most the predictor can ever win there. A trip to the memory takes about 80 ns, some 160 cycles.
- The predictor asks for data some steps before the game reads it, with the processor's prefetch instruction. **It only asks:
  what it predicts is never used as data, so a wrong prediction costs a little time and can never change the game.**
- Each game has its own rules, a text file of at most some dozens of lines. They are found on the PC by themselves: a
  recording of the game's memory accesses, a timing model of the Switch's caches, and a search.
- It is a compile-time thing. The player needs no file, no training and no setting.

## What it is worth, and what is proven

Beautiful Katamari, plain builds, handheld at CPU 1963.5 / GPU 691.2 / memory 2733 MHz: CPU seconds over 190 s of the title's
attract loop with its three gameplay demos (2026-12-13):

| Build | Main thread | Draw thread | All threads |
| --- | --- | --- | --- |
| Before batch 3 (two runs) | 76.2 | 56.5 | 180.1 |
| Batch 3's universal ideas without the predictor (one run) | 71.0 (-7 %) | 52.5 (-7 %) | 167.9 (-7 %) |
| With 48 rules (and some smaller ideas, two runs) | 54.5 (-28 %) | 50.5 (-11 %) | 150.0 (-17 %) |
| With 82 rules, 20 of them learned (two runs) | 54.2 (-29 %) | 50.1 (-11 %) | 149.5 (-17 %) |

Two runs of one build are up to 2 % apart, so the last two rows are the same. About 4 points of the main thread's 28 are work on Katamari's own
hand-written natives, which another game does not get.

**The second game, Project Gotham Racing 4** (pgr4-nx, 2026-12-13; plain builds, whole races, CPU 2397 / GPU 1228.8 / memory 2733 MHz, CPU
milliseconds a frame at 30 fps, each race):

| Build | Main thread | Audio thread | All threads |
| --- | --- | --- | --- |
| Before port 755 | 13.19, 13.17 | 12.51, 12.38 | 52.9, 53.4 |
| Port 755's code, no rules | 12.56, 12.73, 12.33 (-4.8 %) | 11.95, 11.92, 11.69 (-4.8 %) | 52.3, 52.6, 51.2 (-2 %) |
| With 100 rules of its own | 12.46, 12.15 (-1.9 % more) | 11.26, 11.06 (-5.8 % more) | 51.3, 50.9 (-2 % more) |

**The third game, Project Gotham Racing 3** (pgr3-nx's own report, 2026-12-14; the model only. On the console on 2026-12-15 the trail made its main
thread 2.4 % slower and is out of its list: "The judge" below): its main thread
waits for memory 56 % of its time without rules, and 108 rules take 35 % off it on a track the search never saw (the render thread 9 %). A kind of
rule tried there and dropped: 16-bit numbers that pick a pointer from a table (an expression graph's inputs). It worked as built and cost more
than the plain "ahead" rules.

The audio thread's gain is clear, the main thread's about as large as its races differ. The model had said -4.9 and -13.9 %, so a good third of it
came. No look-ahead faulted, and the render thread and the GPU stayed as they were.

In the model the 48 rules take Katamari's main thread's waiting from 43 to 20 % of its time. The best single rule is worth 4 %, most
well under 1 %: it is the sum that counts.

| Rules | State |
| --- | --- |
| `lines`, `ahead`, `list`, `array`, `via` | **Proven** on the console (the table above) |
| `rel` and the search's `--earlier` (port 763) | **Proven** on PGR4: its 100 rules above are made with both. In the model they took its gain from 3.3 to 5.4 %. Katamari has nothing for `rel`, and `--earlier` would give it about one per cent more in the model: what they bring depends on the game |
| `path2`, `path3` | In the 48 rules above; too few to show by themselves |
| `trail` (port 779) | **Proven** on the console in one game: Katamari's main thread -4.9 % on top of its 48 rules (below). **A loss in PGR3**: its main thread +2.4 % (port 793, the judge, stops it where it does not pay) |
| `log`, `logat` (the learned ones) | **No gain on the console.** The model promised -2.7 % on the main thread and -4.4 % on the draw thread; two runs of each build gave -0.6 and -0.8 %, inside the noise. Nothing got worse either. The search tries them only with `--logs`; no game's rules have them. Worth a try only for a game whose busiest waits lie behind pointers without any fixed distance, and then with two console runs of each build |

## How it works

### Rules with a fixed distance

Many loops walk over objects that lie at regular distances, in an array of pointers, or in a list. One rule is one line: the
address of the guest load, the kind, and the offsets to ask for.

| Rule | Asks for |
| --- | --- |
| `ADDR lines 64 1840` | What lies so many bytes behind the pointer this load gets: more lines of the object, or the next object |
| `ADDR ahead 128` | What lies so many bytes behind the load's own address: a walk through an array |
| `ADDR array 8 0 64` | The array's entry 8 bytes further on, and there the lines at 0 and 64 |
| `ADDR rel 8 0 64` | The same for an array whose words are no pointers until the game adds a base: offsets into a block, places in a table. The tool finds the base in the code by itself |
| `ADDR list 1500 64` | The next node (its pointer lies 1,500 bytes into this one), and there the line at 64 |
| `ADDR via 4 36 8` | The next entry, the pointer at 36 in it, and what that points to; `path2` and `path3` go one and two pointers further |

An `f` behind an offset (`2032f`) asks for it into the L2 cache only. `#` starts a comment.

### Learned rules: the log (off unless asked for)

Some objects lie anywhere. No distance leads to the next one, but a game does nearly the same work every frame, so they come
**in the same order as the last time**.

| Rule | Asks for |
| --- | --- |
| `ADDR log 3 11 12 24` | The object that came 3 visits later the last time, its lines at 12 and 24. 2^11 = 2,048 visits are remembered |
| `ADDR logat 4 12 0` | The same for a load without a pointer (a table read by an index): its addresses are remembered |

1. At each visit the pointer is written at the end of the log.
2. A second place in the log marks where the last round had this same pointer. If it matches, the mark moves on by one.
3. What stands a few places further on is what comes next: ask for it.
4. No match: look up to seven places further (objects that are gone), else stay (a new object). Lost twice in a row: a small
   index, which holds every eighth pointer, finds the place again.

It learns in one round and keeps learning, so a new level needs nothing. In Katamari's recordings most of the pointers that
no fixed distance reaches were predicted right 80 to 100 % of the time, up to eight visits ahead.

**Why a log and not a table.** A table by the pointer ("after A comes B") says the same, but each of its words is used
once a frame, and by then the game has pushed it out of the cache: the larger the table, the more it knew and the slower it
was. A log is read in order, sixteen visits to a cache line.

### The trail: last frame's order, asked for by another core (port 779)

The log above knew what came next 80 to 100 % of the time and won nothing, because the game's own thread paid for everything: 22
instructions a visit, and the log's own lines missing the cache. The trail keeps the idea and moves the work:

1. The game's thread writes one word at each visit of a chosen load: which line it is at. Eight instructions, and nothing waits for them.
2. A **helper thread** at the lowest priority, on whatever core has time to spare, looks at those words every 100 microseconds. It keeps
   the place in the last round that matches, and asks for what came next there, up to 1,500 visits ahead, into the L2 cache that all four cores share.
3. The game's thread finds its data about 20 cycles away where the memory is 160 to 200.

| Rule | Asks for |
| --- | --- |
| `ADDR trail` | What came after this line the last time round |
| `ADDR fan OFFSET ...` | These places of the objects that came after this one (below) |

It needs no pattern, no distance and no list: whatever the game walks, in whatever way, it only has to do it again in about the same order. Any
plain load, a float's or a vector's can write it.

**On the console** (Beautiful Katamari, handheld at the normal clocks, the attract loop's three demos, 2026-12-14; one build, the helper on and off):

| CPU seconds | Helper off | Helper on | |
| --- | --- | --- | --- |
| Main thread | 94.64 | 90.05 | **-4.9 %** |
| Draw thread | 83.51 | 84.39 | its trail went to another thread (below) |
| The helper itself | - | about 24 | 11 % of a core over the whole run |

That is the first build. Since then: a third fewer requests, the searched list of loads (327), the busiest threads over some seconds looked at again every
second, so that the draw thread has its trail. **Measured again on 2026-12-15** (two runs each, the same clocks and demos; the base as it was on GitHub,
port 773, against the one with ports 774 to 786):

| CPU seconds | Port 773 | Ports 774-786 | | The helper's share of a core |
| --- | --- | --- | --- | --- |
| Main thread | 98.09, 97.16 | 88.51, 88.65 | **-9.3 %** | 18.2 % (three threads, a look every 50 us) |
| Draw thread | 86.14, 83.33 | 82.19, 82.81 | -2.6 % (the runs of one build are 3 % apart) | 16.1 % (two threads, every 100 us) |
| All threads | 271.9, 270.0 | 292.9, 290.1 | +7.6 %: the helper | |

And with the helper's cheaper loop (ports 790 and 791), the same day: main thread 89.75 and 90.92, port 773 once more 97.95; the helper 14.3 and **13.2 %** of a core. So:
**the main thread 7 to 9 % faster**, the draw thread the same within the spread, and a seventh of a core for it.

The second run of the new build had the cheaper helper, which cost the main thread nothing: the base's settings since port 790. The helper's own loop is shorter there
too: 40 % of its time was one load, the table of what it had asked for a moment ago. That is fetched early now, and holds sixteen bits a line.

The GPU pays for the lines more, as it shares the memory: 19.2 ms a frame in the demos with the helper, 19.0 without, 18.8 and 19.2 in two other runs of
that evening, so nothing that shows. And its time is what limits those demos in handheld (48 fps with and without): the trail gives frames to a
game that waits for its game threads, headroom and battery to one that waits for its GPU.

- **Who gets a trail** is found at run time: the busiest game threads, two at a time unless `memory_trail_threads` says otherwise. No game names its threads.
- **No free core, no gain, and no loss either:** nothing in the game waits for the helper.
- **The helper never spins.** In the model a helper that learns of everything 60 microseconds late loses 1 % of the thread's time, as long as it asks 1,024 visits ahead.
- **Which loads write it** is all that a game's rules have to say. `tools/trail_tune.py` takes them from a recording: the loads whose visits wait for
  the memory often enough. Half a minute for a good answer, ten minutes for the best.

In the model (Beautiful Katamari, normal clocks, a recording the search did not see; against no rules at all):

| | Main thread | Draw thread | Lines from the memory |
| --- | --- | --- | --- |
| The 48 rules found by an hour's search | -25.5 % | -17.7 % | +22 % |
| The trail alone, no other rule (165 loads) | -20.3 % | -22.5 % | +22 % |
| Both, the quick list of loads (269; the console's runs above) | -31.3 % | -22.9 % | +37 % |
| Both, the recorder's live list (295, no recording) | -32.8 % | -25.3 % | +43 % |
| Both, the searched list (327: what the base has for Katamari) | -32.2 % | -28.0 % | +39 % |

#### The judge: the helper times its own asks (port 793)

PGR3's console (pgr3-nx, 2026-12-15, a parked eight-car grid at normal clocks, two runs each, alternating): the trail learnt its main thread's
order 100 % and the main thread still took 21.73 / 21.65 ms of CPU a frame with it against 21.17 / 21.21 without (+2.4 %), the render thread
0.4 ms more, and the helper 17 % of a core. Without the trail's loads in the code at all, 20.91 / 20.93. PGR3's main thread visits 1,079 K
loads a second and the helper asked for 291 K lines a second for it (Katamari's: 94 K and 9 K): what it asks for is most likely in the L2
already, or pushes out what is. Nothing in the model sees that.

So the helper finds out on the console, for each thread it follows. Half a minute after the start and every five minutes after, it runs a
look: twelve pairs of half-second phases, one with the asks and one without in each pair (the order turns every pair, so a drift counts on both
sides). It follows the same way in both, so the two differ by the PRFMs alone; the threads it follows stay the same until the look ends. Each
pair gives the thread's CPU time a visit with the asks over the same without; a thread whose median is not at least 0.5 % lower writes no trail
until the next look, and the helper leaves it alone. The log says it: "[trail] judged Main XThread (F8000020): its CPU a visit -1.1 % with
the asks (the median of 12 pairs; wanted: -0.5 % or less): they go on".

Beautiful Katamari on the console (three demos, normal clocks, CPU seconds; port 791 against 793): main thread 90.92 / 89.44, draw thread
84.01 / 83.94, all threads 289.7 / 278.5 (-3.9 %), the helper 8.5 % of a core (port 792's figure; 791's 13.2 % was read the old way). Its looks:
the main thread -1.1 % (and -2.0 % in a build with a 1 % bar), so it keeps its trail; two smaller threads +0.1 to +2.0 %, so theirs stop. A look with too few pairs (a thread that waits, or one the helper
stopped following) says so and changes nothing.

It is a hint for the list, not its timing: a game whose threads are all judged off still pays for the trail's loads (0.27 ms of PGR3's 21 a
frame): take its loads out. Keys: `memory_trail_judge` (on), `memory_trail_judge_ms` (500), `memory_trail_judge_pairs` (12),
`memory_trail_judge_every_s` (300), `memory_trail_judge_gain` (5, in tenths of a per cent).

#### Fans: the object goes into the trail, the helper fetches its lines (port 787). Slower on the console: not used

A trail entry says one line. A **fan** says an object, and the helper asks for all the places the game reads in it, so that the game's own thread need not:

| Rule | Asks for |
| --- | --- |
| `ADDR fan 0 304 1500 1632` | These places in each object that came after this one the last time round; ADDR is the load that gets the object's address |

It looked right: 6.9 % of the main thread's samples were at its prefetches (`tools/prefetch_price.py`), and the model, given that price, had Katamari's 14 rules, 15 fans
and 206 trail loads ahead of its 48 rules and 327 trail loads by 2.6 %. **The console (2026-12-15, normal clocks):**

| CPU seconds | Rules and trail (two runs) | With fans | |
| --- | --- | --- | --- |
| Main thread | 88.51, 88.65 | 98.93 | **+11.7 %: all the trail had won, and more** |
| Draw thread | 82.19, 82.81 | 80.18 | -2.8 % |
| The helper, share of a core | 18.2 %, 16.1 % | 27.1 % | it asked for two and a half times the lines |

A prefetch of the thread itself brings the line into its L1; the helper's only into the shared L2, where each use still costs the trip, and 2 million lines a second
push each other out of it. With the price the model had before (ten and eight lines on their way, and again since port 790) it puts these two lists in the right order, but
only 1 % apart. **What to keep of it: the model sorts ideas, only the console decides.** The rule kind stays (`tools/prefetch_ahead.py`,
`trail_tune.py --fans`, `memory_trail_lines`) for whoever wants to try it in another game; nothing uses it.

`sdk/include/rex/trail.h` has the follower, which the model runs too; `sdk/src/core/trail.cpp` the thread; the log's `[trail]` lines say every 30 seconds how many
visits came as the last time.

### Why it is safe

- A prefetch changes nothing in the game's memory or registers and cannot fault.
- `array`, `rel`, `list`, `via` and the paths read a word ahead of the game, through an address that is a guess. It is followed only where a
  guest object can lie, and the Switch's exception handler knows these reads: one that fails gets 0 and the program goes on. The first
  frame tests that and logs it.
- `log` and `logat` read nothing but their own memory, and every place in it is masked. Threads that share one can only spoil a
  prediction.
- A PC build reads no guess at all, and its self-check compares the code as always.
- **Not in Ryujinx:** the emulator hands no exception to the game, so the first guess that fails ends it, and the self-test fails on
  purpose at the first frame. For an emulator run build with `-DRENUT_PREFETCH_AHEAD=OFF` (or at least `renut_prefetch_selftest = false`).

## Another game

The tools and the model take any game of the base as it is. The rules files are the game's own, and so, in part, are the **kinds** of rule: they
were made for the way Katamari walks its data. Another game walks its own way, so after the first search the predictor has to be fitted to it
("Fitting it to a game's patterns", below).

| What differs from game to game | What to do |
| --- | --- |
| The rules | Make the game's own (below): the first search takes about an hour, nearly all of it the machine's |
| The patterns in its code | Fit the predictor to them: new or changed kinds of rule, searched and measured again until no more waits go |
| The busy places | Choose three that this port measures. A game with very different modes (a race, a menu hub, a cut scene) wants one recording of each that is too slow |
| How much it gives | At most the share of its time the thread waits: `tools/miss_left.py` without `--rules` prints it from the recording, before any search. 43 % for Katamari's main thread, 26 % for PGR4's. It helps where the game thread waits for memory; a game limited by the GPU or by the render thread gains headroom, not frames |
| Its frame rate and threads | Nothing: a log learns by visits, not by frames, and the search leaves out threads that hardly wait |

What can get in the way: the port has to play on the PC, has to be on a base with batch 3, and its hand-written natives keep rules
out of the functions they replace.

## Making a game's rules

Do this once the game plays on the PC, and for a Switch port before the PGO training. It needs the game, about 2 GB of disk and about an
hour, nearly all of it the machine's.

**1. Start from nothing.** The base's rules are addresses in Beautiful Katamari's code. Delete
`app/src/cpu/hot/prefetch_ahead.txt` and `app/src/cpu/hot/silent_stores.txt`. A game without them gets no rules and no harm.

**2. Keep two copies of the generated code:**

- `RAW`: `app/generated` as `rexglue codegen --ignore-stamp` wrote it, before `tools/post_codegen.py`.
- `GEN`: `app/generated` after `tools/post_codegen.py`, the one the next step builds. A recording names lines of exactly these files,
  so it is worthless without them. Both tools below stop with "not the generated code the ... was built from" when they get another tree.

**3. Build the recorder:** a PC build ([building.md](building.md)) in a folder of its own, with `-DRENUT_MISS_CENSUS=ON`.

**4. Record.** Run it with `--banjo_cpu_enhancements=false` (the optimised copies are not recorded) and go to a busy place, the ones this port measures.
It runs at a few frames a second. Then, in the program's folder:

```
touch logs/miss_trace.go
```

Some seconds later the file is gone and `logs/miss_trace_1.bin` is there (36 million accesses, 432 MB). Do that at **three
different places in one run** of the program: each run numbers the code's lines anew, so recordings of two runs do not go together. Keep
that run's `logs/miss_trace_sites.txt` and `logs/miss_silent.txt` too.

**5. Build the model** (devkitPro's clang64; its `bin` has to be in the PATH):

```
clang++ -std=c++23 -O3 -static -Iapp/src -Isdk/include tools/miss_replay.cpp -o miss_replay.exe
```

**6. The stores that change nothing** (a small extra from the same run):

```
python tools/silent_stores.py --make logs/miss_silent.txt --gen GEN --raw RAW --rules app/src/cpu/hot/silent_stores.txt
```

**7. Search.** The last recording is the test: the search never sees it.

```
python tools/prefetch_tune.py logs/miss_trace_1.bin logs/miss_trace_2.bin logs/miss_trace_3.bin --sites logs/miss_trace_sites.txt --gen GEN --raw RAW --replay miss_replay.exe --silent app/src/cpu/hot/silent_stores.txt --out app/src/cpu/hot/prefetch_ahead.txt
```

A quarter of an hour to an hour on 16 threads. It prints each rule as it takes it, and keeps the rules so far in the --out file's name
with `.part` behind it: give that to `--start` if the search was stopped. At the end it prints what the rules are worth on the test
recording, thread by thread. (Each recording's last 40 % runs once before it is counted, `--warm`: a recording has some four frames, and a trail knows
nothing in its first.)

A quicker first answer: `--top 40 --rounds 1 --least 0.001`. `--start FILE` goes on from earlier rules. `--logs` tries the learned rules too.

**8. The trail,** on top of those rules or instead of them (`--rounds 0`: half a minute and nearly as good):

```
python tools/trail_tune.py logs/miss_trace_1.bin logs/miss_trace_2.bin logs/miss_trace_3.bin --sites logs/miss_trace_sites.txt --gen GEN --raw RAW --replay miss_replay.exe --rules app/src/cpu/hot/prefetch_ahead.txt --silent app/src/cpu/hot/silent_stores.txt --out app/src/cpu/hot/prefetch_ahead.txt
```

Then time it: one build, `memory_trail` on and off, `tools/console_scenes.py`. `--start FILE` (with `--fans`) goes on from a rules file as it stands.

**A game in a hurry** needs no recording at all: build the recorder (step 3), play to a busy place, wait a minute, and take the loads from the list it
writes while it runs. In the model that is within 2 % of the long way, and the trail alone is worth as much as the search of step 7:

```
python tools/trail_tune.py --census logs/miss_census.txt --gen GEN --raw RAW --out app/src/cpu/hot/prefetch_ahead.txt
```

**9. Build with them:** `tools/post_codegen.py`, then the Switch build. `python tools/prefetch_ahead.py --gen app/generated --retune` changes
the numbers of rules that are in the code already, without the whole of it.

Delete the recordings afterwards. The rules stay good when the code is generated again or the base is synced: they go by guest address.
Make them again for another title update, or when the port's busy places have changed.

## Fitting it to a game's patterns

**Every game needs this, not only the search** (the user, 2026-12-13). The search can only take what the kinds of rule reach, and those were
made for Katamari's lists and arrays. Katamari's search took 24 % off its game threads in the model; the first round of PGR4's, the second game,
took 4 % (PGR4 waits less to begin with, 26 % of its main thread's time against 43 %, but most of that was left). So look at what is left, change the predictor to match how this game's code walks its data, and go round again until as many of the
waits are gone as can be.

**1. See what is left**, for the thread that limits the frame:

```
python tools/miss_left.py logs/miss_trace_1.bin logs/miss_trace_2.bin --sites logs/miss_trace_sites.txt --gen GEN --raw RAW --replay miss_replay.exe --rules app/src/cpu/hot/prefetch_ahead.txt --thread N
```

It prints each thread's waiting with and without the rules (take N from there), the loads and functions that still wait, and every
pointer those waits lie behind, followed back to where it comes from. Then read the function itself in RAW: what does it walk over, and
what does it know some steps before it needs the data?

**2. Match the pattern:**

| What you see | What to do |
| --- | --- |
| A regular step or distance, and no rule on it | The search left it out: the distance is past its limits, or it looked at too few places. Widen `candidates()` / `walks()` in tools/prefetch_tune.py, or run it with a larger `--top` and a smaller `--least` |
| The pointer is read and used at once (a small number in brackets) | Asking at the pointer is too late. Ask one step up the chain, at the array or the object the pointer comes from. Or let the search look for an earlier place by itself: `--earlier 250` |
| `base+word` behind an address | Offsets that a base is added to: `rel`, which the search tries by itself (PGR4's audio graph keeps every node's inputs so) |
| The same object is touched in an earlier function | `--earlier 250`: for each of the 250 loads that wait the most it looks back over the thread's last 1,024 accesses for one that lies at a constant distance, in any function, and tries a rule there. PGR4 took it from 51 to 100 rules; the search took 40 minutes instead of 16 |
| A chain longer than `path3`, or one that starts at something other than an array | A longer path, or a path from a list's node |
| A load with an index and no pointer (`lbzx`, `lwzx`): a table | A new kind: the index comes from an earlier load, so the table's place is known there (base + index x size) |
| A tree or a hash chain | A new kind: both children, or the bucket's first node, when the key is known |
| Two or three loads of one object far apart in the code | More offsets at the place where the pointer is first known |
| One loop in a function that is a copy or a fill | `ahead`, far enough: the waits are the distance, not the number of rules |
| The same order each frame and no distance at all | `--logs`. No gain on Katamari, so only with a console proof |
| A function that a hand-written native replaces | The rule never runs there: ask in the native, `REX_PF_SITE_<address>` |
| Stores, or `lwarx` on a line another thread writes | Not a prefetch's work. Stores that change nothing: step 6 above |

**3. A new kind goes into three places,** each with its test:

- `tools/prefetch_ahead.py`: the macro, its numbers in `load_rules()`, where its statement stands (`one()`), a line in the description;
- `tools/miss_replay.cpp`: what it asks for and **all that it costs** (its instructions, its own reads), or the search will take rules that lose;
- `tools/prefetch_tune.py`: `candidates()` or `walks()` proposes it, `without()` knows how many numbers come before its offsets.

The safety rules hold for it too: it only asks, its result is never used as data, and a read through a guess goes through `rex_pf_object_` and
`rex_pf_peek_`. Price the idea first: the list says how much lies behind the pattern, and a pattern with 1 % of the waits is not worth a kind.

**4. Search again** with `--start` from the last rules, and go back to 1. Stop when two changes running bring less than 1 % of the limiting thread's
time in the model, or when what is left is spread over many places with no pattern in common.

**5. The console decides,** after each change that the model likes by more than a per cent or two: the model promises too much for small gains. Take
out what does not show. A kind that works goes to the base with its test, like any general fix: another game may walk its data the same way.

## Checking on the console

1. The log's first frame says `[prefetch] a look-ahead's read where nothing is: 0, and the program goes on (as it should)`. If it says
   anything else, build with `-DRENUT_PREFETCH_AHEAD=OFF` and report it.
2. Measure with and without: the same scene, the same clocks, **each thread's CPU time**, not the frame rate (a game at its cap
   shows nothing). **Add up the whole scene, from before its start to after its end.** Do not pick 10 s reports from inside it: a scene's load
   changes, which part a report hits depends on when the run began, and Katamari's same file read 2 % (main thread) and 4 % (all) apart that way.
   Run each build twice and keep the rules only if the limiting thread's time falls by more than the two runs differ.
3. `logs/rex/rex_profile.log`, "look-aheads' reads": guesses that fault. More than a few a second is a bad rule; the report names the load.
4. `tools/console_waits.py` (a build with `-DBANJO_SWITCH_GAME_LINES=ON`) says which guest instructions still wait.
5. **What the prefetches themselves cost:** `python tools/prefetch_price.py logs/rex/rex_profile.log --elf ELF` on a profile with the stack sampler
   on (`switch_profile_stacks_thread = "Main"` takes that thread's alone). A core has five or six buffers for lines on their way in, and a prefetch
   that finds none free waits for one. Katamari's main thread (2026-12-15, 145,000 samples at normal clocks): 6.9 % at prefetches, 3.7 % more
   at loads made only to find the next one; three loops have most of it. A place to look at, not a gain to have: the list that took these
   prefetches away was 11.7 % slower ("Fans", above).

The model is fitted to the clocks above. A trip to the memory is a time, not a number of cycles, so at other clocks give the search
the cycles it takes there, `--model "--memory N"`. At the console's **normal clocks** (CPU 1020, memory 1600 MHz, handheld) that is about **200**
(Beautiful Katamari, 2026-12-14: its main thread takes 103.9 G cycles for the demos there, 98.5 G at the clocks above): twice the
nanoseconds, as the memory is slower and the GPU keeps it busy. The 48 rules searched again with that number became 66; the model promised
1.2 % less on the main thread, **the console gave nothing** (95.9 s against 95.8 and 96.3; the prefetches' own share of the samples 6 -> 7 %).
The old rules stayed: a second search for other clocks is not worth it. `--rounds 0 --start RULES` only judges a set of rules on the last
recording. The model followed the main thread
within 0.2 % of a core over the five builds it was fitted to, but promises too much for the draw thread and for what comes after the first large
gains: take its last few per cent as a maybe.

## What it costs

| | |
| --- | --- |
| A rule with a fixed distance | Two to about seven instructions, and one for each further line |
| `log`, `logat` | About 22 instructions a visit with three lines; every eighth visit a short call more |
| `trail` | Eight instructions a visit that nothing waits for; a helper thread's time on another core |
| Memory | Nothing for fixed rules; 4.5 bytes a remembered visit for a log (2^11: 9 KB); 512 KB a thread with a trail |
| Memory traffic | Katamari: a fifth more lines from the memory, by the model |

The search charges all of that, so a rule it keeps has paid for itself in the model. At Katamari's hardest place a log
saves 0.8 % of the main thread's time there and costs 0.2 %; on the console the sum of twenty did not show.

## What lost

| Tried | What happened |
| --- | --- |
| All lines of an object into the L1 at once | Few misses can be open at a time, and a prefetch that finds no room waits: 7 to 11 % of the main thread stood on prefetches. The first lines go into the L1, the others into the L2 (`f`) |
| Prefetches for stores | The store buffer hides a missed store; the prefetch waits instead. Loads only |
| A guess followed without a check | Build B7 read through a garbage pointer and ended two minutes in. Hence the range test and the exception handler's table |
| Guesses into pages not mapped in that view | 1,000 to 4,400 faults a second ate some of the draw thread's gain. The handler maps such a page once |
| A guess behind an array's end (`827382EC via 4 36 8`, port 791) | Up to 1,000 steps into the exception handler a second, for 0.02 % in the model. And Ryujinx has no such handler: it ended the game. The profile's line "look-aheads' reads ... could not be made" names such a rule's function: take it out |
| A learned table by the pointer (32 KB) | Missed the cache as often as the objects did |
| A learned list, edited when the order changed | A draw list that reorders: 12 % of a core spent moving the list |
| The remembered order alone, at lists that had a fixed distance | Saved less than its upkeep |
| The other half of a 360 cache line (128 bytes there, 64 here) with every miss, for nothing (the model, 2026-12-14) | At most 2.7 % of Katamari's main thread on top of its rules, 10 % without any: the rules' own `lines` have it. Not built |
| The trail's next lines from the L2 into the L1 by the game's thread itself (the helper says how far back the last round's place is; the model) | Nothing: what it saves in 20-cycle trips it costs in instructions. The processor hides most of those trips |
| A trail without any recording: the generator marks the likely loads (the first access through a pointer that was just loaded has 62 % of all waits), the helper tries 63 at a time while the game runs and keeps the useful ones (played on a recording) | Two thirds of the searched list's gain: main thread -14 % against -21 %, for a game without rules. But each of some 2,700 loads would ask at every visit whether it is one of them, fifteen times as many as write now. Not built: the recorder's live list (step 8, `--census`) gives nearly all of it for a quarter of an hour's work |
| A trail whose helper empties the ring in front of the writer | Away for a millisecond, it wiped what it had yet to read and stood there for a whole round of the ring. It reads the writer's position now |
| Fans: the helper asks for whole objects in place of the game's thread (port 787, above) | The main thread 11.7 % slower on the console, where the model said 2.6 % faster |
| The trail in Project Gotham Racing 3 (339 loads; pgr3-nx, 2026-12-15) | Its order learnt 100 %, and the main thread +2.4 % CPU a frame, the render thread +0.4 ms, the helper 17 % of a core. Port 793's judge stops such a thread by itself |
| The log, at the loads no fixed distance reaches (20 rules) | 80 to 100 % predicted right, no measurable gain: those waits are many and small, and each log costs its 22 instructions |

## Files and switches

| | |
| --- | --- |
| `app/src/cpu/hot/prefetch_ahead.txt` | The game's rules. None: nothing happens. `tools/ult_port_sync.py` never copies it into a port |
| `app/src/cpu/hot/silent_stores.txt` | The game's stores that change nothing. The same |
| `RENUT_PREFETCH_AHEAD` (CMake, on) | OFF compiles every rule out: the build to compare with |
| `memory_trail` (toml, on) | The trail's helper thread. `memory_trail_threads` (2), `memory_trail_ahead` (1,500 visits), `memory_trail_look_us` (100), `memory_trail_cores` (all the game's) |
| `memory_trail_judge` (toml, on) | The helper times its asks every five minutes and stops for a thread they do not make faster (port 793; "[trail] judged" in the log) |
| `tools/trail_tune.py` | Which loads write the trail |
| `RENUT_SILENT_STORES` (CMake, on) | OFF makes every store |
| `RENUT_MISS_CENSUS` (CMake, off) | The recorder, PC only. `RENUT_MISS_CENSUS_PREFETCH` shows what the rules leave |
| `tools/prefetch_ahead.py` | Puts the rules into the generated code (post_codegen runs it) |
| `tools/miss_replay.cpp`, `tools/prefetch_tune.py` | The model and the search |
| `tools/miss_left.py` | What the game still waits for with its rules, and the pattern behind each wait |
| `tools/tests/prefetch_ahead_test.py`, `prefetch_tune_test.py` (the search and miss_left.py), `prefetch_rel_earlier_test.py` (`rel`, `--earlier`), `miss_census_test.cpp`, `silent_stores_test.py` | Their tests; run them after a change to any of these |

A rule inside a function that a hand-written native replaces never runs; the native can ask for it with the macro
`REX_PF_SITE_<address>(pointer)`.
