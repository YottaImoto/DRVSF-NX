// renut-ultimate (2026-12-11, the user: BOLT's own instrumentation on the console): the Switch side of a BOLT-instrumented
// build (docs/bolt-switch.md). See renut_bolt.cpp. In every build that was not instrumented by tools/switch/bolt these
// find their info block unfilled and do nothing.

#pragma once

namespace renut::bolt {

#if !defined(__SWITCH__)
inline void Start() {}
inline void DumpNow() {}
inline void Stop() {}
#else
// An instrumented NRO: turns BOLT's indirect-call handlers on, picks this session's file
// (bolt/counters_<N>.bin next to the executable) and starts the periodic dumps (renut_bolt_dump_seconds).
void Start();
// Writes every counter so far to this session's file (the whole session each time, replacing the previous dump).
void DumpNow();
// The last dump, then the dump thread ends.
void Stop();
#endif

}  // namespace renut::bolt
