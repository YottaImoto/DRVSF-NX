// renut-ultimate (2026-12-11, the user: "BOLT's own instrumentation mode ... we'd write a small Switch version that writes
// the counter block to the SD card"): the app's half of a BOLT-instrumented Switch build (docs/bolt-switch.md).
//
// llvm-bolt -instrument (tools/switch/bolt) adds a counter to the branches of every function it rewrites, in a block
// of 64-bit counters inside the NRO's data segment, and links the Switch runtime (tools/switch/bolt/bolt_rt_switch.*).
// tools/switch/bolt/bolt_nro.py then fills renut_bolt_info below with where BOLT put things (link addresses). This file:
//  - Start: if the block is filled, points BOLT's two indirect-call slots at the runtime's handlers (BOLT's Linux
//    runtime does that in its entry hook, which an NRO never runs) and starts a dump thread, as banjo_pgo.cpp does
//    for GCC's counts (a libnx thread at the application's lowest priority);
//  - DumpNow: every renut_bolt_dump_seconds, when the game loses focus and at exit, writes the whole block and the
//    indirect calls seen to bolt/counters_<N>.bin next to the NRO (N = this session), through a .tmp file, so a dump
//    cut short leaves the previous one.
// On the PC, tools/switch/bolt/counters_to_fdata turns the dumps of the matching instrumented ELF into BOLT's .fdata.
// An NRO whose block was never filled (every normal build) does nothing here.

#include "renut_bolt.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include <switch.h>

REXCVAR_DEFINE_INT32(renut_bolt_dump_seconds, 60, "Renut",
                     "BOLT-instrumented NRO only (docs/bolt-switch.md): seconds between counter dumps to "
                     "bolt/counters_<N>.bin (also on losing focus and at exit). 0: only those two")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);
REXCVAR_DEFINE_BOOL(renut_bolt_indirect_calls, true, "Renut",
                    "BOLT-instrumented NRO only: record indirect calls (call site, target) for BOLT's call graph. "
                    "false: branch counters only")
    .lifecycle(rex::cvar::Lifecycle::kInitOnly);

// The block bolt_nro.py fills (its layout there: INFO_LAYOUT). In .data, so the packaging script can write it in the
// ELF's file image; volatile, so no read of it is folded into the compiled code.
struct RenutBoltInfo {
  char magic[8];             // "RNBOLTI0" as built, "RNBOLTI1" once filled
  uint64_t version;          // 1
  uint64_t self;             // this block's link address
  uint64_t counters;         // __bolt_instr_locations
  uint64_t num_counters;
  uint64_t ind_call_ptr;     // __bolt_ind_call_counter_func_pointer
  uint64_t ind_tailcall_ptr; // __bolt_ind_tailcall_counter_func_pointer
  uint64_t ind_call_handler;     // __bolt_instr_indirect_call
  uint64_t ind_tailcall_handler; // __bolt_instr_indirect_tailcall
  uint64_t ind_table;        // renut_bolt_ind_table (bolt_rt_switch.c)
  uint64_t ind_slots;
  uint64_t ind_dropped;      // renut_bolt_ind_dropped
  uint64_t num_ind_calls;
  uint64_t num_ind_targets;
  uint64_t num_funcs;
  uint8_t elf_id[32];        // SHA-256 of the instrumented ELF's .bolt.instr.tables: dumps pair with their ELF by it
  uint8_t reserved[8];
};
static_assert(sizeof(RenutBoltInfo) == 160, "bolt_nro.py's INFO_LAYOUT");

extern "C" {
__attribute__((used, aligned(64))) volatile RenutBoltInfo renut_bolt_info = {
    {'R', 'N', 'B', 'O', 'L', 'T', 'I', '0'}, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, {}, {}};
}

namespace renut::bolt {
namespace {

// One indirect-call slot, as bolt_rt_switch.c lays it out.
struct IndSlot {
  uint64_t target;
  uint32_t site;
  uint32_t state;
  uint64_t count;
};

struct Layout {
  uintptr_t base = 0;  // the NRO's load address: link address + base = run-time address
  RenutBoltInfo info{};
};

Layout g_layout;
bool g_active = false;
std::mutex g_dump_mutex;
std::filesystem::path g_file;
std::mutex g_thread_mutex;
std::condition_variable g_wake;
bool g_stop = false;
Thread g_libnx_thread;
bool g_libnx_thread_on = false;

bool ReadInfo(Layout &out) {
  char magic[8];
  for (int i = 0; i < 8; ++i) magic[i] = renut_bolt_info.magic[i];
  if (std::memcmp(magic, "RNBOLTI1", 8) != 0) return false;
  RenutBoltInfo copy;
  const volatile unsigned char *src = reinterpret_cast<const volatile unsigned char *>(&renut_bolt_info);
  unsigned char *dst = reinterpret_cast<unsigned char *>(&copy);
  for (size_t i = 0; i < sizeof(copy); ++i) dst[i] = src[i];
  if (copy.version != 1 || !copy.self || !copy.counters || !copy.num_counters) return false;
  out.info = copy;
  out.base = reinterpret_cast<uintptr_t>(&renut_bolt_info) - static_cast<uintptr_t>(copy.self);
  return true;
}

template <typename T>
T *At(uint64_t link_address) {
  return link_address ? reinterpret_cast<T *>(g_layout.base + static_cast<uintptr_t>(link_address)) : nullptr;
}

void PutU32(std::vector<unsigned char> &v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(static_cast<unsigned char>(x >> (8 * i)));
}
void PutU64(std::vector<unsigned char> &v, uint64_t x) {
  for (int i = 0; i < 8; ++i) v.push_back(static_cast<unsigned char>(x >> (8 * i)));
}

void Loop() {
  const int seconds = REXCVAR_GET(renut_bolt_dump_seconds);
  std::unique_lock<std::mutex> lock(g_thread_mutex);
  if (seconds <= 0) {
    g_wake.wait(lock, [] { return g_stop; });
    return;
  }
  while (!g_wake.wait_for(lock, std::chrono::seconds(seconds), [] { return g_stop; })) {
    lock.unlock();
    DumpNow();
    lock.lock();
  }
}

}  // namespace

void DumpNow() {
  if (!g_active) return;
  std::lock_guard<std::mutex> lock(g_dump_mutex);
  if (g_file.empty()) return;
  const RenutBoltInfo &info = g_layout.info;
  const uint64_t *counters = At<const uint64_t>(info.counters);
  if (!counters) return;

  // The indirect calls seen so far (filled slots only; the same pair may sit in two slots: the PC side adds them).
  std::vector<unsigned char> records;
  const IndSlot *table = At<const IndSlot>(info.ind_table);
  uint64_t dropped = 0;
  if (table && info.ind_slots) {
    for (uint64_t i = 0; i < info.ind_slots; ++i) {
      const IndSlot &s = table[i];
      if (__atomic_load_n(&s.state, __ATOMIC_ACQUIRE) != 2) continue;
      const uint64_t count = __atomic_load_n(&s.count, __ATOMIC_RELAXED);
      if (!count) continue;
      PutU64(records, s.target - g_layout.base);  // a link address, as BOLT's tables hold them
      PutU32(records, s.site);
      PutU32(records, 0);
      PutU64(records, count);
    }
    if (const uint64_t *d = At<const uint64_t>(info.ind_dropped)) dropped = __atomic_load_n(d, __ATOMIC_RELAXED);
  }

  std::vector<unsigned char> header;
  header.insert(header.end(), {'R', 'N', 'B', 'O', 'L', 'T', 'C', '1'});
  PutU32(header, 1);    // version
  PutU32(header, 128);  // header size
  PutU64(header, info.num_counters);
  PutU64(header, records.size() / 24);
  PutU64(header, dropped);
  PutU64(header, g_layout.base);
  PutU64(header, armTicksToNs(armGetSystemTick()) / 1000000ull);  // uptime, ms
  PutU64(header, info.num_ind_calls);
  PutU64(header, info.num_ind_targets);
  PutU64(header, info.num_funcs);
  header.insert(header.end(), info.elf_id, info.elf_id + 32);
  header.resize(128, 0);

  std::filesystem::path temporary = g_file;
  temporary += ".tmp";
  std::FILE *f = std::fopen(temporary.string().c_str(), "wb");
  if (!f) return;
  static std::vector<char> buffer(1 << 20);
  std::setvbuf(f, buffer.data(), _IOFBF, buffer.size());
  bool ok = std::fwrite(header.data(), 1, header.size(), f) == header.size();
  // The counters through a bounce buffer, 256 KB at a time, so the file system only ever sees the stdio buffer's 1 MB
  // writes from the heap (other threads go on counting meanwhile: a dump is a moment's snapshot). 2026-12-12, every
  // function instrumented: 15.5 MB of counters in one fwrite went to the file system straight from the data segment,
  // and the whole console stopped answering 1 MB into the first dump (the .tmp file held exactly the first flush). The
  // hot functions' 1.7 MB had gone through the same way 25 times.
  const size_t counter_bytes = static_cast<size_t>(info.num_counters) * sizeof(uint64_t);
  static std::vector<unsigned char> bounce(256 << 10);
  const unsigned char *from = reinterpret_cast<const unsigned char *>(counters);
  for (size_t off = 0; ok && off < counter_bytes; off += bounce.size()) {
    const size_t n = std::min(bounce.size(), counter_bytes - off);
    std::memcpy(bounce.data(), from + off, n);
    ok = std::fwrite(bounce.data(), 1, n, f) == n;
  }
  ok = ok && (records.empty() || std::fwrite(records.data(), 1, records.size(), f) == records.size());
  const bool closed = std::fclose(f) == 0;
  if (!ok || !closed) return;  // the previous complete dump stays
  std::error_code ec;
  std::filesystem::rename(temporary, g_file, ec);
  if (ec) {
    std::filesystem::remove(g_file, ec);
    std::filesystem::rename(temporary, g_file, ec);
  }
  REXLOG_INFO("[bolt] counters dumped: {} counters, {} indirect-call pairs ({} dropped) to {}", info.num_counters,
              records.size() / 24, dropped, g_file.string());
}

void Start() {
  if (!ReadInfo(g_layout)) return;  // not an instrumented NRO
  g_active = true;
  const RenutBoltInfo &info = g_layout.info;
  // BOLT's handlers through the two slots its instrumented call sites read (0: the call goes on unrecorded).
  if (REXCVAR_GET(renut_bolt_indirect_calls) && info.ind_table && info.ind_slots) {
    using Handler = void (*)();
    if (auto *slot = At<Handler>(info.ind_call_ptr)) *slot = At<void()>(info.ind_call_handler);
    if (auto *slot = At<Handler>(info.ind_tailcall_ptr)) *slot = At<void()>(info.ind_tailcall_handler);
  }
  const std::filesystem::path folder = rex::filesystem::GetExecutableFolder() / "bolt";
  std::error_code ec;
  std::filesystem::create_directories(folder, ec);
  for (int n = 1; n < 100000; ++n) {
    const std::filesystem::path candidate = folder / ("counters_" + std::to_string(n) + ".bin");
    std::filesystem::path temporary = candidate;
    temporary += ".tmp";
    if (!std::filesystem::exists(candidate, ec) && !std::filesystem::exists(temporary, ec)) {
      g_file = candidate;
      break;
    }
  }
  REXLOG_INFO("[bolt] instrumented NRO: {} counters, {} indirect call sites, {} functions, image base 0x{:x}; "
              "indirect calls {}; dumps to {}",
              info.num_counters, info.num_ind_calls, info.num_funcs, g_layout.base,
              REXCVAR_GET(renut_bolt_indirect_calls) ? "recorded" : "off", g_file.string());
  if (g_file.empty()) return;
  if (R_SUCCEEDED(threadCreate(&g_libnx_thread, [](void *) { Loop(); }, nullptr, nullptr, 0x10000, 0x3B, -2))) {
    if (R_SUCCEEDED(threadStart(&g_libnx_thread))) {
      g_libnx_thread_on = true;
      return;
    }
    threadClose(&g_libnx_thread);
  }
  REXLOG_WARN("[bolt] no dump thread: dumps on losing focus and at exit only");
}

void Stop() {
  if (!g_active) return;
  {
    std::lock_guard<std::mutex> lock(g_thread_mutex);
    g_stop = true;
  }
  g_wake.notify_all();
  if (g_libnx_thread_on) {
    threadWaitForExit(&g_libnx_thread);
    threadClose(&g_libnx_thread);
    g_libnx_thread_on = false;
  }
  DumpNow();
}

}  // namespace renut::bolt
