// drvsf-nx: native replacements for Driver: San Francisco's hottest CPU bottlenecks
// identified from Switch stack sampling (rex_profile.log) and PGO .gcda arc counts:
//   1. sub_82662C18 (6.10% total console CPU) - busy-spin wait loop polling 10 job-ring slots.
//   2. sub_825B9C40 / sub_825C1420 / sub_825C1950 - XDK CRT memmove / memcpy / memset.
//   3. sub_825B4078 / sub_825B4148 / sub_825B3EF0 / sub_825B50E0 / sub_825B51C0 / sub_825B43C8
//      (2.45+ BILLION PGO arcs, 22% of all 7 XT@82689580 workers!) - render-state hash/scatter/dirty-diff.
//   4. sub_822FDE60 / sub_822FD6F8 (2.98 BILLION PGO arcs) - LZX Aligned-Offset & Verbatim decode.
//   5. sub_82472A40 (260M PGO arcs) - Wwise mono 16.16 fixed-point audio linear resampler.
//   6. sub_82654180 (722M PGO arcs, 3.2% of workers) - AoS->SoA 4x4->3x4 float transpose.
//   7. sub_822E0A50 (290M PGO arcs) - byte-by-byte zeroing loop -> memset.
//   8. sub_82670260 (10% of worker 6792) - render-state dispatch + 64-bit dirty bitmask.
//   9. sub_824BB000 (6.5% of Audio thread) - Wwise 4-channel FDN Reverb delay-line + Hadamard matrix.
//  10. sub_824C5370 (4.8% of Audio thread) - 4x oversampled wavetable + 3x biquad engine synth.
//  11. sub_8267BA68 / sub_8267B8D0 / sub_8267B138 / sub_8267B6E0 / sub_8267F9A0 / sub_8267F828
//      (35-45% of #B47 physics dip workers!) - 2D XZ road/collision BSP tree closest-point & raycast
//      queries + outer sector/sphere-cull loops + inline sector-cache hit fast path.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <thread>

#if defined(__aarch64__)
#include <arm_neon.h>
#endif

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/ppc.h>

REXCVAR_DEFINE_INT32(dsf_ai_fp_iters, 2, "DSF/AI",
                     "Max fixed-point refinement iterations in AI planner (sub_829EBD20/sub_829EBDF8). "
                     "5 = original Xbox 360, 0..4 = lower worst-case CPU spikes.");
REXCVAR_DEFINE_INT32(dsf_ai_cand_limit, 4, "DSF/AI",
                     "Max maneuver candidate rollouts in AI planner (sub_829F6350). "
                     "0 or 6 = original Xbox 360, 1..5 = lower worst-case CPU spikes.");
REXCVAR_DEFINE_BOOL(dsf_ai_extra_variants, true, "DSF/AI",
                    "Run secondary throttle/brake variants (cost3/cost5) in AI planner (sub_829F5E10).");

#include "cpu/banjo_hot_common.h"

#if defined(__SWITCH__)
extern "C" void svcSleepThread(int64_t nano);
#endif

REX_EXTERN(sub_82245868);
REX_EXTERN(__imp__sub_82653C18);
extern "C" [[gnu::hot]] REX_FUNC(sub_82653C18);
REX_EXTERN(sub_826C9F80);
REX_EXTERN(sub_829E6098);
REX_EXTERN(sub_829E7448);
REX_EXTERN(sub_829EB598);
REX_EXTERN(sub_829F0590);
REX_EXTERN(__imp__sub_825BD168);
REX_EXTERN(__imp__sub_825B4078);
REX_EXTERN(__imp__sub_825B3EF0);
REX_EXTERN(__imp__sub_825B4148);
REX_EXTERN(__imp__sub_825B43C8);
REX_EXTERN(__imp__sub_825B53C0);
REX_EXTERN(__imp__sub_825B4BF8);
REX_EXTERN(__imp__sub_825B48F8);
REX_EXTERN(__imp__sub_825B4960);
REX_EXTERN(__imp__sub_825B4D98);
REX_EXTERN(__imp__sub_822455D8);
REX_EXTERN(__imp__sub_8267D950);
REX_EXTERN(__imp__sub_829E2578);
REX_EXTERN(__imp__sub_829E27F0);
REX_EXTERN(__imp__sub_829E28D0);
REX_EXTERN(__imp__sub_829E3340);
REX_EXTERN(__imp__sub_829EBD20);
REX_EXTERN(__imp__sub_829EBDF8);
REX_EXTERN(__imp__sub_829F5CD8);
REX_EXTERN(__imp__sub_829F5E10);
REX_EXTERN(__imp__sub_82A13190);

// Force GCC LTO+PGO to place every native hook wrapper (which has 0 .gcda hits
// because hooks are added/updated after PGO training) in .text.hot with hot -O3
// optimization instead of banishing inlined hook bodies to cold .text!
#define DSF_HOT_DECL(name) extern "C" [[gnu::hot]] REX_FUNC(name)

namespace {

[[gnu::always_inline]] inline uint32_t LoadGuestU32Volatile(const uint8_t* base, uint32_t ea) {
  const uint32_t raw = *reinterpret_cast<const volatile uint32_t*>(base + ea);
  return __builtin_bswap32(raw);
}

[[gnu::always_inline]] inline uint32_t LoadGuestU32Raw(const uint8_t* base, uint32_t ea) {
  uint32_t raw;
  std::memcpy(&raw, base + ea, 4);
  return raw;
}

[[gnu::always_inline]] inline void StoreGuestU32Raw(uint8_t* base, uint32_t ea, uint32_t raw) {
  std::memcpy(base + ea, &raw, 4);
}

[[gnu::always_inline]] inline uint32_t LoadGuestU32(const uint8_t* base, uint32_t ea) {
  uint32_t raw;
  std::memcpy(&raw, base + ea, 4);
  return __builtin_bswap32(raw);
}

[[gnu::always_inline]] inline void StoreGuestU32(uint8_t* base, uint32_t ea, uint32_t val) {
  uint32_t raw = __builtin_bswap32(val);
  std::memcpy(base + ea, &raw, 4);
}

[[gnu::always_inline]] inline uint64_t LoadGuestU64Raw(const uint8_t* base, uint32_t ea) {
  uint64_t raw;
  std::memcpy(&raw, base + ea, 8);
  return raw;
}

[[gnu::always_inline]] inline void StoreGuestU64Raw(uint8_t* base, uint32_t ea, uint64_t raw) {
  std::memcpy(base + ea, &raw, 8);
}

[[gnu::always_inline]] inline uint64_t LoadGuestU64(const uint8_t* base, uint32_t ea) {
  uint64_t raw;
  std::memcpy(&raw, base + ea, 8);
  return __builtin_bswap64(raw);
}

[[gnu::always_inline]] inline void StoreGuestU64(uint8_t* base, uint32_t ea, uint64_t val) {
  uint64_t raw = __builtin_bswap64(val);
  std::memcpy(base + ea, &raw, 8);
}

[[gnu::always_inline]] inline uint16_t LoadGuestU16(const uint8_t* base, uint32_t ea) {
  uint16_t raw;
  std::memcpy(&raw, base + ea, 2);
  return __builtin_bswap16(raw);
}

[[gnu::always_inline]] inline void StoreGuestU16(uint8_t* base, uint32_t ea, uint16_t val) {
  uint16_t raw = __builtin_bswap16(val);
  std::memcpy(base + ea, &raw, 2);
}

[[gnu::always_inline]] inline float LoadGuestF32(const uint8_t* base, uint32_t ea) {
  uint32_t bits = LoadGuestU32(base, ea);
  float val;
  std::memcpy(&val, &bits, 4);
  return val;
}

[[gnu::always_inline]] inline void LoadGuestF32x2(const uint8_t* ptr, float& f0, float& f1) {
  uint64_t raw;
  std::memcpy(&raw, ptr, 8);
  const uint64_t swapped = __builtin_bswap64(raw);
  const uint32_t hi = static_cast<uint32_t>(swapped >> 32);
  const uint32_t lo = static_cast<uint32_t>(swapped);
  std::memcpy(&f0, &hi, 4);
  std::memcpy(&f1, &lo, 4);
}

[[gnu::always_inline]] inline void StoreGuestF32(uint8_t* base, uint32_t ea, float val) {
  uint32_t bits;
  std::memcpy(&bits, &val, 4);
  StoreGuestU32(base, ea, bits);
}

[[gnu::always_inline]] inline void LzxConsumeBits(const uint8_t* base, uint32_t& src_ptr,
                                                  uint32_t& bitbuf, int8_t& bits_left,
                                                  uint32_t n) {
  bits_left = static_cast<int8_t>(bits_left - static_cast<int8_t>(n));
  bitbuf = (n >= 32u) ? 0u : (bitbuf << n);
  if (bits_left <= 0) {
    const uint32_t w = static_cast<uint32_t>(base[src_ptr]) |
                       (static_cast<uint32_t>(base[src_ptr + 1u]) << 8);
    src_ptr += 2u;
    const uint32_t sh = static_cast<uint32_t>(-static_cast<int32_t>(bits_left));
    bits_left = static_cast<int8_t>(bits_left + 16);
    if (sh < 32u)
      bitbuf |= (w << sh);
  }
}

[[gnu::always_inline]] inline bool PlainGuestRange(uint32_t addr, uint32_t len) {
  if (addr < 0x7F000000u)
    return len <= 0x7F000000u - addr;
  if (addr >= 0x80000000u) {
#if defined(__SWITCH__)
    return len <= (0xFFFFFFFFu - addr);
#else
    return addr < 0xE0000000u && len <= 0xE0000000u - addr;
#endif
  }
  return false;
}

[[gnu::always_inline]] inline void TrackRange(uint32_t& lo, uint32_t& hi, uint32_t off,
                                              uint32_t len) {
  if (off < lo)
    lo = off;
  const uint32_t end = off + len;
  if (end > hi)
    hi = end;
}

[[gnu::always_inline]] inline void FlushTrackedCards(uint8_t* base, const uint32_t bases[3],
                                                     const uint32_t lo[3], const uint32_t hi[3]) {
  for (uint32_t t = 0; t < 3u; ++t) {
    if (lo[t] < hi[t]) {
      const uint32_t start = (bases[t] + lo[t]) & ~0xFu;
      const uint32_t end = bases[t] + hi[t];
      banjo::hot::Card(base, start, end - start);
    }
  }
}

}  // namespace

// ---------------------------------------------------------------------------
// 1. sub_82662C18: command/job ring spin-wait loop (exact match to renut_recomp.57.cpp:20459)
// ---------------------------------------------------------------------------
REX_EXTERN(__imp__sub_82662C18);
DSF_HOT_DECL(sub_82662C18);
REX_HOOK_RAW(sub_82662C18) {
  const uint32_t target = ctx.r3.u32;
  constexpr uint32_t kBaseA = 0x8327BB60u;
  constexpr uint32_t kBaseB = 0x8327BCA0u;

  uint32_t r8 = 0;
  uint32_t r11 = 0;
  uint32_t spins = 0;
  for (;;) {
    for (uint32_t off = 0; off < 320u; off += 32u) {
      r8 = LoadGuestU32Volatile(base, kBaseA + 4u + off);
      const uint32_t r5 = LoadGuestU32Volatile(base, kBaseB + 4u + off);
      if (r8 < r5)
        break;
    }
    r11 = 0;
    for (uint32_t off = 0; off < 320u; off += 32u) {
      if (LoadGuestU32Volatile(base, kBaseA + 12u + off) != 0u)
        r11 = 1u;
    }
    if (r8 >= target || (r11 & 0xFFu) != 0u)
      break;
    ++spins;
#if defined(__SWITCH__)
    if (spins < 8u) {
      __asm__ volatile("yield" ::: "memory");
    } else if (spins < 12u) {
      svcSleepThread(0);
    } else if (spins < 24u) {
      svcSleepThread(50000);   // 50 us backoff
    } else {
      svcSleepThread(150000);  // 150 us backoff: zero CPU burn while idle
    }
#else
    if (spins >= 8u)
      std::this_thread::yield();
#endif
  }
  ctx.r3.u64 = r11;
}

// ---------------------------------------------------------------------------
// 2. sub_825B9C40: XDK CRT memmove (r3=dst, r4=src, r5=len -> returns dst)
// ---------------------------------------------------------------------------
REX_EXTERN(__imp__sub_825B9C40);
DSF_HOT_DECL(sub_825B9C40);
REX_HOOK_RAW(sub_825B9C40) {
  const uint32_t dst = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32;
  const uint32_t len = ctx.r5.u32;
  if (dst == src || len == 0u)
    return;
  if (PlainGuestRange(dst, len) && PlainGuestRange(src, len)) [[likely]] {
    std::memmove(base + dst, base + src, len);
    banjo::hot::Card(base, dst, len);
    ctx.r3.u64 = dst;
    return;
  }
  __imp__sub_825B9C40(ctx, base);
}

// ---------------------------------------------------------------------------
// 3. sub_825C1420 / sub_822E1118: XDK CRT memcpy & XMemCpy
//    (r3=dst, r4=src, r5=len -> returns dst)
// ---------------------------------------------------------------------------
[[gnu::hot, gnu::always_inline]] inline bool TryFastGuestMemcpy(PPCContext& ctx,
                                                                uint8_t* __restrict base) {
  const uint32_t dst = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32;
  const uint32_t len = ctx.r5.u32;
  const uint32_t slot = ctx.r1.u32 - 8u;
  const bool smears = len > 0u && dst > src && (dst - src) < len;
  const bool covers_slot = uint64_t(uint32_t(slot + 7u - dst)) < uint64_t(len) + 7u;
  if (!smears && !covers_slot && PlainGuestRange(dst, len) && PlainGuestRange(src, len)) [[likely]] {
    if (len > 0u && dst != src) {
      std::memmove(base + dst, base + src, len);
      banjo::hot::Card(base, dst, len);
    }
    ctx.r3.u64 = dst;
    return true;
  }
  return false;
}

REX_EXTERN(__imp__sub_825C1420);
DSF_HOT_DECL(sub_825C1420);
REX_HOOK_RAW(sub_825C1420) {
  if (!TryFastGuestMemcpy(ctx, base)) [[unlikely]] {
    __imp__sub_825C1420(ctx, base);
  }
}

REX_EXTERN(__imp__sub_822E1118);
DSF_HOT_DECL(sub_822E1118);
REX_HOOK_RAW(sub_822E1118) {
  if (!TryFastGuestMemcpy(ctx, base)) [[unlikely]] {
    __imp__sub_822E1118(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 4. sub_825C1950 / sub_822E1410: XDK CRT memset & XMemSet
//    (r3=dst, r4=byte, r5=len -> returns dst)
// ---------------------------------------------------------------------------
[[gnu::hot, gnu::always_inline]] inline bool TryFastGuestMemset(PPCContext& ctx,
                                                                uint8_t* __restrict base) {
  const uint32_t dst = ctx.r3.u32;
  const int val = static_cast<int>(ctx.r4.u8);
  const uint32_t len = ctx.r5.u32;
  if (len == 0u) {
    ctx.r3.u64 = dst;
    return true;
  }
  if (PlainGuestRange(dst, len)) [[likely]] {
    std::memset(base + dst, val, len);
    banjo::hot::Card(base, dst, len);
    ctx.r3.u64 = dst;
    return true;
  }
  return false;
}

REX_EXTERN(__imp__sub_825C1950);
DSF_HOT_DECL(sub_825C1950);
REX_HOOK_RAW(sub_825C1950) {
  if (!TryFastGuestMemset(ctx, base)) [[unlikely]] {
    __imp__sub_825C1950(ctx, base);
  }
}

REX_EXTERN(__imp__sub_822E1410);
DSF_HOT_DECL(sub_822E1410);
REX_HOOK_RAW(sub_822E1410) {
  if (!TryFastGuestMemset(ctx, base)) [[unlikely]] {
    __imp__sub_822E1410(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 5. Render-state hash/scatter/dirty-diff subsystem (0x825B3EF0..0x825B51C0)
//    2.45+ BILLION PGO arcs (~22% of all 7 XT@82689580 workers)!
//    Optimized with:
//    - [[gnu::hot]] (PGO .gcda has 0 hits for hooks)
//    - Hoisted cur_bases[3] / prev_bases[3] outside all loops
//    - Deferred Card tracking (at most 3-6 Card calls per function instead of 500-2000!)
//    - Raw big-endian hash key comparison (zero bswap32 in hash walk)
//    - ARM64 NEON 128-bit masked compare + software prefetching
// ---------------------------------------------------------------------------
namespace {

// Generation-tagged 4 KB L1D flat shadow hash table for sub_825B3EF0 -> sub_825B4078.
// Eliminates big-endian guest linked-list pointer chasing (~950 samples in NativeSub825B4148Body).
// Validated against guest table_base + 5 guest header/node words on entry to 4078, so any
// cross-thread or fallback modification of the guest table seamlessly falls back to the guest list.
struct RenderStateShadowHT {
  uint32_t table_base = 0u;
  uint32_t count = 0u;
  uint32_t sig_cnt0 = 0u;
  uint32_t sig_cnt1 = 0u;
  uint32_t sig_first_k = 0u;
  uint32_t sig_last_k = 0u;
  uint32_t sig_b0_head = 0u;
  uint32_t first_bucket = 0u;
  uint8_t gen = 0u;
  bool guest_ht_valid = true;
  alignas(64) uint64_t slots[512] = {};
  alignas(64) uint16_t slot_k[512] = {};
};

struct RenderStateShadowCache {
  RenderStateShadowHT tables[2];
  uint32_t mru = 0u;
};

thread_local RenderStateShadowCache g_rs_shadow_cache;

[[gnu::hot, gnu::always_inline]] inline void InvalidateRenderStateShadowHT(uint32_t table_base) {
  for (uint32_t s = 0; s < 2u; ++s) {
    if (g_rs_shadow_cache.tables[s].table_base == table_base) {
      g_rs_shadow_cache.tables[s].table_base = 0u;
      g_rs_shadow_cache.tables[s].gen = 0u;
    }
  }
}

[[gnu::hot, gnu::always_inline]] inline RenderStateShadowHT& AllocRenderStateShadowHT(
    uint32_t table_base) {
  uint32_t s;
  if (g_rs_shadow_cache.tables[0].table_base == table_base) {
    s = 0u;
  } else if (g_rs_shadow_cache.tables[1].table_base == table_base) {
    s = 1u;
  } else {
    s = 1u - g_rs_shadow_cache.mru;
  }
  g_rs_shadow_cache.mru = s;
  RenderStateShadowHT& st = g_rs_shadow_cache.tables[s];
  uint8_t gen = static_cast<uint8_t>(st.gen + 1u);
  if (gen == 0u) [[unlikely]] {
    std::memset(st.slots, 0, sizeof(st.slots));
    gen = 1u;
  }
  st.gen = gen;
  st.table_base = table_base;
  return st;
}

[[gnu::hot, gnu::always_inline]] inline bool NativeSub825B4078Deferred(
    uint8_t* __restrict base, uint32_t table_base, uint32_t desc, uint32_t dst0, uint32_t dst1,
    uint32_t dst2, uint32_t& dirty_mask, uint32_t& max_off_any) {
  if (!PlainGuestRange(desc, 16u)) [[unlikely]]
    return false;

  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count == 0u)
    return true;

  const uint32_t arr_vec = LoadGuestU32(base, desc + 8u);
  const uint32_t arr_meta = LoadGuestU32(base, desc + 12u);
  if (count > 0x01000000u ||
      !PlainGuestRange(arr_vec & ~0xFu, (count << 4) + 16u) ||
      !PlainGuestRange(arr_meta, count << 3)) [[unlikely]]
    return false;

  const uint32_t slot_base = table_base + (24751u << 2);
  const uint32_t dst0_al = dst0 & ~0xFu;
  const uint32_t dst1_al = dst1 & ~0xFu;
  const uint32_t dst2_al = dst2 & ~0xFu;

  // Check thread-local 4 KB L1D flat shadow hash table first.
  const RenderStateShadowHT* st = nullptr;
  for (uint32_t s = 0; s < 2u; ++s) {
    const RenderStateShadowHT& cand = g_rs_shadow_cache.tables[s];
    if (cand.table_base == table_base && cand.gen != 0u && cand.guest_ht_valid) {
      if (cand.count == 0u) {
        if (LoadGuestU32Raw(base, table_base + 116016u) == 0u &&
            LoadGuestU32Raw(base, table_base + 116020u) == 0u) {
          return true;
        }
      } else {
        const uint32_t last_node = table_base + 116032u + (cand.count - 1u) * 12u;
        if (LoadGuestU32Raw(base, table_base + 116016u) == cand.sig_cnt0 &&
            LoadGuestU32Raw(base, table_base + 116020u) == cand.sig_cnt1 &&
            LoadGuestU32Raw(base, table_base + 116032u) == cand.sig_first_k &&
            LoadGuestU32Raw(base, last_node) == cand.sig_last_k &&
            LoadGuestU32Raw(base, table_base + 119104u + (cand.first_bucket << 2)) ==
                cand.sig_b0_head) [[likely]] {
          st = &cand;
        }
      }
      break;
    }
  }

  if (st != nullptr) [[likely]] {
    const uint64_t* __restrict slots = st->slots;
    const uint32_t gen = st->gen;
    const uint8_t* __restrict meta_ptr = base + arr_meta;
    uint8_t* const dst_al_tbl[3] = {base + dst0_al, base + dst1_al, base + dst2_al};
    uint8_t* const dst_16_tbl[3] = {base + dst0 + 16u, base + dst1 + 16u, base + dst2 + 16u};

    auto apply_hit = [&](uint32_t idx, uint32_t val0_raw, uint64_t hit) {
      const uint32_t slot_idx = static_cast<uint32_t>(hit >> 32) & 0xFFu;
      const uint32_t off_a = (static_cast<uint32_t>(hit >> 40) & 0xFFu) << 5;
      const uint32_t off_b = (static_cast<uint32_t>(hit >> 48) & 0xFFu) << 5;
      const uint32_t vec_ea = (arr_vec + (idx << 4)) & ~0xFu;

      uint64_t v0, v1;
      std::memcpy(&v0, base + vec_ea, 8u);
      std::memcpy(&v1, base + vec_ea + 8u, 8u);

      if (slot_idx < 3u) [[likely]] {
        uint8_t* const da = dst_al_tbl[slot_idx];
        uint8_t* const d16 = dst_16_tbl[slot_idx];
        std::memcpy(da + off_a, &v0, 8u);
        std::memcpy(da + off_a + 8u, &v1, 8u);
        std::memcpy(d16 + off_a, &val0_raw, 4u);
        dirty_mask |= (1u << slot_idx);
        if (off_a > max_off_any) max_off_any = off_a;
        if (off_b != off_a) {
          std::memcpy(da + off_b, &v0, 8u);
          std::memcpy(da + off_b + 8u, &v1, 8u);
          std::memcpy(d16 + off_b, &val0_raw, 4u);
          if (off_b > max_off_any) max_off_any = off_b;
        }
      } else {
        const uint32_t dst_base = LoadGuestU32(base, slot_base + (slot_idx << 2));
        const uint32_t dst_a = dst_base + off_a;
        std::memcpy(base + (dst_a & ~0xFu), &v0, 8u);
        std::memcpy(base + (dst_a & ~0xFu) + 8u, &v1, 8u);
        StoreGuestU32Raw(base, dst_a + 16u, val0_raw);
        banjo::hot::Card(base, dst_a & ~0xFu, 32u);
        if (off_b != off_a) {
          const uint32_t dst_b = dst_base + off_b;
          std::memcpy(base + (dst_b & ~0xFu), &v0, 8u);
          std::memcpy(base + (dst_b & ~0xFu) + 8u, &v1, 8u);
          StoreGuestU32Raw(base, dst_b + 16u, val0_raw);
          banjo::hot::Card(base, dst_b & ~0xFu, 32u);
        }
      }
    };

    auto probe_ht = [&](uint32_t key_raw, uint32_t h) -> uint64_t {
      while (true) {
        const uint64_t e = slots[h];
        if (static_cast<uint32_t>(e >> 56) != gen)
          return 0ull;
        if (static_cast<uint32_t>(e) == key_raw) [[likely]]
          return e;
        h = (h + 1u) & 511u;
      }
    };

    uint32_t i = 0u;
    const uint32_t count4 = count & ~3u;
    for (; i < count4; i += 4u) {
      if (i + 8u < count) {
        __builtin_prefetch(meta_ptr + ((i + 8u) << 3), 0, 1);
        __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 1);
      }
      uint64_t m0, m1, m2, m3;
      std::memcpy(&m0, meta_ptr + ((i + 0u) << 3), 8u);
      std::memcpy(&m1, meta_ptr + ((i + 1u) << 3), 8u);
      std::memcpy(&m2, meta_ptr + ((i + 2u) << 3), 8u);
      std::memcpy(&m3, meta_ptr + ((i + 3u) << 3), 8u);

      const uint32_t k0 = static_cast<uint32_t>(m0 >> 32);
      const uint32_t k1 = static_cast<uint32_t>(m1 >> 32);
      const uint32_t k2 = static_cast<uint32_t>(m2 >> 32);
      const uint32_t k3 = static_cast<uint32_t>(m3 >> 32);

      const uint32_t h0 = (k0 * 0x9E3779B1u) >> 23;
      const uint32_t h1 = (k1 * 0x9E3779B1u) >> 23;
      const uint32_t h2 = (k2 * 0x9E3779B1u) >> 23;
      const uint32_t h3 = (k3 * 0x9E3779B1u) >> 23;

      __builtin_prefetch(slots + h0, 0, 3);
      __builtin_prefetch(slots + h1, 0, 3);
      __builtin_prefetch(slots + h2, 0, 3);
      __builtin_prefetch(slots + h3, 0, 3);

      const uint64_t hit0 = probe_ht(k0, h0);
      const uint64_t hit1 = probe_ht(k1, h1);
      const uint64_t hit2 = probe_ht(k2, h2);
      const uint64_t hit3 = probe_ht(k3, h3);

      // Apply stores strictly in original order (0, 1, 2, 3) to preserve duplicate-key semantics.
      if (hit0 != 0ull) apply_hit(i + 0u, static_cast<uint32_t>(m0), hit0);
      if (hit1 != 0ull) apply_hit(i + 1u, static_cast<uint32_t>(m1), hit1);
      if (hit2 != 0ull) apply_hit(i + 2u, static_cast<uint32_t>(m2), hit2);
      if (hit3 != 0ull) apply_hit(i + 3u, static_cast<uint32_t>(m3), hit3);
    }

    for (; i < count; ++i) {
      uint64_t meta64;
      std::memcpy(&meta64, meta_ptr + (i << 3), 8u);
      const uint32_t key_raw = static_cast<uint32_t>(meta64 >> 32);
      const uint32_t h = (key_raw * 0x9E3779B1u) >> 23;
      const uint64_t hit = probe_ht(key_raw, h);
      if (hit != 0ull)
        apply_hit(i, static_cast<uint32_t>(meta64), hit);
    }
    return true;
  }

  // Fallback: guest big-endian linked-list hash walk.
  const uint32_t hash_base = table_base + (29776u << 2);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t entry_ea = arr_meta + (i << 3);
    const uint64_t meta64 = LoadGuestU64Raw(base, entry_ea);
    const uint32_t val0_raw = static_cast<uint32_t>(meta64);
    const uint32_t key_raw = static_cast<uint32_t>(meta64 >> 32);
    const uint32_t bucket = static_cast<uint32_t>(meta64 >> 56);
    uint32_t node = LoadGuestU32(base, hash_base + (bucket << 2));
    while (node != 0u && LoadGuestU32Raw(base, node) != key_raw) {
      node = LoadGuestU32(base, node + 8u);
    }
    if (node == 0u)
      continue;

    const uint32_t vec_ea = (arr_vec + (i << 4)) & ~0xFu;
    const uint32_t n4 = LoadGuestU32Raw(base, node + 4u);
    const uint32_t slot_idx = __builtin_bswap16(static_cast<uint16_t>(n4));
    const uint32_t off_a = ((n4 >> 16) & 0xFFu) << 5;
    const uint32_t off_b = (n4 >> 24) << 5;

    uint8_t vec_raw[16];
    std::memcpy(vec_raw, base + vec_ea, 16u);

    if (slot_idx < 3u) [[likely]] {
      const uint32_t dst_base = (slot_idx == 0u) ? dst0 : ((slot_idx == 1u) ? dst1 : dst2);
      const uint32_t dst_base_al =
          (slot_idx == 0u) ? dst0_al : ((slot_idx == 1u) ? dst1_al : dst2_al);
      std::memcpy(base + dst_base_al + off_a, vec_raw, 16u);
      StoreGuestU32Raw(base, dst_base + off_a + 16u, val0_raw);
      dirty_mask |= (1u << slot_idx);
      if (off_a > max_off_any) max_off_any = off_a;
      if (off_b != off_a) {
        std::memcpy(base + dst_base_al + off_b, vec_raw, 16u);
        StoreGuestU32Raw(base, dst_base + off_b + 16u, val0_raw);
        if (off_b > max_off_any) max_off_any = off_b;
      }
    } else {
      const uint32_t dst_base = LoadGuestU32(base, slot_base + (slot_idx << 2));
      const uint32_t dst_a = dst_base + off_a;
      std::memcpy(base + (dst_a & ~0xFu), vec_raw, 16u);
      StoreGuestU32Raw(base, dst_a + 16u, val0_raw);
      banjo::hot::Card(base, dst_a & ~0xFu, 32u);
      if (off_b != off_a) {
        const uint32_t dst_b = dst_base + off_b;
        std::memcpy(base + (dst_b & ~0xFu), vec_raw, 16u);
        StoreGuestU32Raw(base, dst_b + 16u, val0_raw);
        banjo::hot::Card(base, dst_b & ~0xFu, 32u);
      }
    }
  }
  return true;
}

[[gnu::hot, gnu::always_inline]] inline void FlushDirtyTableCards(
    uint8_t* __restrict base, uint32_t b0, uint32_t b1, uint32_t b2, uint32_t dirty_mask,
    uint32_t max_off_any) {
  if (dirty_mask == 0u)
    return;
  const uint32_t len = max_off_any + 32u;
  if (dirty_mask & 1u) banjo::hot::Card(base, b0 & ~0xFu, len);
  if (dirty_mask & 2u) banjo::hot::Card(base, b1 & ~0xFu, len);
  if (dirty_mask & 4u) banjo::hot::Card(base, b2 & ~0xFu, len);
}

[[gnu::hot, gnu::always_inline]] inline void EmitDirtyStateScalars(
    uint8_t* __restrict base, uint32_t table_base, uint32_t cur0, uint32_t cur1, uint32_t cur2,
    uint32_t prev0, uint32_t prev1, uint32_t prev2, uint32_t& dirty_prev_mask,
    uint32_t& max_prev_off, uint32_t& out_count, uint32_t t, uint32_t idx_a) {
  const uint32_t off_a = idx_a << 5;
  uint32_t cur_base, prev_base;
  if (t < 3u) [[likely]] {
    cur_base = (t == 0u) ? cur0 : ((t == 1u) ? cur1 : cur2);
    prev_base = (t == 0u) ? prev0 : ((t == 1u) ? prev1 : prev2);
    dirty_prev_mask |= (1u << t);
    if (off_a > max_prev_off) max_prev_off = off_a;
  } else {
    cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
    prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
  }
  const uint32_t cur_a = cur_base + off_a;
  const uint32_t prev_a = prev_base + off_a;
  const uint32_t out_ea = table_base + ((out_count + 3104u) << 5);

  uint8_t entry32[32];
  std::memcpy(entry32, base + (cur_a & ~0xFu), 16u);
  std::memcpy(entry32 + 16u, base + cur_a + 16u, 16u);

  std::memcpy(base + (prev_a & ~0xFu), entry32, 16u);
  std::memcpy(base + prev_a + 16u, entry32 + 16u, 16u);
  if (t >= 3u) [[unlikely]]
    banjo::hot::Card(base, prev_a & ~0xFu, 32u);

  std::memcpy(base + (out_ea & ~0xFu), entry32, 16u);
  std::memcpy(base + out_ea + 16u, entry32 + 16u, 16u);

  ++out_count;
}

// Fast 128-bit masked compare using pure 64-bit GPR ldp+eor+orr:
// Avoids Cortex-A57's 6-8 cycle NEON-to-GPR cross-domain stall (fmov x, d) on every
// slot check, while skipping mask_table[flag_a] on unchanged states (90%+).
[[gnu::hot, gnu::always_inline]] inline bool CheckMaskedMatch128Fast(
    const uint8_t* __restrict base, uint32_t table_base, uint32_t cur_a_ea, uint32_t prev_a_ea,
    uint32_t prev_b_ea, uint32_t flag_a_raw) {
  const uint8_t* __restrict cur_p = base + (cur_a_ea & ~0xFu);
  const uint8_t* __restrict pa_p = base + (prev_a_ea & ~0xFu);
  uint64_t cur0, cur1, pa0, pa1;
  std::memcpy(&cur0, cur_p, 8u);
  std::memcpy(&cur1, cur_p + 8u, 8u);
  std::memcpy(&pa0, pa_p, 8u);
  std::memcpy(&pa1, pa_p + 8u, 8u);
  uint64_t d0 = cur0 ^ pa0;
  uint64_t d1 = cur1 ^ pa1;
  if (prev_b_ea != prev_a_ea) {
    const uint8_t* __restrict pb_p = base + (prev_b_ea & ~0xFu);
    uint64_t pb0, pb1;
    std::memcpy(&pb0, pb_p, 8u);
    std::memcpy(&pb1, pb_p + 8u, 8u);
    d0 |= (cur0 ^ pb0);
    d1 |= (cur1 ^ pb1);
  }
  if ((d0 | d1) == 0ull) [[likely]]
    return true;
  const uint32_t mask_idx = __builtin_bswap32(flag_a_raw);
  const uint32_t mask_ea = (table_base + ((mask_idx + 6193u) << 4)) & ~0xFu;
  const uint8_t* __restrict mp = base + mask_ea;
  uint64_t m0, m1;
  std::memcpy(&m0, mp, 8u);
  std::memcpy(&m1, mp + 8u, 8u);
  return ((d0 & m0) | (d1 & m1)) == 0ull;
}

[[gnu::hot, gnu::always_inline]] inline bool CheckMaskedMatch128Bases(
    const uint8_t* __restrict base, uint32_t table_base, const uint32_t cur_bases[3],
    const uint32_t prev_bases[3], uint32_t t, uint32_t idx_a, uint32_t idx_b) {
  const uint32_t prev_base =
      (t < 3u) ? prev_bases[t] : LoadGuestU32(base, table_base + ((24748u + t) << 2));
  const uint32_t cur_base =
      (t < 3u) ? cur_bases[t] : LoadGuestU32(base, table_base + ((24751u + t) << 2));
  const uint32_t prev_a_ea = prev_base + (idx_a << 5);
  const uint32_t prev_b_ea = prev_base + (idx_b << 5);
  const uint32_t cur_a_ea = cur_base + (idx_a << 5);
  const uint32_t flag_a_raw = LoadGuestU32Raw(base, prev_a_ea + 16u);
  return CheckMaskedMatch128Fast(base, table_base, cur_a_ea, prev_a_ea, prev_b_ea, flag_a_raw);
}

[[gnu::hot]] void NativeSub825B3EF0Body(uint8_t* __restrict base, uint32_t table_base,
                                        uint32_t count, uint32_t arr_vec, uint32_t arr_meta,
                                        uint32_t arr_slots) {
  const uint32_t hash_base = table_base + 119104u;
  const uint32_t cnt_base = table_base + 116016u;
  const uint32_t node_start = table_base + 116032u;

  std::memset(base + hash_base, 0, 1024u);

  RenderStateShadowHT& st = AllocRenderStateShadowHT(table_base);
  st.count = count;
  st.guest_ht_valid = true;
  const uint8_t gen = st.gen;
  const uint64_t gen_hi = static_cast<uint64_t>(gen) << 56;
  uint64_t* __restrict sh_slots = st.slots;
  uint16_t* __restrict sh_slot_k = st.slot_k;
  uint32_t first_bucket = 0u;
  uint32_t first_key_raw = 0u;
  uint32_t last_key_raw = 0u;

  const uint32_t cur_bases[3] = {
      LoadGuestU32(base, table_base + (24751u << 2)),
      LoadGuestU32(base, table_base + (24752u << 2)),
      LoadGuestU32(base, table_base + (24753u << 2)),
  };
  const uint32_t prev_bases[3] = {
      LoadGuestU32(base, table_base + (24748u << 2)),
      LoadGuestU32(base, table_base + (24749u << 2)),
      LoadGuestU32(base, table_base + (24750u << 2)),
  };
  uint32_t min_cur[3] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  uint32_t max_cur[3] = {0u, 0u, 0u};
  uint32_t min_prev[3] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
  uint32_t max_prev[3] = {0u, 0u, 0u};
  uint32_t cnt[3] = {0u, 0u, 0u};

  uint32_t node_ea = node_start;
  for (uint32_t i = 0; i < count; ++i) {
    if ((i & 3u) == 0u && i + 8u < count) {
      __builtin_prefetch(base + arr_meta + ((i + 8u) << 3), 0, 1);
      __builtin_prefetch(base + arr_slots + ((i + 8u) << 3), 0, 1);
      __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 1);
    }
    const uint32_t meta_ea = arr_meta + (i << 3);
    const uint32_t slot_ea = arr_slots + (i << 3);
    const uint32_t vec_ea = (arr_vec + (i << 4)) & ~0xFu;

    const uint32_t key_raw = LoadGuestU32Raw(base, meta_ea + 4u);
    const uint32_t bucket = base[meta_ea + 7u];
    const uint8_t t = base[slot_ea + 4u];
    const uint8_t idx_a = base[slot_ea + 5u];
    const uint8_t idx_b = base[slot_ea + 6u];

    if (i == 0u) {
      first_bucket = bucket;
      first_key_raw = key_raw;
    }
    last_key_raw = key_raw;

    // Populate L1D flat shadow hash table (head-insert overwrite semantics for duplicate keys).
    uint32_t h = (key_raw * 0x9E3779B1u) >> 23;
    const uint64_t packed = static_cast<uint64_t>(key_raw) |
                            (static_cast<uint64_t>(t) << 32) |
                            (static_cast<uint64_t>(idx_a) << 40) |
                            (static_cast<uint64_t>(idx_b) << 48) |
                            gen_hi;
    while (true) {
      const uint64_t cur = sh_slots[h];
      if (static_cast<uint32_t>(cur >> 56) != gen || static_cast<uint32_t>(cur) == key_raw) {
        sh_slots[h] = packed;
        sh_slot_k[h] = static_cast<uint16_t>(i);
        break;
      }
      h = (h + 1u) & 511u;
    }

    const uint32_t bucket_ea = hash_base + (bucket << 2);
    const uint32_t prev_head_raw = LoadGuestU32Raw(base, bucket_ea);
    StoreGuestU32Raw(base, node_ea + 0u, key_raw);
    StoreGuestU16(base, node_ea + 4u, static_cast<uint16_t>(t));
    base[node_ea + 6u] = idx_a;
    base[node_ea + 7u] = idx_b;
    StoreGuestU32Raw(base, node_ea + 8u, prev_head_raw);
    StoreGuestU32(base, bucket_ea, node_ea);

    const uint32_t cur_base =
        (t < 3u) ? cur_bases[t] : LoadGuestU32(base, table_base + ((24751u + t) << 2));
    const uint32_t prev_base =
        (t < 3u) ? prev_bases[t] : LoadGuestU32(base, table_base + ((24748u + t) << 2));
    const uint32_t off_a = static_cast<uint32_t>(idx_a) << 5;
    const uint32_t off_b = static_cast<uint32_t>(idx_b) << 5;
    const uint32_t cur_a = cur_base + off_a;
    const uint32_t prev_a = prev_base + off_a;
    const uint32_t cur_b = cur_base + off_b;
    const uint32_t prev_b = prev_base + off_b;

    uint8_t vec_raw[16];
    uint8_t meta_raw[8];
    uint8_t slot_raw[8];
    std::memcpy(vec_raw, base + vec_ea, 16u);
    std::memcpy(meta_raw, base + meta_ea, 8u);
    std::memcpy(slot_raw, base + slot_ea, 8u);

    std::memcpy(base + (cur_a & ~0xFu), vec_raw, 16u);
    std::memcpy(base + cur_a + 16u, meta_raw, 8u);
    std::memcpy(base + cur_a + 24u, slot_raw, 8u);

    std::memcpy(base + prev_a + 20u, meta_raw + 4u, 4u);
    std::memcpy(base + prev_a + 24u, slot_raw, 8u);

    if (off_b != off_a) {
      std::memcpy(base + (cur_b & ~0xFu), vec_raw, 16u);
      std::memcpy(base + cur_b + 16u, meta_raw, 8u);
      std::memcpy(base + cur_b + 24u, slot_raw, 8u);

      std::memcpy(base + prev_b + 20u, meta_raw + 4u, 4u);
      std::memcpy(base + prev_b + 24u, slot_raw, 8u);
    }

    if (t < 3u) [[likely]] {
      TrackRange(min_cur[t], max_cur[t], off_a, 32u);
      TrackRange(min_cur[t], max_cur[t], off_b, 32u);
      TrackRange(min_prev[t], max_prev[t], off_a + 20u, 12u);
      TrackRange(min_prev[t], max_prev[t], off_b + 20u, 12u);
      ++cnt[t];
    } else {
      banjo::hot::Card(base, cur_a & ~0xFu, 32u);
      banjo::hot::Card(base, prev_a + 20u, 12u);
      if (off_b != off_a) {
        banjo::hot::Card(base, cur_b & ~0xFu, 32u);
        banjo::hot::Card(base, prev_b + 20u, 12u);
      }
      const uint32_t c_ea = cnt_base + (static_cast<uint32_t>(t) << 2);
      StoreGuestU32(base, c_ea, LoadGuestU32(base, c_ea) + 1u);
    }

    node_ea += 12u;
  }

  StoreGuestU32(base, cnt_base + 0u, cnt[0]);
  StoreGuestU32(base, cnt_base + 4u, cnt[1]);
  StoreGuestU32(base, cnt_base + 8u, cnt[2]);

  st.sig_cnt0 = __builtin_bswap32(cnt[0]);
  st.sig_cnt1 = __builtin_bswap32(cnt[1]);
  st.sig_first_k = first_key_raw;
  st.sig_last_k = last_key_raw;
  st.first_bucket = first_bucket;
  st.sig_b0_head = (count != 0u) ? LoadGuestU32Raw(base, hash_base + (first_bucket << 2)) : 0u;

  FlushTrackedCards(base, cur_bases, min_cur, max_cur);
  FlushTrackedCards(base, prev_bases, min_prev, max_prev);
  banjo::hot::Card(base, node_start, count * 12u);
  banjo::hot::Card(base, hash_base, 1024u);
  banjo::hot::Card(base, cnt_base, 12u);
}

[[gnu::hot]] void NativeSub825B4148Body(PPCContext& ctx, uint8_t* __restrict base,
                                        uint32_t table_base, uint32_t count, uint32_t arr_vec,
                                        uint32_t arr_meta, uint32_t arr_slots) {
  const uint32_t slot_base = table_base + (24751u << 2);
  const uint32_t dst0 = LoadGuestU32(base, slot_base + 0u);
  const uint32_t dst1 = LoadGuestU32(base, slot_base + 4u);
  const uint32_t dst2 = LoadGuestU32(base, slot_base + 8u);
  const uint32_t dst0_al = dst0 & ~0xFu;
  const uint32_t dst1_al = dst1 & ~0xFu;
  const uint32_t dst2_al = dst2 & ~0xFu;
  uint8_t* const dst_al_tbl[3] = {base + dst0_al, base + dst1_al, base + dst2_al};
  uint8_t* const dst_16_tbl[3] = {base + dst0 + 16u, base + dst1 + 16u, base + dst2 + 16u};
  uint32_t dirty_mask = 0u;
  uint32_t max_off_any = 0u;

  for (uint32_t i = 0; i < count; ++i) {
    if ((i & 3u) == 0u && i + 8u < count) {
      __builtin_prefetch(base + arr_slots + ((i + 8u) << 3), 0, 1);
      __builtin_prefetch(base + arr_meta + ((i + 8u) << 3), 0, 1);
      __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 1);
    }
    const uint32_t slot_ea = arr_slots + (i << 3);
    const uint32_t vec_ea = (arr_vec + (i << 4)) & ~0xFu;
    const uint32_t meta_ea = arr_meta + (i << 3);

    const uint32_t sw = LoadGuestU32Raw(base, slot_ea + 4u);
    const uint32_t t = sw & 0xFFu;
    const uint32_t off_a = ((sw >> 8) & 0xFFu) << 5;
    const uint32_t off_b = ((sw >> 16) & 0xFFu) << 5;

    uint64_t v0, v1;
    std::memcpy(&v0, base + vec_ea, 8u);
    std::memcpy(&v1, base + vec_ea + 8u, 8u);
    const uint32_t val0_raw = LoadGuestU32Raw(base, meta_ea);

    if (t < 3u) [[likely]] {
      uint8_t* const da = dst_al_tbl[t];
      uint8_t* const d16 = dst_16_tbl[t];
      std::memcpy(da + off_a, &v0, 8u);
      std::memcpy(da + off_a + 8u, &v1, 8u);
      std::memcpy(d16 + off_a, &val0_raw, 4u);
      dirty_mask |= (1u << t);
      if (off_a > max_off_any) max_off_any = off_a;
      if (off_b != off_a) {
        std::memcpy(da + off_b, &v0, 8u);
        std::memcpy(da + off_b + 8u, &v1, 8u);
        std::memcpy(d16 + off_b, &val0_raw, 4u);
        if (off_b > max_off_any) max_off_any = off_b;
      }
    } else {
      const uint32_t dst_base = LoadGuestU32(base, slot_base + (t << 2));
      const uint32_t dst_a = dst_base + off_a;
      std::memcpy(base + (dst_a & ~0xFu), &v0, 8u);
      std::memcpy(base + (dst_a & ~0xFu) + 8u, &v1, 8u);
      StoreGuestU32Raw(base, dst_a + 16u, val0_raw);
      banjo::hot::Card(base, dst_a & ~0xFu, 32u);
      if (off_b != off_a) {
        const uint32_t dst_b = dst_base + off_b;
        std::memcpy(base + (dst_b & ~0xFu), &v0, 8u);
        std::memcpy(base + (dst_b & ~0xFu) + 8u, &v1, 8u);
        StoreGuestU32Raw(base, dst_b + 16u, val0_raw);
        banjo::hot::Card(base, dst_b & ~0xFu, 32u);
      }
    }
  }

  const uint32_t desc40 = LoadGuestU32(base, table_base + 40u);
  if (!NativeSub825B4078Deferred(base, table_base, desc40, dst0, dst1, dst2, dirty_mask,
                                 max_off_any)) [[unlikely]] {
    FlushDirtyTableCards(base, dst0, dst1, dst2, dirty_mask, max_off_any);
    dirty_mask = 0u;
    max_off_any = 0u;
    ctx.r3.u64 = table_base;
    ctx.r4.u64 = desc40;
    __imp__sub_825B4078(ctx, base);
  }

  const uint32_t extra_count = LoadGuestU32(base, table_base + 0x1C510u);
  for (uint32_t j = 0; j < extra_count; ++j) {
    const uint32_t d = LoadGuestU32(base, table_base + (j << 2));
    if (!NativeSub825B4078Deferred(base, table_base, d, dst0, dst1, dst2, dirty_mask, max_off_any))
        [[unlikely]] {
      FlushDirtyTableCards(base, dst0, dst1, dst2, dirty_mask, max_off_any);
      dirty_mask = 0u;
      max_off_any = 0u;
      ctx.r3.u64 = table_base;
      ctx.r4.u64 = d;
      __imp__sub_825B4078(ctx, base);
    }
  }

  FlushDirtyTableCards(base, dst0, dst1, dst2, dirty_mask, max_off_any);
}

[[gnu::hot]] void NativeSub825B43C8Body(uint8_t* __restrict base, uint32_t table_base,
                                        uint32_t count, uint32_t arr_slots) {
  const uint32_t out_count_dest = table_base + 0x1C514u;
  const uint32_t cur0 = LoadGuestU32(base, table_base + (24751u << 2));
  const uint32_t cur1 = LoadGuestU32(base, table_base + (24752u << 2));
  const uint32_t cur2 = LoadGuestU32(base, table_base + (24753u << 2));
  const uint32_t prev0 = LoadGuestU32(base, table_base + (24748u << 2));
  const uint32_t prev1 = LoadGuestU32(base, table_base + (24749u << 2));
  const uint32_t prev2 = LoadGuestU32(base, table_base + (24750u << 2));
  const uint32_t cur_tbl[3] = {cur0, cur1, cur2};
  const uint32_t prev_tbl[3] = {prev0, prev1, prev2};
  uint32_t dirty_prev_mask = 0u;
  uint32_t max_prev_off = 0u;

  uint32_t out_count = 0u;
  const uint32_t count16 = count & ~15u;

  for (uint32_t i = 0; i < count16; i += 16u) {
    if (i + 16u < count) {
      __builtin_prefetch(base + arr_slots + ((i + 16u) << 3), 0, 1);
      __builtin_prefetch(base + arr_slots + ((i + 16u) << 3) + 64u, 0, 1);
    }
    uint32_t sws[16];
    uint32_t cur_eas[16];
    uint32_t prev_a_eas[16];
    uint32_t prev_b_eas[16];
    uint32_t force_mask = 0u;
    uint32_t dirty_mask = 0u;

    // Stage 1: decode all 16 slots and prefetch scattered cur/prev lines into L1D.
    for (uint32_t k = 0; k < 16u; ++k) {
      const uint32_t sw = LoadGuestU32Raw(base, arr_slots + ((i + k) << 3) + 4u);
      sws[k] = sw;
      const uint32_t t = sw & 0xFFu;
      const uint32_t off_a = ((sw >> 8) & 0xFFu) << 5;
      const uint32_t off_b = ((sw >> 16) & 0xFFu) << 5;
      uint32_t cur_base, prev_base;
      if (t < 3u) [[likely]] {
        cur_base = cur_tbl[t];
        prev_base = prev_tbl[t];
      } else {
        cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
        prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
      }
      const uint32_t cur_a_ea = cur_base + off_a;
      const uint32_t prev_a_ea = prev_base + off_a;
      const uint32_t prev_b_ea = prev_base + off_b;
      cur_eas[k] = cur_a_ea;
      prev_a_eas[k] = prev_a_ea;
      prev_b_eas[k] = prev_b_ea;
      __builtin_prefetch(base + prev_a_ea, 0, 3);
      __builtin_prefetch(base + cur_a_ea, 0, 3);
    }

    // Stage 2: compare prefetched 128-bit states using pure GPR ldp+eor+orr.
    for (uint32_t k = 0; k < 16u; ++k) {
      const uint32_t cur_a_ea = cur_eas[k];
      const uint32_t prev_a_ea = prev_a_eas[k];
      const uint32_t prev_b_ea = prev_b_eas[k];
      const uint32_t flag_a_raw = LoadGuestU32Raw(base, prev_a_ea + 16u);
      const uint32_t flag_b_raw =
          (prev_b_ea == prev_a_ea) ? flag_a_raw : LoadGuestU32Raw(base, prev_b_ea + 16u);
      if (flag_a_raw == 0u || flag_b_raw == 0u) [[unlikely]] {
        force_mask |= (1u << k);
      } else if (!CheckMaskedMatch128Fast(base, table_base, cur_a_ea, prev_a_ea,
                                          prev_b_ea, flag_a_raw)) {
        dirty_mask |= (1u << k);
      }
    }

    const uint32_t any_mask = force_mask | dirty_mask;
    if (any_mask == 0u) [[likely]]
      continue;

    for (uint32_t g = 0; g < 4u; ++g) {
      const uint32_t shift = g << 2;
      if (((any_mask >> shift) & 0xFu) == 0u)
        continue;
      const uint32_t f4 = (force_mask >> shift) & 0xFu;
      const uint32_t d4 = (dirty_mask >> shift) & 0xFu;
      if (f4 != 0u) {
        for (uint32_t k = 0; k < 4u; ++k) {
          if (f4 & (1u << k)) {
            const uint32_t sw = sws[shift + k];
            EmitDirtyStateScalars(base, table_base, cur0, cur1, cur2, prev0, prev1, prev2,
                                  dirty_prev_mask, max_prev_off, out_count, sw & 0xFFu,
                                  (sw >> 8) & 0xFFu);
          }
        }
      }
      if (d4 != 0u) {
        for (uint32_t k = 0; k < 4u; ++k) {
          if (d4 & (1u << k)) {
            const uint32_t sw = sws[shift + k];
            EmitDirtyStateScalars(base, table_base, cur0, cur1, cur2, prev0, prev1, prev2,
                                  dirty_prev_mask, max_prev_off, out_count, sw & 0xFFu,
                                  (sw >> 8) & 0xFFu);
          }
        }
      }
    }
  }

  if (count > count16) {
    uint32_t dirty_tail = 0u;
    uint32_t sw_tail[16];
    for (uint32_t idx = count; idx-- > count16;) {
      const uint32_t k = idx - count16;
      const uint32_t sw = LoadGuestU32Raw(base, arr_slots + (idx << 3) + 4u);
      sw_tail[k] = sw;
      const uint32_t t = sw & 0xFFu;
      const uint32_t idx_a = (sw >> 8) & 0xFFu;
      const uint32_t idx_b = (sw >> 16) & 0xFFu;
      const uint32_t off_a = idx_a << 5;
      const uint32_t off_b = idx_b << 5;
      uint32_t cur_base, prev_base;
      if (t < 3u) [[likely]] {
        cur_base = (t == 0u) ? cur0 : ((t == 1u) ? cur1 : cur2);
        prev_base = (t == 0u) ? prev0 : ((t == 1u) ? prev1 : prev2);
      } else {
        cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
        prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
      }
      const uint32_t prev_a_ea = prev_base + off_a;
      const uint32_t prev_b_ea = prev_base + off_b;
      const uint32_t flag_a_raw = LoadGuestU32Raw(base, prev_a_ea + 16u);
      const uint32_t flag_b_raw =
          (off_b == off_a) ? flag_a_raw : LoadGuestU32Raw(base, prev_b_ea + 16u);
      if (flag_a_raw == 0u || flag_b_raw == 0u) [[unlikely]] {
        EmitDirtyStateScalars(base, table_base, cur0, cur1, cur2, prev0, prev1, prev2,
                              dirty_prev_mask, max_prev_off, out_count, t, idx_a);
      } else if (!CheckMaskedMatch128Fast(base, table_base, cur_base + off_a, prev_a_ea,
                                          prev_b_ea, flag_a_raw)) {
        dirty_tail |= (1u << k);
      }
    }

    if (dirty_tail != 0u) {
      const uint32_t rem = count - count16;
      for (uint32_t k = 0; k < rem; ++k) {
        if (dirty_tail & (1u << k)) {
          const uint32_t sw = sw_tail[k];
          EmitDirtyStateScalars(base, table_base, cur0, cur1, cur2, prev0, prev1, prev2,
                                dirty_prev_mask, max_prev_off, out_count, sw & 0xFFu,
                                (sw >> 8) & 0xFFu);
        }
      }
    }
  }

  StoreGuestU32(base, out_count_dest, out_count);
  FlushDirtyTableCards(base, prev0, prev1, prev2, dirty_prev_mask, max_prev_off);
  if (out_count != 0u) {
    const uint32_t out_start = (table_base + (3104u << 5)) & ~0xFu;
    const uint32_t out_end = table_base + ((3104u + out_count) << 5);
    banjo::hot::Card(base, out_start, out_end - out_start);
  }
  banjo::hot::Card(base, out_count_dest, 4u);
}

[[gnu::hot]] bool NativeSub825B48F8Body(uint8_t* __restrict base, uint32_t table_base,
                                        uint32_t mask) {
  if (!PlainGuestRange(table_base, 0x1D540u)) [[unlikely]]
    return false;
  for (uint32_t t = 0; t < 3u; ++t) {
    if ((mask & (1u << t)) == 0u)
      continue;
    const uint32_t cap = LoadGuestU32(base, table_base + 116004u + (t << 2));
    if (cap == 0u)
      continue;
    const uint32_t prev_base = LoadGuestU32(base, table_base + 98992u + (t << 2));
    if (cap > 0x00100000u || !PlainGuestRange(prev_base, cap << 5)) [[unlikely]]
      return false;
    uint8_t* __restrict p = base + prev_base + 16u;
    for (uint32_t k = 0; k < cap; ++k, p += 32u) {
      std::memset(p, 0, 4u);
    }
    banjo::hot::Card(base, prev_base, cap << 5);
  }
  return true;
}

[[gnu::hot]] void NativeSub825B3EF0Full(PPCContext& ctx, uint8_t* __restrict base,
                                        uint32_t table_base, uint32_t desc) {
  if (!PlainGuestRange(table_base, 0x1D540u) || !PlainGuestRange(desc, 20u)) [[unlikely]] {
    InvalidateRenderStateShadowHT(table_base);
    ctx.r3.u64 = table_base;
    ctx.r4.u64 = desc;
    __imp__sub_825B3EF0(ctx, base);
    return;
  }
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count > 256u) [[unlikely]] {
    InvalidateRenderStateShadowHT(table_base);
    ctx.r3.u64 = table_base;
    ctx.r4.u64 = desc;
    __imp__sub_825B3EF0(ctx, base);
    return;
  }
  if (count != 0u) {
    const uint32_t arr_vec = LoadGuestU32(base, desc + 8u);
    const uint32_t arr_meta = LoadGuestU32(base, desc + 12u);
    const uint32_t arr_slots = LoadGuestU32(base, desc + 16u);
    if (!PlainGuestRange(arr_vec & ~0xFu, (count << 4) + 16u) ||
        !PlainGuestRange(arr_meta, count << 3) ||
        !PlainGuestRange(arr_slots, count << 3)) [[unlikely]] {
      InvalidateRenderStateShadowHT(table_base);
      ctx.r3.u64 = table_base;
      ctx.r4.u64 = desc;
      __imp__sub_825B3EF0(ctx, base);
      return;
    }
    NativeSub825B3EF0Body(base, table_base, count, arr_vec, arr_meta, arr_slots);
  } else {
    const uint32_t hash_base = table_base + 119104u;
    const uint32_t cnt_base = table_base + 116016u;
    std::memset(base + hash_base, 0, 1024u);
    std::memset(base + cnt_base, 0, 12u);
    RenderStateShadowHT& st = AllocRenderStateShadowHT(table_base);
    st.count = 0u;
    st.sig_cnt0 = 0u;
    st.sig_cnt1 = 0u;
    st.sig_first_k = 0u;
    st.sig_last_k = 0u;
    st.sig_b0_head = 0u;
    st.first_bucket = 0u;
    banjo::hot::Card(base, hash_base, 1024u);
    banjo::hot::Card(base, cnt_base, 12u);
  }
}

[[gnu::hot]] void NativeSub825B4148Full(PPCContext& ctx, uint8_t* __restrict base,
                                        uint32_t table_base) {
  if (!PlainGuestRange(table_base, 0x1D540u)) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B4148(ctx, base);
    return;
  }
  const uint32_t desc = LoadGuestU32(base, table_base + 36u);
  if (!PlainGuestRange(desc, 20u)) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B4148(ctx, base);
    return;
  }
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count > 0x01000000u) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B4148(ctx, base);
    return;
  }
  uint32_t arr_vec = 0u, arr_meta = 0u, arr_slots = 0u;
  if (count != 0u) {
    arr_vec = LoadGuestU32(base, desc + 8u);
    arr_meta = LoadGuestU32(base, desc + 12u);
    arr_slots = LoadGuestU32(base, desc + 16u);
    if (!PlainGuestRange(arr_vec & ~0xFu, (count << 4) + 16u) ||
        !PlainGuestRange(arr_meta, count << 3) ||
        !PlainGuestRange(arr_slots, count << 3)) [[unlikely]] {
      ctx.r3.u64 = table_base;
      __imp__sub_825B4148(ctx, base);
      return;
    }
  }
  NativeSub825B4148Body(ctx, base, table_base, count, arr_vec, arr_meta, arr_slots);
}

[[gnu::hot]] void NativeSub825B43C8Full(PPCContext& ctx, uint8_t* __restrict base,
                                        uint32_t table_base) {
  if (!PlainGuestRange(table_base, 0x1D540u)) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B43C8(ctx, base);
    return;
  }
  const uint32_t desc = LoadGuestU32(base, table_base + 36u);
  if (!PlainGuestRange(desc, 20u)) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B43C8(ctx, base);
    return;
  }
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  const uint32_t arr_slots = LoadGuestU32(base, desc + 16u);
  if (count > 0x01000000u || (count != 0u && !PlainGuestRange(arr_slots, count << 3))) [[unlikely]] {
    ctx.r3.u64 = table_base;
    __imp__sub_825B43C8(ctx, base);
    return;
  }
  NativeSub825B43C8Body(base, table_base, count, arr_slots);
}

[[gnu::hot]] bool NativeSub825B4BF8Body(PPCContext& ctx, uint8_t* __restrict base,
                                        uint32_t table_base) {
  if (!PlainGuestRange(table_base, 0x1D540u)) [[unlikely]]
    return false;

  const uint32_t old_a = LoadGuestU32Raw(base, table_base + 115992u);
  const uint32_t new_a_raw = LoadGuestU32Raw(base, table_base + 115928u);
  const uint32_t old_b = LoadGuestU32Raw(base, table_base + 115996u);
  const uint32_t new_b_raw = LoadGuestU32Raw(base, table_base + 115932u);
  const uint32_t extra_ptr_raw = LoadGuestU32Raw(base, table_base + 115920u);
  const uint32_t new_a = __builtin_bswap32(new_a_raw);
  const uint32_t new_b = __builtin_bswap32(new_b_raw);
  const uint32_t extra_ptr = __builtin_bswap32(extra_ptr_raw);

  const uint8_t changed_a = (old_a != new_a_raw) ? 1u : 0u;
  const uint8_t changed_b = (old_b != new_b_raw) ? 1u : 0u;

  if (changed_a && !PlainGuestRange(new_a, 544u)) [[unlikely]]
    return false;
  if (changed_b && !PlainGuestRange(new_b & ~0xFu, 16u)) [[unlikely]]
    return false;
  if (!PlainGuestRange(extra_ptr, 40u)) [[unlikely]]
    return false;
  const uint32_t extra_cnt = LoadGuestU32(base, extra_ptr + 0u);
  if (extra_cnt > 9u) [[unlikely]]
    return false;

  uint32_t desc36_raw = 0u;
  if (changed_a) {
    const uint32_t r11_a = LoadGuestU32(base, new_a + 516u);
    if (!PlainGuestRange(r11_a & ~0xFu, 16u)) [[unlikely]]
      return false;
    desc36_raw = LoadGuestU32Raw(base, r11_a & ~3u);
  }

  StoreGuestU32Raw(base, table_base + 115992u, new_a_raw);
  StoreGuestU32Raw(base, table_base + 115996u, new_b_raw);
  StoreGuestU32Raw(base, table_base + 115824u, extra_ptr_raw);
  base[table_base + 116000u] = changed_a;
  base[table_base + 116001u] = changed_b;

  if (changed_a) {
    std::memmove(base + table_base + 65808u, base + new_a, 544u);
    StoreGuestU32Raw(base, table_base + 36u, desc36_raw);
    banjo::hot::Card(base, table_base + 65808u, 544u);
  }
  if (changed_b) {
    const uint32_t desc40_raw = LoadGuestU32Raw(base, new_b & ~3u);
    StoreGuestU32Raw(base, table_base + 40u, desc40_raw);
  }

  StoreGuestU32(base, table_base + 115984u, extra_cnt);
  if (extra_cnt != 0u) {
    std::memcpy(base + table_base, base + extra_ptr + 4u, extra_cnt << 2);
  }
  if (extra_cnt < 9u) {
    const uint32_t rem = 9u - extra_cnt;
    std::memset(base + table_base + 99016u + (extra_cnt << 2), 0, rem << 2);
    std::memset(base + table_base + 99052u + (extra_cnt << 2), 0, rem << 2);
    banjo::hot::Card(base, table_base + 99016u, 72u);
  }

  banjo::hot::Card(base, table_base, 44u);
  banjo::hot::Card(base, table_base + 115824u, 180u);

  if (changed_a) {
    NativeSub825B3EF0Full(ctx, base, table_base, LoadGuestU32(base, table_base + 36u));
  }
  return true;
}

[[gnu::hot]] bool NativeSub825B4960Body(uint8_t* __restrict base, uint32_t table_base,
                                        uint32_t alloc) {
  if (!PlainGuestRange(table_base, 0x1D540u) || !PlainGuestRange(alloc, 20u)) [[unlikely]]
    return false;

  const uint32_t out_count = LoadGuestU32(base, table_base + 115988u);
  if (out_count > 1024u) [[unlikely]]
    return false;

  const uint32_t prev_item_raw = LoadGuestU32Raw(base, table_base + 115976u);
  const uint32_t cur_item_raw = LoadGuestU32Raw(base, table_base + 115968u);
  const uint32_t cur_item = __builtin_bswap32(cur_item_raw);
  const uint32_t alloc_cur = LoadGuestU32(base, alloc + 12u);
  const uint32_t alloc_end = LoadGuestU32(base, alloc + 16u);

  const uint32_t sz16 = out_count << 4;
  const uint32_t sz8 = out_count << 3;
  const uint32_t b0 = (sz16 + 63u) & ~0xFu;
  const uint32_t b1 = (b0 + sz8 + 15u) & ~0xFu;
  const uint32_t total_sz = (b1 + sz8 + 15u) & ~0xFu;
  const uint32_t buf = (alloc_cur + 15u) & ~0xFu;
  const uint32_t new_cur = buf + total_sz;

  const bool overflow = (new_cur >= alloc_end);
  const uint32_t cur_err = overflow ? 0x82076564u : LoadGuestU32(base, table_base + 116028u);

  if (cur_err == 0u) {
    if (!PlainGuestRange(buf, total_sz) || !PlainGuestRange(cur_item, 32u)) [[unlikely]]
      return false;
  }

  StoreGuestU32Raw(base, table_base + 115972u, prev_item_raw);
  StoreGuestU32Raw(base, table_base + 115976u, cur_item_raw);
  StoreGuestU32(base, alloc + 12u, new_cur);
  banjo::hot::Card(base, alloc + 12u, 4u);

  if (overflow) [[unlikely]] {
    StoreGuestU32(base, table_base + 116028u, 0x82076564u);
    banjo::hot::Card(base, table_base + 115972u, 60u);
    return true;
  }
  if (cur_err != 0u) [[unlikely]] {
    banjo::hot::Card(base, table_base + 115972u, 12u);
    return true;
  }

  const uint32_t p_vec = (buf + 51u) & ~0xFu;
  const uint32_t p_meta = (p_vec + sz16 + 15u) & ~0xFu;
  const uint32_t p_slot = (p_meta + sz8 + 15u) & ~0xFu;

  StoreGuestU32(base, buf + 0u, out_count);
  StoreGuestU32(base, buf + 4u, out_count);
  StoreGuestU32(base, buf + 8u, p_vec);
  StoreGuestU32(base, buf + 12u, p_meta);
  StoreGuestU32(base, buf + 16u, p_slot);
  StoreGuestU32Raw(base, buf + 20u, 0u);
  StoreGuestU32Raw(base, buf + 24u, 0u);
  base[buf + 28u] = 0u;
  StoreGuestU32Raw(base, buf + 32u, 0u);

  if (out_count != 0u) {
    constexpr uint32_t kType5Raw = 0x05000000u;  // big-endian 5
    uint32_t src = table_base + 99328u;
    uint32_t dst_v = p_vec;
    uint32_t dst_m = p_meta;
    uint32_t dst_s = p_slot;
    for (uint32_t k = 0; k < out_count; ++k, src += 32u, dst_v += 16u, dst_m += 8u, dst_s += 8u) {
      std::memcpy(base + dst_v, base + src, 16u);
      const uint32_t m0_raw = LoadGuestU32Raw(base, src + 16u);
      if (m0_raw == kType5Raw) [[unlikely]] {
        const uint64_t v64_raw = LoadGuestU64Raw(base, src);
        if (v64_raw != 0ull && (base[src] & 0x80u) == 0u) {
          const uint32_t c = LoadGuestU32(base, 0x836E6248u);
          StoreGuestU64Raw(base, 0x836C6248u + (c << 3), v64_raw);
          StoreGuestU32(base, 0x836B6248u + (c << 2), dst_v);
          StoreGuestU32(base, 0x836E6248u, c + 1u);
          banjo::hot::Card(base, 0x836C6248u + (c << 3), 8u);
          banjo::hot::Card(base, 0x836B6248u + (c << 2), 4u);
          banjo::hot::Card(base, 0x836E6248u, 4u);
        }
      }
      std::memcpy(base + dst_m, base + src + 16u, 8u);
      std::memcpy(base + dst_s, base + src + 24u, 8u);
    }
  }

  const uint32_t extra_cnt = LoadGuestU32(base, table_base + 115984u);
  for (uint32_t j = 0; j < extra_cnt; ++j) {
    const uint32_t d = LoadGuestU32(base, table_base + (j << 2));
    if (LoadGuestU32Raw(base, d + 20u) != 0u) {
      std::memcpy(base + buf + 20u, base + d + 20u, 12u);
    }
  }

  std::memcpy(base + table_base + 115936u, base + table_base + 115904u, 32u);
  StoreGuestU32(base, table_base + 115956u, buf);
  std::memmove(base + cur_item, base + table_base + 115936u, 32u);

  banjo::hot::Card(base, buf, total_sz);
  banjo::hot::Card(base, cur_item, 32u);
  banjo::hot::Card(base, table_base + 115936u, 52u);
  return true;
}

// ---------------------------------------------------------------------------
// Exact Touched-Slot Delta Engine for NativeSub825B4D98Body:
//   - On changed_a == 1: skips building the dead 1 KB guest linked-list hash
//     table (materialized lazily only on [[unlikely]] fallback) and skips
//     4148's redundant Step A default scatter copy (3EF0 just wrote cur!).
//   - On changed_a == 0: restores ONLY the ~5-12 slots touched by item N-1
//     instead of blindly copying all 60-100 desc36 defaults, and diffs ONLY
//     (prev_touched | cur_touched) in strict ascending k order instead of
//     scanning all 60-100 slots of cur vs prev!
//   100% bit-exact: verifies zero slot aliasing, count <= 256, all t < 3, and
//   non-zero prev flags after 48F8+43C8; falls back seamlessly on any edge case.
// ---------------------------------------------------------------------------
struct Desc36MetaEntry {
  uint32_t desc = 0u;
  uint32_t count = 0u;
  uint32_t arr_vec = 0u;
  uint32_t arr_meta = 0u;
  uint32_t arr_slots = 0u;
  uint32_t key0 = 0u, key_last = 0u;
  uint32_t slot0 = 0u, slot_last = 0u;
  uint32_t cnt[3] = {};
  bool no_alias = false;
  RenderStateShadowHT st;
  alignas(64) uint8_t slot_t[256];
  alignas(64) uint16_t slot_off_a[256];
  alignas(64) uint16_t slot_off_b[256];
};

struct Desc36MetaCache {
  static constexpr uint32_t kSize = 32u;
  Desc36MetaEntry entries[kSize];
};

thread_local Desc36MetaCache g_desc36_meta_cache;

struct DeltaDescCache {
  bool valid = false;
  bool can_fast_diff = false;
  bool guest_ht_materialized = false;
  uint32_t count = 0u;
  uint32_t arr_vec = 0u;
  uint32_t arr_meta = 0u;
  uint32_t arr_slots = 0u;
  uint32_t dst0 = 0u, dst1 = 0u, dst2 = 0u;
  uint32_t prev0 = 0u, prev1 = 0u, prev2 = 0u;
  const RenderStateShadowHT* st = nullptr;
  const uint8_t* slot_t = nullptr;
  const uint16_t* slot_off_a = nullptr;
  const uint16_t* slot_off_b = nullptr;
  uint64_t prev_bits[4] = {};
  uint16_t prev_list[256];
  uint32_t prev_cnt = 0u;
};

[[gnu::cold]] void MaterializeGuestHashTable(uint8_t* __restrict base, uint32_t table_base,
                                             uint32_t count, uint32_t arr_meta,
                                             uint32_t arr_slots) {
  const uint32_t hash_base = table_base + 119104u;
  const uint32_t node_start = table_base + 116032u;
  std::memset(base + hash_base, 0, 1024u);
  uint32_t node_ea = node_start;
  for (uint32_t i = 0u; i < count; ++i) {
    const uint32_t meta_ea = arr_meta + (i << 3);
    const uint32_t slot_ea = arr_slots + (i << 3);
    const uint32_t key_raw = LoadGuestU32Raw(base, meta_ea + 4u);
    const uint32_t bucket = base[meta_ea + 7u];
    const uint8_t t = base[slot_ea + 4u];
    const uint8_t idx_a = base[slot_ea + 5u];
    const uint8_t idx_b = base[slot_ea + 6u];
    const uint32_t bucket_ea = hash_base + (bucket << 2);
    const uint32_t prev_head_raw = LoadGuestU32Raw(base, bucket_ea);
    StoreGuestU32Raw(base, node_ea + 0u, key_raw);
    StoreGuestU16(base, node_ea + 4u, static_cast<uint16_t>(t));
    base[node_ea + 6u] = idx_a;
    base[node_ea + 7u] = idx_b;
    StoreGuestU32Raw(base, node_ea + 8u, prev_head_raw);
    StoreGuestU32(base, bucket_ea, node_ea);
    node_ea += 12u;
  }
  banjo::hot::Card(base, node_start, count * 12u);
  banjo::hot::Card(base, hash_base, 1024u);
}

[[gnu::hot]] bool NativeSub825B3EF0FastFor4D98(uint8_t* __restrict base, uint32_t table_base,
                                               uint32_t desc, DeltaDescCache& cache) {
  cache.valid = false;
  cache.can_fast_diff = false;
  cache.guest_ht_materialized = false;
  cache.prev_cnt = 0u;
  cache.prev_bits[0] = cache.prev_bits[1] = cache.prev_bits[2] = cache.prev_bits[3] = 0ull;

  if (!PlainGuestRange(desc, 20u)) [[unlikely]]
    return false;
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count > 256u) [[unlikely]]
    return false;

  const uint32_t cnt_base = table_base + 116016u;
  if (count == 0u) {
    std::memset(base + cnt_base, 0, 12u);
    RenderStateShadowHT& st = AllocRenderStateShadowHT(table_base);
    st.count = 0u;
    st.guest_ht_valid = false;
    cache.count = 0u;
    cache.arr_vec = cache.arr_meta = cache.arr_slots = 0u;
    cache.st = &st;
    cache.valid = true;
    cache.can_fast_diff = true;
    banjo::hot::Card(base, cnt_base, 12u);
    return true;
  }

  const uint32_t arr_vec = LoadGuestU32(base, desc + 8u);
  const uint32_t arr_meta = LoadGuestU32(base, desc + 12u);
  const uint32_t arr_slots = LoadGuestU32(base, desc + 16u);
  if (!PlainGuestRange(arr_vec & ~0xFu, (count << 4) + 16u) ||
      !PlainGuestRange(arr_meta, count << 3) ||
      !PlainGuestRange(arr_slots, count << 3)) [[unlikely]] {
    return false;
  }

  const uint32_t dst0 = LoadGuestU32(base, table_base + (24751u << 2));
  const uint32_t dst1 = LoadGuestU32(base, table_base + (24752u << 2));
  const uint32_t dst2 = LoadGuestU32(base, table_base + (24753u << 2));
  const uint32_t prev0 = LoadGuestU32(base, table_base + (24748u << 2));
  const uint32_t prev1 = LoadGuestU32(base, table_base + (24749u << 2));
  const uint32_t prev2 = LoadGuestU32(base, table_base + (24750u << 2));
  const uint32_t cur_bases[3] = {dst0, dst1, dst2};
  const uint32_t prev_bases[3] = {prev0, prev1, prev2};

  const uint32_t key0 = LoadGuestU32Raw(base, arr_meta + 4u);
  const uint32_t key_last = LoadGuestU32Raw(base, arr_meta + ((count - 1u) << 3) + 4u);
  const uint32_t slot0 = LoadGuestU32Raw(base, arr_slots + 4u);
  const uint32_t slot_last = LoadGuestU32Raw(base, arr_slots + ((count - 1u) << 3) + 4u);

  const uint32_t cidx = ((desc >> 4) ^ (desc >> 9)) & (Desc36MetaCache::kSize - 1u);
  Desc36MetaEntry& entry = g_desc36_meta_cache.entries[cidx];
  const bool cache_hit =
      (entry.desc == desc && entry.count == count && entry.arr_vec == arr_vec &&
       entry.arr_meta == arr_meta && entry.arr_slots == arr_slots && entry.key0 == key0 &&
       entry.key_last == key_last && entry.slot0 == slot0 && entry.slot_last == slot_last);

  if (cache_hit) [[likely]] {
    const uint32_t* __restrict c_cnt = entry.cnt;
    if (entry.no_alias) [[likely]] {
      StoreGuestU32(base, cnt_base + 0u, c_cnt[0]);
      StoreGuestU32(base, cnt_base + 4u, c_cnt[1]);
      StoreGuestU32(base, cnt_base + 8u, c_cnt[2]);
      banjo::hot::Card(base, cnt_base, 12u);
    } else {
      std::memset(base + cnt_base, 0, 12u);
    }
    const uint8_t* __restrict st_t = entry.slot_t;
    const uint16_t* __restrict st_oa = entry.slot_off_a;
    const uint16_t* __restrict st_ob = entry.slot_off_b;
    for (uint32_t i = 0u; i < count; ++i) {
      if ((i & 3u) == 0u && i + 8u < count) {
        __builtin_prefetch(base + arr_meta + ((i + 8u) << 3), 0, 3);
        __builtin_prefetch(base + arr_slots + ((i + 8u) << 3), 0, 3);
        __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 3);
      }
      const uint32_t t = st_t[i];
      const uint32_t off_a = st_oa[i];
      const uint32_t off_b = st_ob[i];
      uint32_t cur_base, prev_base;
      if (t < 3u) [[likely]] {
        cur_base = cur_bases[t];
        prev_base = prev_bases[t];
      } else {
        cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
        prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
      }
      if (!entry.no_alias) [[unlikely]] {
        const uint32_t c_ea = cnt_base + (t << 2);
        StoreGuestU32(base, c_ea, LoadGuestU32(base, c_ea) + 1u);
      }
      const uint32_t meta_ea = arr_meta + (i << 3);
      const uint32_t slot_ea = arr_slots + (i << 3);
      const uint32_t vec_ea = (arr_vec + (i << 4)) & ~0xFu;
      uint64_t v0, v1, meta64, slot64;
      std::memcpy(&v0, base + vec_ea, 8u);
      std::memcpy(&v1, base + vec_ea + 8u, 8u);
      std::memcpy(&meta64, base + meta_ea, 8u);
      std::memcpy(&slot64, base + slot_ea, 8u);
      const uint32_t cur_a = cur_base + off_a;
      const uint32_t prev_a = prev_base + off_a;
      std::memcpy(base + (cur_a & ~0xFu), &v0, 8u);
      std::memcpy(base + (cur_a & ~0xFu) + 8u, &v1, 8u);
      std::memcpy(base + cur_a + 16u, &meta64, 8u);
      std::memcpy(base + cur_a + 24u, &slot64, 8u);
      const uint32_t meta_hi = static_cast<uint32_t>(meta64 >> 32);
      std::memcpy(base + prev_a + 20u, &meta_hi, 4u);
      std::memcpy(base + prev_a + 24u, &slot64, 8u);
      if (off_b != off_a) {
        const uint32_t cur_b = cur_base + off_b;
        const uint32_t prev_b = prev_base + off_b;
        std::memcpy(base + (cur_b & ~0xFu), &v0, 8u);
        std::memcpy(base + (cur_b & ~0xFu) + 8u, &v1, 8u);
        std::memcpy(base + cur_b + 16u, &meta64, 8u);
        std::memcpy(base + cur_b + 24u, &slot64, 8u);
        std::memcpy(base + prev_b + 20u, &meta_hi, 4u);
        std::memcpy(base + prev_b + 24u, &slot64, 8u);
      }
    }
    if (!entry.no_alias) [[unlikely]] {
      banjo::hot::Card(base, cnt_base, 12u);
    }
    cache.count = count;
    cache.arr_vec = arr_vec;
    cache.arr_meta = arr_meta;
    cache.arr_slots = arr_slots;
    cache.dst0 = dst0;
    cache.dst1 = dst1;
    cache.dst2 = dst2;
    cache.prev0 = prev0;
    cache.prev1 = prev1;
    cache.prev2 = prev2;
    cache.st = &entry.st;
    cache.slot_t = entry.slot_t;
    cache.slot_off_a = entry.slot_off_a;
    cache.slot_off_b = entry.slot_off_b;
    cache.valid = entry.no_alias;
    return true;
  }

  RenderStateShadowHT& st = entry.st;
  st.table_base = table_base;
  st.count = count;
  st.guest_ht_valid = false;
  uint8_t gen = static_cast<uint8_t>(st.gen + 1u);
  if (gen == 0u) [[unlikely]] {
    std::memset(st.slots, 0, sizeof(st.slots));
    gen = 1u;
  }
  st.gen = gen;
  const uint64_t gen_hi = static_cast<uint64_t>(gen) << 56;
  uint64_t* __restrict sh_slots = st.slots;
  uint16_t* __restrict sh_slot_k = st.slot_k;

  uint64_t used_slots[3][4] = {};
  bool no_alias = true;
  uint32_t cnt[3] = {0u, 0u, 0u};

  for (uint32_t i = 0u; i < count; ++i) {
    if ((i & 3u) == 0u && i + 8u < count) {
      __builtin_prefetch(base + arr_meta + ((i + 8u) << 3), 0, 3);
      __builtin_prefetch(base + arr_slots + ((i + 8u) << 3), 0, 3);
      __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 3);
    }
    const uint32_t meta_ea = arr_meta + (i << 3);
    const uint32_t slot_ea = arr_slots + (i << 3);
    const uint32_t vec_ea = (arr_vec + (i << 4)) & ~0xFu;

    const uint32_t key_raw = LoadGuestU32Raw(base, meta_ea + 4u);
    const uint8_t t = base[slot_ea + 4u];
    const uint8_t idx_a = base[slot_ea + 5u];
    const uint8_t idx_b = base[slot_ea + 6u];

    uint32_t h = (key_raw * 0x9E3779B1u) >> 23;
    const uint64_t packed = static_cast<uint64_t>(key_raw) |
                            (static_cast<uint64_t>(t) << 32) |
                            (static_cast<uint64_t>(idx_a) << 40) |
                            (static_cast<uint64_t>(idx_b) << 48) |
                            gen_hi;
    while (true) {
      const uint64_t cur = sh_slots[h];
      if (static_cast<uint32_t>(cur >> 56) != gen || static_cast<uint32_t>(cur) == key_raw) {
        sh_slots[h] = packed;
        sh_slot_k[h] = static_cast<uint16_t>(i);
        break;
      }
      h = (h + 1u) & 511u;
    }

    const uint32_t off_a = static_cast<uint32_t>(idx_a) << 5;
    const uint32_t off_b = static_cast<uint32_t>(idx_b) << 5;
    entry.slot_t[i] = t;
    entry.slot_off_a[i] = static_cast<uint16_t>(off_a);
    entry.slot_off_b[i] = static_cast<uint16_t>(off_b);

    uint32_t cur_base, prev_base;
    if (t < 3u) [[likely]] {
      cur_base = cur_bases[t];
      prev_base = prev_bases[t];
      const uint64_t bit_a = 1ull << (idx_a & 63u);
      if (used_slots[t][idx_a >> 6] & bit_a)
        no_alias = false;
      used_slots[t][idx_a >> 6] |= bit_a;
      if (idx_b != idx_a) {
        const uint64_t bit_b = 1ull << (idx_b & 63u);
        if (used_slots[t][idx_b >> 6] & bit_b)
          no_alias = false;
        used_slots[t][idx_b >> 6] |= bit_b;
      }
      ++cnt[t];
    } else {
      no_alias = false;
      cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
      prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
      const uint32_t c_ea = cnt_base + (static_cast<uint32_t>(t) << 2);
      StoreGuestU32(base, c_ea, LoadGuestU32(base, c_ea) + 1u);
    }

    const uint32_t cur_a = cur_base + off_a;
    const uint32_t prev_a = prev_base + off_a;
    uint64_t v0, v1, meta64, slot64;
    std::memcpy(&v0, base + vec_ea, 8u);
    std::memcpy(&v1, base + vec_ea + 8u, 8u);
    std::memcpy(&meta64, base + meta_ea, 8u);
    std::memcpy(&slot64, base + slot_ea, 8u);

    std::memcpy(base + (cur_a & ~0xFu), &v0, 8u);
    std::memcpy(base + (cur_a & ~0xFu) + 8u, &v1, 8u);
    std::memcpy(base + cur_a + 16u, &meta64, 8u);
    std::memcpy(base + cur_a + 24u, &slot64, 8u);
    const uint32_t meta_hi = static_cast<uint32_t>(meta64 >> 32);
    std::memcpy(base + prev_a + 20u, &meta_hi, 4u);
    std::memcpy(base + prev_a + 24u, &slot64, 8u);

    if (off_b != off_a) {
      const uint32_t cur_b = cur_base + off_b;
      const uint32_t prev_b = prev_base + off_b;
      std::memcpy(base + (cur_b & ~0xFu), &v0, 8u);
      std::memcpy(base + (cur_b & ~0xFu) + 8u, &v1, 8u);
      std::memcpy(base + cur_b + 16u, &meta64, 8u);
      std::memcpy(base + cur_b + 24u, &slot64, 8u);
      std::memcpy(base + prev_b + 20u, &meta_hi, 4u);
      std::memcpy(base + prev_b + 24u, &slot64, 8u);
    }
  }

  StoreGuestU32(base, cnt_base + 0u, cnt[0]);
  StoreGuestU32(base, cnt_base + 4u, cnt[1]);
  StoreGuestU32(base, cnt_base + 8u, cnt[2]);
  banjo::hot::Card(base, cnt_base, 12u);

  entry.desc = desc;
  entry.count = count;
  entry.arr_vec = arr_vec;
  entry.arr_meta = arr_meta;
  entry.arr_slots = arr_slots;
  entry.key0 = key0;
  entry.key_last = key_last;
  entry.slot0 = slot0;
  entry.slot_last = slot_last;
  entry.cnt[0] = cnt[0];
  entry.cnt[1] = cnt[1];
  entry.cnt[2] = cnt[2];
  entry.no_alias = no_alias;

  cache.count = count;
  cache.arr_vec = arr_vec;
  cache.arr_meta = arr_meta;
  cache.arr_slots = arr_slots;
  cache.dst0 = dst0;
  cache.dst1 = dst1;
  cache.dst2 = dst2;
  cache.prev0 = prev0;
  cache.prev1 = prev1;
  cache.prev2 = prev2;
  cache.st = &entry.st;
  cache.slot_t = entry.slot_t;
  cache.slot_off_a = entry.slot_off_a;
  cache.slot_off_b = entry.slot_off_b;
  cache.valid = no_alias;
  return true;
}

[[gnu::hot, gnu::always_inline]] inline bool NativeSub825B4078Tracked(
    uint8_t* __restrict base, uint32_t table_base, uint32_t desc, const RenderStateShadowHT* st,
    uint8_t* const dst_al_tbl[3], uint8_t* const dst_16_tbl[3], uint64_t cur_bits[4],
    uint16_t cur_list[256], uint32_t& cur_cnt, bool& any_zero_val0) {
  if (!PlainGuestRange(desc, 16u)) [[unlikely]]
    return false;
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count == 0u || st->count == 0u)
    return true;
  const uint32_t arr_vec = LoadGuestU32(base, desc + 8u);
  const uint32_t arr_meta = LoadGuestU32(base, desc + 12u);
  if (count > 0x01000000u ||
      !PlainGuestRange(arr_vec & ~0xFu, (count << 4) + 16u) ||
      !PlainGuestRange(arr_meta, count << 3)) [[unlikely]] {
    return false;
  }

  const uint64_t* __restrict slots = st->slots;
  const uint16_t* __restrict slot_k = st->slot_k;
  const uint32_t gen = st->gen;
  const uint8_t* __restrict meta_ptr = base + arr_meta;
  const uint32_t slot_base = table_base + (24751u << 2);

  auto apply_hit = [&](uint32_t idx, uint32_t val0_raw, uint64_t hit, uint16_t k_idx) {
    if (val0_raw == 0u) [[unlikely]]
      any_zero_val0 = true;
    const uint32_t slot_idx = static_cast<uint32_t>(hit >> 32) & 0xFFu;
    const uint32_t off_a = (static_cast<uint32_t>(hit >> 40) & 0xFFu) << 5;
    const uint32_t off_b = (static_cast<uint32_t>(hit >> 48) & 0xFFu) << 5;
    const uint32_t vec_ea = (arr_vec + (idx << 4)) & ~0xFu;

    uint64_t v0, v1;
    std::memcpy(&v0, base + vec_ea, 8u);
    std::memcpy(&v1, base + vec_ea + 8u, 8u);

    if (slot_idx < 3u) [[likely]] {
      uint8_t* const da = dst_al_tbl[slot_idx];
      uint8_t* const d16 = dst_16_tbl[slot_idx];
      std::memcpy(da + off_a, &v0, 8u);
      std::memcpy(da + off_a + 8u, &v1, 8u);
      std::memcpy(d16 + off_a, &val0_raw, 4u);
      if (off_b != off_a) {
        std::memcpy(da + off_b, &v0, 8u);
        std::memcpy(da + off_b + 8u, &v1, 8u);
        std::memcpy(d16 + off_b, &val0_raw, 4u);
      }
      if (k_idx < 256u) [[likely]] {
        const uint64_t bit = 1ull << (k_idx & 63u);
        if ((cur_bits[k_idx >> 6] & bit) == 0ull) {
          cur_bits[k_idx >> 6] |= bit;
          cur_list[cur_cnt++] = k_idx;
        }
      }
    } else {
      const uint32_t dst_base = LoadGuestU32(base, slot_base + (slot_idx << 2));
      const uint32_t dst_a = dst_base + off_a;
      std::memcpy(base + (dst_a & ~0xFu), &v0, 8u);
      std::memcpy(base + (dst_a & ~0xFu) + 8u, &v1, 8u);
      StoreGuestU32Raw(base, dst_a + 16u, val0_raw);
      if (off_b != off_a) {
        const uint32_t dst_b = dst_base + off_b;
        std::memcpy(base + (dst_b & ~0xFu), &v0, 8u);
        std::memcpy(base + (dst_b & ~0xFu) + 8u, &v1, 8u);
        StoreGuestU32Raw(base, dst_b + 16u, val0_raw);
      }
    }
  };

  auto probe_ht = [&](uint32_t key_raw, uint32_t h, uint16_t& out_k) -> uint64_t {
    while (true) {
      const uint64_t e = slots[h];
      if (static_cast<uint32_t>(e >> 56) != gen)
        return 0ull;
      if (static_cast<uint32_t>(e) == key_raw) [[likely]] {
        out_k = slot_k[h];
        return e;
      }
      h = (h + 1u) & 511u;
    }
  };

  uint32_t i = 0u;
  const uint32_t count4 = count & ~3u;
  for (; i < count4; i += 4u) {
    if (i + 8u < count) {
      __builtin_prefetch(meta_ptr + ((i + 8u) << 3), 0, 1);
      __builtin_prefetch(base + ((arr_vec + ((i + 8u) << 4)) & ~0xFu), 0, 1);
    }
    uint64_t m0, m1, m2, m3;
    std::memcpy(&m0, meta_ptr + ((i + 0u) << 3), 8u);
    std::memcpy(&m1, meta_ptr + ((i + 1u) << 3), 8u);
    std::memcpy(&m2, meta_ptr + ((i + 2u) << 3), 8u);
    std::memcpy(&m3, meta_ptr + ((i + 3u) << 3), 8u);

    const uint32_t k0 = static_cast<uint32_t>(m0 >> 32);
    const uint32_t k1 = static_cast<uint32_t>(m1 >> 32);
    const uint32_t k2 = static_cast<uint32_t>(m2 >> 32);
    const uint32_t k3 = static_cast<uint32_t>(m3 >> 32);

    const uint32_t h0 = (k0 * 0x9E3779B1u) >> 23;
    const uint32_t h1 = (k1 * 0x9E3779B1u) >> 23;
    const uint32_t h2 = (k2 * 0x9E3779B1u) >> 23;
    const uint32_t h3 = (k3 * 0x9E3779B1u) >> 23;

    __builtin_prefetch(slots + h0, 0, 3);
    __builtin_prefetch(slots + h1, 0, 3);
    __builtin_prefetch(slots + h2, 0, 3);
    __builtin_prefetch(slots + h3, 0, 3);

    uint16_t sk0 = 0xFFFFu, sk1 = 0xFFFFu, sk2 = 0xFFFFu, sk3 = 0xFFFFu;
    const uint64_t hit0 = probe_ht(k0, h0, sk0);
    const uint64_t hit1 = probe_ht(k1, h1, sk1);
    const uint64_t hit2 = probe_ht(k2, h2, sk2);
    const uint64_t hit3 = probe_ht(k3, h3, sk3);

    if (hit0 != 0ull) apply_hit(i + 0u, static_cast<uint32_t>(m0), hit0, sk0);
    if (hit1 != 0ull) apply_hit(i + 1u, static_cast<uint32_t>(m1), hit1, sk1);
    if (hit2 != 0ull) apply_hit(i + 2u, static_cast<uint32_t>(m2), hit2, sk2);
    if (hit3 != 0ull) apply_hit(i + 3u, static_cast<uint32_t>(m3), hit3, sk3);
  }
  for (; i < count; ++i) {
    uint64_t meta64;
    std::memcpy(&meta64, meta_ptr + (i << 3), 8u);
    const uint32_t key_raw = static_cast<uint32_t>(meta64 >> 32);
    const uint32_t h = (key_raw * 0x9E3779B1u) >> 23;
    uint16_t sk = 0xFFFFu;
    const uint64_t hit = probe_ht(key_raw, h, sk);
    if (hit != 0ull)
      apply_hit(i, static_cast<uint32_t>(meta64), hit, sk);
  }
  return true;
}

[[gnu::hot]] bool NativeSub825B4BF8FastFor4D98(uint8_t* __restrict base, uint32_t table_base,
                                               DeltaDescCache& cache, uint8_t& out_changed_a) {
  const uint32_t old_a = LoadGuestU32Raw(base, table_base + 115992u);
  const uint32_t new_a_raw = LoadGuestU32Raw(base, table_base + 115928u);
  const uint32_t old_b = LoadGuestU32Raw(base, table_base + 115996u);
  const uint32_t new_b_raw = LoadGuestU32Raw(base, table_base + 115932u);
  const uint32_t extra_ptr_raw = LoadGuestU32Raw(base, table_base + 115920u);
  const uint32_t new_a = __builtin_bswap32(new_a_raw);
  const uint32_t new_b = __builtin_bswap32(new_b_raw);
  const uint32_t extra_ptr = __builtin_bswap32(extra_ptr_raw);

  const uint8_t changed_a = (old_a != new_a_raw) ? 1u : 0u;
  const uint8_t changed_b = (old_b != new_b_raw) ? 1u : 0u;
  out_changed_a = changed_a;

  if (changed_a && !PlainGuestRange(new_a, 544u)) [[unlikely]]
    return false;
  if (changed_b && !PlainGuestRange(new_b & ~0xFu, 16u)) [[unlikely]]
    return false;
  if (!PlainGuestRange(extra_ptr, 40u)) [[unlikely]]
    return false;
  const uint32_t extra_cnt = LoadGuestU32(base, extra_ptr + 0u);
  if (extra_cnt > 9u) [[unlikely]]
    return false;

  uint32_t desc36_raw = 0u;
  if (changed_a) {
    const uint32_t r11_a = LoadGuestU32(base, new_a + 516u);
    if (!PlainGuestRange(r11_a & ~0xFu, 16u)) [[unlikely]]
      return false;
    desc36_raw = LoadGuestU32Raw(base, r11_a & ~3u);
  }

  StoreGuestU32Raw(base, table_base + 115992u, new_a_raw);
  StoreGuestU32Raw(base, table_base + 115996u, new_b_raw);
  StoreGuestU32Raw(base, table_base + 115824u, extra_ptr_raw);
  base[table_base + 116000u] = changed_a;
  base[table_base + 116001u] = changed_b;

  if (changed_a) {
    std::memmove(base + table_base + 65808u, base + new_a, 544u);
    StoreGuestU32Raw(base, table_base + 36u, desc36_raw);
  }
  if (changed_b) {
    const uint32_t desc40_raw = LoadGuestU32Raw(base, new_b & ~3u);
    StoreGuestU32Raw(base, table_base + 40u, desc40_raw);
  }

  StoreGuestU32(base, table_base + 115984u, extra_cnt);
  if (extra_cnt != 0u) {
    std::memcpy(base + table_base, base + extra_ptr + 4u, extra_cnt << 2);
  }
  if (extra_cnt < 9u) {
    const uint32_t rem = 9u - extra_cnt;
    std::memset(base + table_base + 99016u + (extra_cnt << 2), 0, rem << 2);
    std::memset(base + table_base + 99052u + (extra_cnt << 2), 0, rem << 2);
  }

  if (changed_a) {
    const uint32_t desc36 = __builtin_bswap32(desc36_raw);
    if (!NativeSub825B3EF0FastFor4D98(base, table_base, desc36, cache)) [[unlikely]] {
      return false;
    }
  }
  return true;
}

[[gnu::hot]] bool NativeSub825B4D98Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t table_base = ctx.r3.u32;
  const uint32_t range_ptr = ctx.r4.u32;
  const uint32_t alloc = ctx.r5.u32;
  const uint32_t status_ptr = ctx.r6.u32;
  const uint32_t dst_ptr_ptr = ctx.r7.u32;

  if (!PlainGuestRange(table_base, 0x1D540u) || !PlainGuestRange(range_ptr, 8u) ||
      !PlainGuestRange(alloc, 20u) || !PlainGuestRange(status_ptr, 32u) ||
      !PlainGuestRange(dst_ptr_ptr, 4u)) [[unlikely]] {
    return false;
  }

  const uint32_t item_begin = LoadGuestU32(base, range_ptr + 0u);
  const uint32_t item_end = LoadGuestU32(base, range_ptr + 4u);
  if (item_end < item_begin || ((item_end - item_begin) & 31u) != 0u ||
      (item_end > item_begin && !PlainGuestRange(item_begin, item_end - item_begin))) [[unlikely]] {
    return false;
  }

  StoreGuestU32Raw(base, 0x82C5ED94u, 0u);
  StoreGuestU32Raw(base, 0x82C5ED90u, 0u);
  StoreGuestU32Raw(base, table_base + 116028u, 0u);
  banjo::hot::Card(base, 0x82C5ED90u, 8u);

  const uint64_t orig_lr = ctx.lr;
  ctx.r3.u64 = table_base;
  ctx.r10.u64 = 0u;
  ctx.r11.u64 = 0u;
  ctx.lr = 0x825B4DE4u;
  __imp__sub_825B53C0(ctx, base);
  ctx.lr = orig_lr;

  DeltaDescCache cache;
  uint32_t clear_mask = 7u;
  uint32_t idx = 0u;
  uint32_t item_cur = item_begin;

  for (; item_cur != item_end; item_cur += 32u, ++idx) {
    if (LoadGuestU32Raw(base, table_base + 116028u) != 0u) [[unlikely]]
      break;
    if (LoadGuestU32Raw(base, item_cur + 8u) != 0u)
      continue;

    std::memcpy(base + table_base + 115904u, base + item_cur, 32u);
    StoreGuestU32Raw(base, table_base + 115912u, 0u);
    StoreGuestU32(base, table_base + 115968u, item_cur);
    StoreGuestU32(base, table_base + 115980u, idx);

    uint8_t changed_a = 0u;
    const bool bf8_fast_ok = NativeSub825B4BF8FastFor4D98(base, table_base, cache, changed_a);
    if (!bf8_fast_ok) [[unlikely]] {
      cache.valid = false;
      cache.can_fast_diff = false;
      if (!NativeSub825B4BF8Body(ctx, base, table_base)) [[unlikely]] {
        InvalidateRenderStateShadowHT(table_base);
        ctx.r3.u64 = table_base;
        ctx.lr = 0x825B4E98u;
        __imp__sub_825B4BF8(ctx, base);
      }
      changed_a = base[table_base + 116000u];
    }
    if (LoadGuestU32Raw(base, table_base + 116028u) != 0u) [[unlikely]]
      break;

    // Step 4148 + 48F8 + 43C8: Touched-Slot Delta Fast Path when cache.valid
    if (bf8_fast_ok && cache.st != nullptr) [[likely]] {
      uint8_t* const dst_al_tbl[3] = {
          base + (cache.dst0 & ~0xFu), base + (cache.dst1 & ~0xFu), base + (cache.dst2 & ~0xFu)};
      uint8_t* const dst_16_tbl[3] = {
          base + cache.dst0 + 16u, base + cache.dst1 + 16u, base + cache.dst2 + 16u};
      uint64_t cur_bits[4] = {};
      uint16_t cur_list[256];
      uint32_t cur_cnt = 0u;
      bool any_zero_val0 = false;

      if (changed_a == 0u) {
        if (cache.valid) [[likely]] {
          // Restore ONLY the ~5-12 slots touched by item N-1 back to desc36 defaults!
          const uint32_t prev_cnt = cache.prev_cnt;
          const uint16_t* __restrict prev_list = cache.prev_list;
          for (uint32_t m = 0u; m < prev_cnt; ++m) {
            if (m + 2u < prev_cnt) {
              const uint32_t kp = prev_list[m + 2u];
              __builtin_prefetch(base + ((cache.arr_vec + (kp << 4)) & ~0xFu), 0, 3);
              __builtin_prefetch(base + cache.arr_meta + (kp << 3), 0, 3);
            }
            const uint32_t k = prev_list[m];
            const uint32_t t = cache.slot_t[k];
            const uint32_t off_a = cache.slot_off_a[k];
            const uint32_t off_b = cache.slot_off_b[k];
            const uint32_t vec_ea = (cache.arr_vec + (k << 4)) & ~0xFu;
            uint64_t v0, v1;
            std::memcpy(&v0, base + vec_ea, 8u);
            std::memcpy(&v1, base + vec_ea + 8u, 8u);
            const uint32_t val0_raw = LoadGuestU32Raw(base, cache.arr_meta + (k << 3));
            if (val0_raw == 0u) [[unlikely]]
              any_zero_val0 = true;
            uint8_t* const da = dst_al_tbl[t];
            uint8_t* const d16 = dst_16_tbl[t];
            std::memcpy(da + off_a, &v0, 8u);
            std::memcpy(da + off_a + 8u, &v1, 8u);
            std::memcpy(d16 + off_a, &val0_raw, 4u);
            if (off_b != off_a) {
              std::memcpy(da + off_b, &v0, 8u);
              std::memcpy(da + off_b + 8u, &v1, 8u);
              std::memcpy(d16 + off_b, &val0_raw, 4u);
            }
          }
        } else {
          // Aliased desc36: restore all count defaults.
          for (uint32_t k = 0u; k < cache.count; ++k) {
            const uint32_t t = cache.slot_t[k];
            const uint32_t off_a = cache.slot_off_a[k];
            const uint32_t off_b = cache.slot_off_b[k];
            const uint32_t vec_ea = (cache.arr_vec + (k << 4)) & ~0xFu;
            uint64_t v0, v1;
            std::memcpy(&v0, base + vec_ea, 8u);
            std::memcpy(&v1, base + vec_ea + 8u, 8u);
            const uint32_t val0_raw = LoadGuestU32Raw(base, cache.arr_meta + (k << 3));
            if (t < 3u) [[likely]] {
              uint8_t* const da = dst_al_tbl[t];
              uint8_t* const d16 = dst_16_tbl[t];
              std::memcpy(da + off_a, &v0, 8u);
              std::memcpy(da + off_a + 8u, &v1, 8u);
              std::memcpy(d16 + off_a, &val0_raw, 4u);
              if (off_b != off_a) {
                std::memcpy(da + off_b, &v0, 8u);
                std::memcpy(da + off_b + 8u, &v1, 8u);
                std::memcpy(d16 + off_b, &val0_raw, 4u);
              }
            } else {
              const uint32_t db = LoadGuestU32(base, table_base + ((24751u + t) << 2));
              const uint32_t da_ea = db + off_a;
              std::memcpy(base + (da_ea & ~0xFu), &v0, 8u);
              std::memcpy(base + (da_ea & ~0xFu) + 8u, &v1, 8u);
              StoreGuestU32Raw(base, da_ea + 16u, val0_raw);
              if (off_b != off_a) {
                const uint32_t db_ea = db + off_b;
                std::memcpy(base + (db_ea & ~0xFu), &v0, 8u);
                std::memcpy(base + (db_ea & ~0xFu) + 8u, &v1, 8u);
                StoreGuestU32Raw(base, db_ea + 16u, val0_raw);
              }
            }
          }
        }
      }
      // Note: when changed_a != 0, 3EF0 JUST wrote all count defaults into cur -> Step A skipped!

      bool ov_ok = true;
      const uint32_t desc40 = LoadGuestU32(base, table_base + 40u);
      if (!NativeSub825B4078Tracked(base, table_base, desc40, cache.st, dst_al_tbl, dst_16_tbl,
                                    cur_bits, cur_list, cur_cnt, any_zero_val0)) [[unlikely]] {
        ov_ok = false;
        if (!cache.guest_ht_materialized) {
          MaterializeGuestHashTable(base, table_base, cache.count, cache.arr_meta, cache.arr_slots);
          cache.guest_ht_materialized = true;
        }
        ctx.r3.u64 = table_base;
        ctx.r4.u64 = desc40;
        __imp__sub_825B4078(ctx, base);
      }
      const uint32_t extra_count = LoadGuestU32(base, table_base + 0x1C510u);
      for (uint32_t j = 0u; j < extra_count; ++j) {
        const uint32_t d = LoadGuestU32(base, table_base + (j << 2));
        if (!NativeSub825B4078Tracked(base, table_base, d, cache.st, dst_al_tbl, dst_16_tbl,
                                      cur_bits, cur_list, cur_cnt, any_zero_val0)) [[unlikely]] {
          ov_ok = false;
          if (!cache.guest_ht_materialized) {
            MaterializeGuestHashTable(base, table_base, cache.count, cache.arr_meta,
                                      cache.arr_slots);
            cache.guest_ht_materialized = true;
          }
          ctx.r3.u64 = table_base;
          ctx.r4.u64 = d;
          __imp__sub_825B4078(ctx, base);
        }
      }
      if (!ov_ok) [[unlikely]] {
        cache.valid = false;
        cache.can_fast_diff = false;
      }

      if (changed_a != 0u) {
        if (!NativeSub825B48F8Body(base, table_base, clear_mask)) [[unlikely]] {
          ctx.r3.u64 = table_base;
          ctx.r4.u64 = clear_mask;
          ctx.lr = 0x825B4EC0u;
          __imp__sub_825B48F8(ctx, base);
        }
        clear_mask = 1u;
      }

      if (changed_a == 0u && cache.valid && cache.can_fast_diff && !any_zero_val0) [[likely]] {
        // Touched-Slot Fast Diff: only check (prev_touched | cur_touched) in exact ascending k order!
        const uint32_t cur_tbl[3] = {cache.dst0, cache.dst1, cache.dst2};
        const uint32_t prev_tbl[3] = {cache.prev0, cache.prev1, cache.prev2};
        uint32_t out_count = 0u;
        uint32_t dummy_dirty_mask = 0u, dummy_max_off = 0u;
        for (uint32_t w = 0u; w < 4u; ++w) {
          uint64_t bits = cache.prev_bits[w] | cur_bits[w];
          while (bits != 0ull) {
            const uint32_t k = (w << 6) + static_cast<uint32_t>(__builtin_ctzll(bits));
            bits &= bits - 1ull;
            const uint32_t t = cache.slot_t[k];
            const uint32_t off_a = cache.slot_off_a[k];
            const uint32_t off_b = cache.slot_off_b[k];
            const uint32_t cur_a_ea = cur_tbl[t] + off_a;
            const uint32_t prev_a_ea = prev_tbl[t] + off_a;
            const uint32_t prev_b_ea = prev_tbl[t] + off_b;
            const uint32_t flag_a_raw = LoadGuestU32Raw(base, prev_a_ea + 16u);
            if (!CheckMaskedMatch128Fast(base, table_base, cur_a_ea, prev_a_ea, prev_b_ea,
                                         flag_a_raw)) {
              EmitDirtyStateScalars(base, table_base, cache.dst0, cache.dst1, cache.dst2,
                                    cache.prev0, cache.prev1, cache.prev2, dummy_dirty_mask,
                                    dummy_max_off, out_count, t, off_a >> 5);
            }
          }
        }
        StoreGuestU32(base, table_base + 0x1C514u, out_count);
      } else {
        NativeSub825B43C8Body(base, table_base, cache.count, cache.arr_slots);
        if (cache.valid) {
          // Verify all slots now have non-zero prev flags so subsequent items can use fast diff!
          const uint32_t prev_tbl[3] = {cache.prev0, cache.prev1, cache.prev2};
          bool all_nz = true;
          for (uint32_t k = 0u; k < cache.count; ++k) {
            const uint32_t pb = prev_tbl[cache.slot_t[k]];
            const uint32_t oa = cache.slot_off_a[k];
            const uint32_t ob = cache.slot_off_b[k];
            if (LoadGuestU32Raw(base, pb + oa + 16u) == 0u ||
                (ob != oa && LoadGuestU32Raw(base, pb + ob + 16u) == 0u)) {
              all_nz = false;
              break;
            }
          }
          cache.can_fast_diff = all_nz;
        }
      }

      if (cache.valid) [[likely]] {
        cache.prev_bits[0] = cur_bits[0];
        cache.prev_bits[1] = cur_bits[1];
        cache.prev_bits[2] = cur_bits[2];
        cache.prev_bits[3] = cur_bits[3];
        cache.prev_cnt = cur_cnt;
        if (cur_cnt != 0u)
          std::memcpy(cache.prev_list, cur_list, cur_cnt * sizeof(uint16_t));
      }
    } else {
      NativeSub825B4148Full(ctx, base, table_base);
      if (changed_a != 0u) {
        if (!NativeSub825B48F8Body(base, table_base, clear_mask)) [[unlikely]] {
          ctx.r3.u64 = table_base;
          ctx.r4.u64 = clear_mask;
          ctx.lr = 0x825B4EC0u;
          __imp__sub_825B48F8(ctx, base);
        }
        clear_mask = 1u;
      }
      NativeSub825B43C8Full(ctx, base, table_base);
    }

    if (LoadGuestU32Raw(base, table_base + 116028u) != 0u) [[unlikely]]
      break;

    if (!NativeSub825B4960Body(base, table_base, alloc)) [[unlikely]] {
      ctx.r3.u64 = table_base;
      ctx.r4.u64 = alloc;
      ctx.lr = 0x825B4EE4u;
      __imp__sub_825B4960(ctx, base);
    }
    if (LoadGuestU32Raw(base, table_base + 116028u) != 0u) [[unlikely]]
      break;

    const uint32_t prev_raw = LoadGuestU32Raw(base, table_base + 115972u);
    StoreGuestU32Raw(base, status_ptr + 4u, prev_raw);
    banjo::hot::Card(base, status_ptr + 4u, 4u);
    const uint32_t dst_ea = LoadGuestU32(base, dst_ptr_ptr);
    if (PlainGuestRange(dst_ea, 32u)) [[likely]] {
      std::memmove(base + dst_ea, base + status_ptr, 32u);
      banjo::hot::Card(base, dst_ea, 32u);
    } else {
      ctx.r3.u64 = dst_ea;
      ctx.r4.u64 = status_ptr;
      ctx.r5.u64 = 32u;
      ctx.lr = 0x825B4F08u;
      __imp__sub_825B9C40(ctx, base);
    }
  }

  const uint32_t err = LoadGuestU32(base, table_base + 116028u);
  if (err == 0u) [[likely]] {
    StoreGuestU32(base, table_base + 115972u, item_cur);
    StoreGuestU32(base, status_ptr + 4u, item_cur);
    banjo::hot::Card(base, table_base + 115972u, 4u);
    banjo::hot::Card(base, status_ptr + 4u, 4u);
    const uint32_t dst_ea = LoadGuestU32(base, dst_ptr_ptr);
    if (PlainGuestRange(dst_ea, 32u)) [[likely]] {
      std::memmove(base + dst_ea, base + status_ptr, 32u);
      banjo::hot::Card(base, dst_ea, 32u);
    } else {
      ctx.r3.u64 = dst_ea;
      ctx.r4.u64 = status_ptr;
      ctx.r5.u64 = 32u;
      ctx.lr = 0x825B4F3Cu;
      __imp__sub_825B9C40(ctx, base);
    }
  }
  StoreGuestU32(base, status_ptr + 12u, (err != 0u) ? 1u : 0u);
  banjo::hot::Card(base, status_ptr + 12u, 4u);
  ctx.lr = orig_lr;
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_825B4078);
DSF_HOT_DECL(sub_825B4078);
REX_HOOK_RAW(sub_825B4078) {
  const uint32_t table_base = ctx.r3.u32;
  const uint32_t desc = ctx.r4.u32;
  if (!PlainGuestRange(table_base, 0x1D540u)) [[unlikely]] {
    __imp__sub_825B4078(ctx, base);
    return;
  }
  const uint32_t slot_base = table_base + (24751u << 2);
  const uint32_t dst0 = LoadGuestU32(base, slot_base + 0u);
  const uint32_t dst1 = LoadGuestU32(base, slot_base + 4u);
  const uint32_t dst2 = LoadGuestU32(base, slot_base + 8u);
  uint32_t dirty_mask = 0u;
  uint32_t max_off_any = 0u;
  if (!NativeSub825B4078Deferred(base, table_base, desc, dst0, dst1, dst2, dirty_mask,
                                 max_off_any)) [[unlikely]] {
    __imp__sub_825B4078(ctx, base);
    return;
  }
  FlushDirtyTableCards(base, dst0, dst1, dst2, dirty_mask, max_off_any);
  ctx.ctr.u64 = 0u;
  ctx.r11.u64 = 0u;
}

// sub_825B3EF0: builds hash table + populates cur/prev state slots (exact match to n_825B3EF0.h)
REX_EXTERN(__imp__sub_825B3EF0);
DSF_HOT_DECL(sub_825B3EF0);
REX_HOOK_RAW(sub_825B3EF0) {
  NativeSub825B3EF0Full(ctx, base, ctx.r3.u32, ctx.r4.u32);
}

// sub_825B4148: batch scatter copy + dispatches NativeSub825B4078Deferred
REX_EXTERN(__imp__sub_825B4148);
DSF_HOT_DECL(sub_825B4148);
REX_HOOK_RAW(sub_825B4148) {
  NativeSub825B4148Full(ctx, base, ctx.r3.u32);
}

// sub_825B48F8: clears prev-state validity flags for tables selected by mask
DSF_HOT_DECL(sub_825B48F8);
REX_HOOK_RAW(sub_825B48F8) {
  if (!NativeSub825B48F8Body(base, ctx.r3.u32, ctx.r4.u32)) [[unlikely]] {
    __imp__sub_825B48F8(ctx, base);
  }
}

// sub_825B4BF8: updates shader/state table pointers + extra list + rebuilds hash on change
DSF_HOT_DECL(sub_825B4BF8);
REX_HOOK_RAW(sub_825B4BF8) {
  if (!NativeSub825B4BF8Body(ctx, base, ctx.r3.u32)) [[unlikely]] {
    InvalidateRenderStateShadowHT(ctx.r3.u32);
    __imp__sub_825B4BF8(ctx, base);
  }
}

// sub_825B4960: packs dirty render-state entries into output buffer (with inline sub_822A2920)
DSF_HOT_DECL(sub_825B4960);
REX_HOOK_RAW(sub_825B4960) {
  if (!NativeSub825B4960Body(base, ctx.r3.u32, ctx.r4.u32)) [[unlikely]] {
    __imp__sub_825B4960(ctx, base);
  }
}

// sub_825B4D98: full render-state batch processor chaining 4BF8->4148->48F8->43C8->4960 natively
DSF_HOT_DECL(sub_825B4D98);
REX_HOOK_RAW(sub_825B4D98) {
  if (!NativeSub825B4D98Body(ctx, base)) [[unlikely]] {
    __imp__sub_825B4D98(ctx, base);
  }
}

// sub_825B50E0: emits 32-byte dirty render-state entry (exact match to n_825B50E0.h)
REX_EXTERN(__imp__sub_825B50E0);
DSF_HOT_DECL(sub_825B50E0);
REX_HOOK_RAW(sub_825B50E0) {
  const uint32_t table_base = ctx.r3.u32;
  const uint32_t out_cnt_ea = ctx.r4.u32;
  const uint32_t t = ctx.r5.u32;
  const uint32_t idx_a = ctx.r6.u32;
  if (!PlainGuestRange(table_base, 0x1D540u) || !PlainGuestRange(out_cnt_ea, 4u)) [[unlikely]] {
    __imp__sub_825B50E0(ctx, base);
    return;
  }
  const uint32_t cur_base = LoadGuestU32(base, table_base + ((24751u + t) << 2));
  const uint32_t prev_base = LoadGuestU32(base, table_base + ((24748u + t) << 2));
  const uint32_t off_a = idx_a << 5;
  const uint32_t cur_a = cur_base + off_a;
  const uint32_t prev_a = prev_base + off_a;
  uint32_t out_count = LoadGuestU32(base, out_cnt_ea);
  const uint32_t out_ea = table_base + ((out_count + 3104u) << 5);

  uint8_t entry32[32];
  std::memcpy(entry32, base + (cur_a & ~0xFu), 16u);
  std::memcpy(entry32 + 16u, base + cur_a + 16u, 16u);
  std::memcpy(base + (prev_a & ~0xFu), entry32, 16u);
  std::memcpy(base + prev_a + 16u, entry32 + 16u, 16u);
  std::memcpy(base + (out_ea & ~0xFu), entry32, 16u);
  std::memcpy(base + out_ea + 16u, entry32 + 16u, 16u);
  StoreGuestU32(base, out_cnt_ea, out_count + 1u);

  banjo::hot::Card(base, prev_a & ~0xFu, 32u);
  banjo::hot::Card(base, out_ea & ~0xFu, 32u);
  banjo::hot::Card(base, out_cnt_ea, 4u);
}

// sub_825B51C0: 4-way endian-invariant 128-bit masked state compare (160M PGO arcs)
REX_EXTERN(__imp__sub_825B51C0);
DSF_HOT_DECL(sub_825B51C0);
REX_HOOK_RAW(sub_825B51C0) {
  const uint32_t out_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t table_base = ctx.r4.u32;
  const uint32_t desc = ctx.r5.u32;
  const uint32_t start_idx = ctx.r6.u32;
  if (!PlainGuestRange(out_ea, 16u) || !PlainGuestRange(table_base, 0x1D540u) ||
      !PlainGuestRange(desc, 20u)) [[unlikely]] {
    __imp__sub_825B51C0(ctx, base);
    return;
  }

  const uint32_t arr_slots = LoadGuestU32(base, desc + 16u);
  const uint32_t base_ea = arr_slots + (start_idx << 3);
  if (!PlainGuestRange(base_ea, 32u)) [[unlikely]] {
    __imp__sub_825B51C0(ctx, base);
    return;
  }

  const uint32_t cur_bases[3] = {
      LoadGuestU32(base, table_base + (24751u << 2)),
      LoadGuestU32(base, table_base + (24752u << 2)),
      LoadGuestU32(base, table_base + (24753u << 2)),
  };
  const uint32_t prev_bases[3] = {
      LoadGuestU32(base, table_base + (24748u << 2)),
      LoadGuestU32(base, table_base + (24749u << 2)),
      LoadGuestU32(base, table_base + (24750u << 2)),
  };

  uint32_t res[4];
  for (uint32_t k = 0; k < 4u; ++k) {
    const uint32_t s_ea = base_ea + (k << 3);
    const bool matched = CheckMaskedMatch128Bases(base, table_base, cur_bases, prev_bases,
                                                  base[s_ea + 4u], base[s_ea + 5u],
                                                  base[s_ea + 6u]);
    res[k] = matched ? 0xFFFFFFFFu : 0u;
  }
  std::memcpy(base + out_ea, res, 16u);
  banjo::hot::Card(base, out_ea, 16u);
}

// sub_825B43C8: full render-state dirty-diff engine (1.94 BILLION PGO arcs!)
REX_EXTERN(__imp__sub_825B43C8);
DSF_HOT_DECL(sub_825B43C8);
REX_HOOK_RAW(sub_825B43C8) {
  NativeSub825B43C8Full(ctx, base, ctx.r3.u32);
}

// ---------------------------------------------------------------------------
// 6 & 7. sub_822FDE60 (LZX Aligned-Offset) & sub_822FD6F8 (LZX Verbatim)
//    #1 hottest guest function in Driver SF (2.98 BILLION PGO arcs!).
// ---------------------------------------------------------------------------
template <bool kAligned>
[[gnu::hot]] bool NativeLzxDecodeBlock(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t st = ctx.r3.u32;
  const int32_t start_pos = ctx.r4.s32;
  const int32_t end_pos = static_cast<int32_t>(ctx.r4.u32 + ctx.r5.u32);

  if (!PlainGuestRange(st, 12400u)) [[unlikely]]
    return false;

  const uint32_t window_ea = LoadGuestU32(base, st + 0u);
  const uint32_t window_mask = LoadGuestU32(base, st + 8u);
  uint32_t src_ptr = LoadGuestU32(base, st + 11012u);
  const uint32_t src_end = LoadGuestU32(base, st + 11016u);
  uint32_t bitbuf = LoadGuestU32(base, st + 11952u);
  int8_t bits_left = static_cast<int8_t>(base[st + 11956u]);

  if (start_pos < 0 || !PlainGuestRange(window_ea, window_mask + 512u) ||
      (src_end > src_ptr && !PlainGuestRange(src_ptr, (src_end - src_ptr) + 16u))) [[unlikely]]
    return false;

  uint32_t r0 = LoadGuestU32(base, st + 12u);
  uint32_t r1 = LoadGuestU32(base, st + 16u);
  uint32_t r2 = LoadGuestU32(base, st + 20u);

  const uint32_t main_table_ea = st + 24u;
  const uint32_t len_table_ea = st + 2072u;
  const uint32_t main_lens_ea = st + 2584u;
  const uint32_t len_lens_ea = st + 3256u;
  const uint32_t aligned_table_ea = st + 3508u;
  const uint32_t aligned_lens_ea = st + 3636u;
  const uint32_t main_tree_ea = st + 3644u;
  const uint32_t len_tree_ea = st + 9020u;
  const uint32_t extra_bits_ea = st + 12004u;
  const uint32_t base_off_ea = st + 12056u;

  uint8_t* const win = base + window_ea;

  auto consume = [&](uint32_t n) { LzxConsumeBits(base, src_ptr, bitbuf, bits_left, n); };

  int32_t pos = start_pos;
  while (pos < end_pos) {
    int16_t sym = static_cast<int16_t>(LoadGuestU16(base, main_table_ea + ((bitbuf >> 22) << 1)));
    if (sym < 0) {
      uint32_t mask = 1u << 21;
      do {
        const uint32_t bit = (bitbuf & mask) ? 1u : 0u;
        mask >>= 1;
        const uint32_t idx = bit - static_cast<uint32_t>(static_cast<int32_t>(sym) * 2);
        sym = static_cast<int16_t>(LoadGuestU16(base, main_tree_ea + (idx << 1)));
      } while (sym < 0);
    }

    if (src_ptr >= src_end) [[unlikely]] {
      StoreGuestU32(base, st + 12u, r0);
      StoreGuestU32(base, st + 16u, r1);
      StoreGuestU32(base, st + 20u, r2);
      banjo::hot::Card(base, st + 12u, 12u);
      if (pos > start_pos)
        banjo::hot::Card(base, window_ea + static_cast<uint32_t>(start_pos),
                         static_cast<uint32_t>(pos - start_pos));
      ctx.r3.s64 = -1;
      return true;
    }

    consume(base[main_lens_ea + static_cast<uint32_t>(static_cast<int32_t>(sym))]);

    if (sym < 256) {
      win[static_cast<uint32_t>(pos)] = static_cast<uint8_t>(sym);
      ++pos;
      continue;
    }

    const int32_t m = static_cast<int32_t>(sym) - 256;
    uint32_t len_footer = static_cast<uint32_t>(m) & 7u;
    if (len_footer == 7u) {
      int16_t lsym = static_cast<int16_t>(LoadGuestU16(base, len_table_ea + ((bitbuf >> 24) << 1)));
      if (lsym < 0) {
        uint32_t mask = 1u << 23;
        do {
          const uint32_t bit = (bitbuf & mask) ? 1u : 0u;
          mask >>= 1;
          const uint32_t idx = bit - static_cast<uint32_t>(static_cast<int32_t>(lsym) * 2);
          lsym = static_cast<int16_t>(LoadGuestU16(base, len_tree_ea + (idx << 1)));
        } while (lsym < 0);
      }
      consume(base[len_lens_ea + static_cast<uint32_t>(static_cast<int32_t>(lsym))]);
      len_footer = static_cast<uint32_t>(static_cast<int32_t>(lsym) + 7);
    }

    const int32_t slot = static_cast<int32_t>(static_cast<int8_t>(m >> 3));
    uint32_t match_offset;
    if (slot > 2) {
      const uint32_t eb = base[extra_bits_ea + static_cast<uint32_t>(slot)];
      if constexpr (kAligned) {
        if (eb >= 3u) {
          uint32_t vbits = 0u;
          if (eb > 3u) {
            vbits = bitbuf >> (35u - eb);
            consume(eb - 3u);
          }
          const int8_t aval = static_cast<int8_t>(base[aligned_table_ea + (bitbuf >> 25)]);
          consume(base[aligned_lens_ea + static_cast<uint32_t>(static_cast<int32_t>(aval))]);
          match_offset = LoadGuestU32(base, base_off_ea + (static_cast<uint32_t>(slot) << 2)) +
                         (vbits << 3) + static_cast<uint32_t>(static_cast<int32_t>(aval));
        } else {
          uint32_t vbits = 0u;
          if (eb > 0u) {
            vbits = bitbuf >> (32u - eb);
            consume(eb);
          }
          match_offset = LoadGuestU32(base, base_off_ea + (static_cast<uint32_t>(slot) << 2)) + vbits;
        }
      } else {
        uint32_t vbits = 0u;
        if (eb > 0u) {
          vbits = bitbuf >> (32u - eb);
          consume(eb);
        }
        match_offset = LoadGuestU32(base, base_off_ea + (static_cast<uint32_t>(slot) << 2)) + vbits;
      }
      r2 = r1;
      r1 = r0;
      r0 = match_offset;
    } else if (slot == 0) {
      match_offset = r0;
    } else if (slot == 1) {
      match_offset = r1;
      r1 = r0;
      r0 = match_offset;
    } else {
      match_offset = r2;
      r2 = r0;
      r0 = match_offset;
    }

    uint32_t match_len = len_footer + 2u;
    uint32_t src_pos = (static_cast<uint32_t>(pos) - match_offset) & window_mask;
    const uint32_t dist = static_cast<uint32_t>(pos) - src_pos;

    if (dist < match_len && dist < 16u) {
      uint32_t dst_pos = static_cast<uint32_t>(pos);
      for (uint32_t k = 0; k < match_len; ++k) {
        win[dst_pos + k] = win[src_pos + k];
      }
      pos += static_cast<int32_t>(match_len);
    } else {
      uint32_t dst_pos = static_cast<uint32_t>(pos);
      uint32_t rem = match_len;
      while (rem >= 16u) {
        std::memcpy(win + dst_pos, win + src_pos, 16u);
        dst_pos += 16u;
        src_pos += 16u;
        rem -= 16u;
      }
      if (rem > 0u) {
        std::memcpy(win + dst_pos, win + src_pos, rem);
      }
      pos += static_cast<int32_t>(match_len);
    }
  }

  StoreGuestU32(base, st + 12u, r0);
  StoreGuestU32(base, st + 16u, r1);
  StoreGuestU32(base, st + 20u, r2);
  base[st + 11956u] = static_cast<uint8_t>(bits_left);
  StoreGuestU32(base, st + 11952u, bitbuf);
  StoreGuestU32(base, st + 11012u, src_ptr);
  StoreGuestU32(base, st + 11960u, static_cast<uint32_t>(pos) & window_mask);

  banjo::hot::Card(base, st + 12u, 12u);
  banjo::hot::Card(base, st + 11012u, 4u);
  banjo::hot::Card(base, st + 11952u, 16u);
  if (pos > start_pos) {
    banjo::hot::Card(base, window_ea + static_cast<uint32_t>(start_pos),
                     static_cast<uint32_t>(pos - start_pos));
  }

  ctx.r3.u64 = static_cast<uint32_t>(pos - end_pos);
  return true;
}

REX_EXTERN(__imp__sub_822FDE60);
DSF_HOT_DECL(sub_822FDE60);
REX_HOOK_RAW(sub_822FDE60) {
  if (!NativeLzxDecodeBlock<true>(ctx, base)) [[unlikely]]
    __imp__sub_822FDE60(ctx, base);
}

REX_EXTERN(__imp__sub_822FD6F8);
DSF_HOT_DECL(sub_822FD6F8);
REX_HOOK_RAW(sub_822FD6F8) {
  if (!NativeLzxDecodeBlock<false>(ctx, base)) [[unlikely]]
    __imp__sub_822FD6F8(ctx, base);
}

// ---------------------------------------------------------------------------
// 8. sub_82472A40: Wwise mono 16.16 fixed-point linear audio resampler
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot]] bool NativeSub82472A40Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t in_buf = ctx.r3.u32;
  const uint32_t out_buf = ctx.r4.u32;
  const uint32_t max_out = ctx.r5.u32;
  const uint32_t state = ctx.r6.u32;

  if (!PlainGuestRange(in_buf, 16u) || !PlainGuestRange(out_buf, 16u) ||
      !PlainGuestRange(state, 40u)) [[unlikely]]
    return false;

  uint32_t phase = LoadGuestU32(base, state + 32u);
  const uint32_t step = LoadGuestU32(base, state + 36u);
  const uint32_t out_off = LoadGuestU32(base, state + 28u);
  const uint32_t in_off = LoadGuestU32(base, state + 24u);
  const uint16_t valid_frames = LoadGuestU16(base, in_buf + 14u);
  const uint32_t in_base = LoadGuestU32(base, in_buf + 0u);
  const uint32_t out_base = LoadGuestU32(base, out_buf + 0u);

  if (step == 0u || step >= 0x10000000u || phase >= 0x10000u || max_out < out_off) [[unlikely]]
    return false;

  const uint32_t out_rem = max_out - out_off;
  const uint32_t dst_start = out_base + (out_off << 2);
  const uint32_t src_start = in_base + (in_off << 2);

  if (out_rem > 65536u || !PlainGuestRange(dst_start, out_rem << 2) ||
      (valid_frames != 0u && !PlainGuestRange(src_start, static_cast<uint32_t>(valid_frames) << 2)))
      [[unlikely]]
    return false;

  const uint32_t n_prev_raw = (step - phase + 0xFFFFu) / step;
  const uint32_t n_prev = (out_rem < n_prev_raw) ? out_rem : n_prev_raw;
  if (n_prev != 0u && valid_frames == 0u) [[unlikely]]
    return false;

  const uint32_t limit_fp = static_cast<uint32_t>(valid_frames) << 16;
  const uint32_t phase_after_prev = phase + n_prev * step;
  const uint32_t avail_out = out_rem - n_prev;
  if (avail_out != 0u && (phase_after_prev >= limit_fp + step || (phase_after_prev >> 16) == 0u))
      [[unlikely]]
    return false;

  constexpr float kInv65536 = 1.0f / 65536.0f;
  uint32_t dst_ea = dst_start;

  if (n_prev != 0u) {
    const float prev_sample = LoadGuestF32(base, state + 0u);
    const float s0 = LoadGuestF32(base, src_start);
    const float diff = s0 - prev_sample;
    for (uint32_t k = 0; k < n_prev; ++k) {
      const float frac = static_cast<float>(phase & 0xFFFFu);
      const float val = (frac * diff) * kInv65536 + prev_sample;
      StoreGuestF32(base, dst_ea, val);
      dst_ea += 4u;
      phase += step;
    }
  }

  uint32_t n_main = 0u;
  if (avail_out != 0u) {
    const uint32_t max_from_in = (limit_fp - phase + step - 1u) / step;
    n_main = (avail_out < max_from_in) ? avail_out : max_from_in;
    const uint32_t src_m1 = src_start - 4u;
    for (uint32_t k = 0; k < n_main; ++k) {
      const uint32_t idx = phase >> 16;
      const float frac = static_cast<float>(phase & 0xFFFFu) * kInv65536;
      const float s0 = LoadGuestF32(base, src_m1 + (idx << 2));
      const float s1 = LoadGuestF32(base, src_m1 + (idx << 2) + 4u);
      StoreGuestF32(base, dst_ea, (s1 - s0) * frac + s0);
      dst_ea += 4u;
      phase += step;
    }
  }

  uint32_t consumed = phase >> 16;
  if (consumed > valid_frames)
    consumed = valid_frames;
  if (consumed != 0u) {
    const uint32_t last_raw = LoadGuestU32Raw(base, src_start + ((consumed - 1u) << 2));
    StoreGuestU32Raw(base, state + 0u, last_raw);
  }

  const uint32_t total_produced = n_prev + n_main;
  const uint32_t new_out_off = out_off + total_produced;

  StoreGuestU32(base, state + 32u, phase - (consumed << 16));
  StoreGuestU16(base, in_buf + 14u, static_cast<uint16_t>(valid_frames - consumed));
  StoreGuestU16(base, out_buf + 14u, static_cast<uint16_t>(new_out_off));
  StoreGuestU32(base, state + 24u, (consumed == valid_frames) ? 0u : (in_off + consumed));

  if (total_produced == out_rem) {
    ctx.r3.s64 = 45;
  } else {
    StoreGuestU32(base, state + 28u, new_out_off);
    ctx.r3.s64 = 43;
  }

  if (total_produced != 0u)
    banjo::hot::Card(base, dst_start, total_produced << 2);
  banjo::hot::Card(base, in_buf + 14u, 2u);
  banjo::hot::Card(base, out_buf + 14u, 2u);
  banjo::hot::Card(base, state, 40u);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_82472A40);
DSF_HOT_DECL(sub_82472A40);
REX_HOOK_RAW(sub_82472A40) {
  if (!NativeSub82472A40Body(ctx, base)) [[unlikely]]
    __imp__sub_82472A40(ctx, base);
}

// ---------------------------------------------------------------------------
// 9. sub_82654180: frustum/cull plane AoS->SoA 4x4->3x4 transpose
//    722 MILLION PGO arcs, 3.2% of all 7 XT@82689580 workers!
//    Exact match to renut_recomp.127.cpp:20533-20755: zero REX_BSWAP128,
//    zero simde_mm_unpack, single Card call.
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot]] void NativeSub82654180Impl(PPCContext& ctx, uint8_t* __restrict base, uint32_t dst,
                                        uint32_t src) {
  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint64_t orig_r30 = ctx.r30.u64;
  const uint64_t orig_r31 = ctx.r31.u64;

  std::memcpy(base + dst, base + src, 144u);

  const uint32_t new_r1 = orig_r1 - 448u;
  StoreGuestU32(base, new_r1, orig_r1);
  StoreGuestU32(base, new_r1 + 80u, 20u);
  StoreGuestU32(base, new_r1 + 84u, 0u);

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = src;
  ctx.r4.u64 = new_r1 + 96u;
  ctx.r5.u64 = new_r1 + 80u;
  ctx.r6.u64 = new_r1 + 84u;
  ctx.lr = 0x826541C8u;
  sub_82653C18(ctx, base);

  const uint32_t n = LoadGuestU32(base, new_r1 + 80u);
  const uint32_t n4 = (n + 3u) & ~3u;
  StoreGuestU32(base, dst + 384u, n4);

  const uint32_t vecs_ea = (new_r1 + 96u) & ~0xFu;
  if (n < n4) {
    uint8_t v0_raw[16];
    std::memcpy(v0_raw, base + vecs_ea, 16u);
    for (uint32_t k = n; k < n4; ++k) {
      std::memcpy(base + vecs_ea + (k << 4), v0_raw, 16u);
    }
  }

  for (uint32_t k = 0; k < n4; k += 4u) {
    const uint32_t in_ea = vecs_ea + (k << 4);
    const uint32_t out_ea = (dst + 144u + k * 12u) & ~0xFu;
    uint32_t x[4], y[4], z[4];
    for (uint32_t j = 0; j < 4u; ++j) {
      const uint32_t v_ea = in_ea + (j << 4);
      x[j] = LoadGuestU32Raw(base, v_ea + 0u);
      y[j] = LoadGuestU32Raw(base, v_ea + 4u);
      z[j] = LoadGuestU32Raw(base, v_ea + 8u);
    }
    std::memcpy(base + out_ea + 0u, x, 16u);
    std::memcpy(base + out_ea + 16u, y, 16u);
    std::memcpy(base + out_ea + 32u, z, 16u);
  }

  banjo::hot::Card(base, dst, 388u);

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  ctx.r30.u64 = orig_r30;
  ctx.r31.u64 = orig_r31;
  ctx.r3.u64 = dst;
}

}  // namespace

REX_EXTERN(__imp__sub_82654180);
DSF_HOT_DECL(sub_82654180);
REX_HOOK_RAW(sub_82654180) {
  const uint32_t dst = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32;
  if (!PlainGuestRange(dst, 388u) || !PlainGuestRange(src, 144u)) [[unlikely]] {
    __imp__sub_82654180(ctx, base);
    return;
  }
  NativeSub82654180Impl(ctx, base, dst, src);
}

// ---------------------------------------------------------------------------
// 10. sub_822E0A50: render-pass init + byte-by-byte zeroing loop -> memset
//     290 MILLION PGO arcs! Exact match to app/generated/hot/n_822E0A50.h.
// ---------------------------------------------------------------------------
REX_EXTERN(__imp__sub_822E0A50);
DSF_HOT_DECL(sub_822E0A50);
REX_HOOK_RAW(sub_822E0A50) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t orig_r1 = ctx.r1.u32;
  if (!PlainGuestRange(obj, 540u) || !PlainGuestRange(orig_r1 - 96u, 480u)) [[unlikely]] {
    __imp__sub_822E0A50(ctx, base);
    return;
  }

  const uint64_t orig_lr = ctx.lr;
  const uint64_t orig_r31 = ctx.r31.u64;
  const uint32_t new_r1 = orig_r1 - 96u;
  StoreGuestU32(base, new_r1, orig_r1);

  StoreGuestU64(base, new_r1 + 128u, ctx.r4.u64);
  StoreGuestU64(base, new_r1 + 136u, ctx.r5.u64);
  StoreGuestU64(base, new_r1 + 144u, ctx.r6.u64);
  StoreGuestU64(base, new_r1 + 152u, ctx.r7.u64);
  StoreGuestU64(base, new_r1 + 160u, ctx.r8.u64);
  StoreGuestU64(base, new_r1 + 168u, ctx.r9.u64);
  StoreGuestU64(base, new_r1 + 176u, ctx.r10.u64);

  ctx.r1.u32 = new_r1;
  NativeSub82654180Impl(ctx, base, obj, new_r1 + 128u);

  StoreGuestU32Raw(base, obj + 400u, LoadGuestU32Raw(base, new_r1 + 276u));
  StoreGuestU32Raw(base, obj + 404u, LoadGuestU32Raw(base, new_r1 + 284u));
  StoreGuestU32Raw(base, obj + 408u, LoadGuestU32Raw(base, new_r1 + 292u));
  StoreGuestU32Raw(base, obj + 412u, LoadGuestU32Raw(base, new_r1 + 300u));
  StoreGuestU32Raw(base, obj + 416u, LoadGuestU32Raw(base, new_r1 + 308u));
  StoreGuestU32Raw(base, obj + 420u, LoadGuestU32Raw(base, new_r1 + 316u));

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = obj + 432u;
  ctx.r4.u64 = LoadGuestU32(base, new_r1 + 324u);
  ctx.r5.u64 = LoadGuestU32(base, new_r1 + 332u);
  ctx.lr = 0x822E0AC8u;
  sub_82245868(ctx, base);

  base[obj + 528u] = base[new_r1 + 343u];
  StoreGuestU32Raw(base, obj + 532u, LoadGuestU32Raw(base, new_r1 + 348u));

  const uint32_t p4 = LoadGuestU32(base, obj + 404u);
  const uint32_t n = LoadGuestU32(base, p4 + 41636u);
  if (n > 0u) {
    const uint32_t p8 = LoadGuestU32(base, obj + 408u);
    const bool overlap_obj = (p8 < obj + 412u) && (p8 + n > obj + 404u);
    const bool overlap_cnt = (p8 < p4 + 41640u) && (p8 + n > p4 + 41636u);
    if (!overlap_obj && !overlap_cnt && PlainGuestRange(p8, n)) [[likely]] {
      std::memset(base + p8, 0, n);
      banjo::hot::Card(base, p8, n);
    } else {
      for (uint32_t i = 0; i < n; ++i) {
        const uint32_t dst_p = LoadGuestU32(base, obj + 408u);
        base[dst_p + i] = 0u;
        banjo::hot::Card(base, dst_p + i, 1u);
        const uint32_t cur_p4 = LoadGuestU32(base, obj + 404u);
        if (i + 1u >= LoadGuestU32(base, cur_p4 + 41636u))
          break;
      }
    }
  }

  base[obj + 424u] = 0u;
  StoreGuestU32Raw(base, obj + 536u, 0u);
  banjo::hot::Card(base, obj + 400u, 140u);

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  ctx.r31.u64 = orig_r31;
  ctx.r3.u64 = obj;
}

// ---------------------------------------------------------------------------
// 11. sub_82670260: render-state dispatch loop + 64-bit dirty bitmask
//     10% of worker 6792! Exact match to app/generated/hot/n_82670260.h:
//     eliminates 22-register ctx spill/reload per sub_8266E6E0 call and
//     hoists descriptor pointers + batches dirty-bitmask updates.
// ---------------------------------------------------------------------------
namespace {

REX_EXTERN(__imp__sub_8266E6E0);
REX_EXTERN(__imp__sub_822A2AA0);
REX_EXTERN(__imp__sub_8265C720);
[[gnu::hot]] bool NativeSub8266E6E0Direct(PPCContext& ctx, uint8_t* __restrict base, uint32_t a0,
                                          uint32_t val_ea, uint32_t meta_ea, uint32_t slot_ea,
                                          uint32_t a2);

[[gnu::hot]] void NativeSub82670260Body(PPCContext& ctx, uint8_t* __restrict base, uint32_t a0,
                                        uint32_t desc, uint32_t a2, uint32_t count) {
  constexpr uint32_t kStateObj =
      static_cast<uint32_t>(int32_t(-2088697856)) + static_cast<uint32_t>(int32_t(-14312));
  constexpr uint32_t kCacheEa = kStateObj + 288u;
  constexpr uint32_t kMaskEa = kStateObj + 424u;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 160u;

  uint32_t arr_vals = LoadGuestU32(base, desc + 8u);
  uint32_t arr_meta = LoadGuestU32(base, desc + 12u);
  uint32_t arr_slots = LoadGuestU32(base, desc + 16u);

  uint64_t pending_or = 0ull;
  uint32_t min_cache = 0xFFFFFFFFu;
  uint32_t max_cache = 0u;
  bool dirty_any = false;
  bool stack_init = false;

  auto flush_dirty = [&]() {
    if (!dirty_any)
      return;
    const uint64_t cur_mask = LoadGuestU64(base, kMaskEa);
    StoreGuestU64(base, kMaskEa, cur_mask | pending_or);
    banjo::hot::Card(base, kMaskEa, 8u);
    if (min_cache < max_cache)
      banjo::hot::Card(base, kCacheEa + min_cache, max_cache - min_cache);
    pending_or = 0ull;
    min_cache = 0xFFFFFFFFu;
    max_cache = 0u;
    dirty_any = false;
  };

  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t off8 = i << 3;
    const uint32_t off16 = i << 4;
    const uint32_t meta_ea = arr_meta + off8;
    const uint32_t val_ea = arr_vals + off16;
    const uint32_t type = LoadGuestU32(base, meta_ea);

    if (type == 7u) {
      const uint32_t idx = LoadGuestU32(base, val_ea + 0u);
      const uint32_t new_raw = LoadGuestU32Raw(base, val_ea + 4u);
      const uint32_t cache_off = idx << 2;
      if (LoadGuestU32Raw(base, kCacheEa + cache_off) != new_raw) {
        StoreGuestU32Raw(base, kCacheEa + cache_off, new_raw);
        TrackRange(min_cache, max_cache, cache_off, 4u);
        const uint8_t sh = static_cast<uint8_t>(idx & 0x7Fu);
        if ((sh & 0x40u) == 0u)
          pending_or |= (1ull << sh);
        dirty_any = true;
      }
    } else {
      flush_dirty();
      if (!NativeSub8266E6E0Direct(ctx, base, a0, val_ea, meta_ea, arr_slots + off8, a2))
          [[unlikely]] {
        if (!stack_init) {
          StoreGuestU32(base, new_r1, orig_r1);
          stack_init = true;
        }
        ctx.r1.u32 = new_r1;
        ctx.r3.u64 = a0;
        ctx.r4.u64 = val_ea;
        ctx.r5.u64 = meta_ea;
        ctx.r6.u64 = arr_slots + off8;
        ctx.r7.u64 = a2;
        ctx.lr = 0x826702CCu;
        __imp__sub_8266E6E0(ctx, base);
      }
      arr_vals = LoadGuestU32(base, desc + 8u);
      arr_meta = LoadGuestU32(base, desc + 12u);
      arr_slots = LoadGuestU32(base, desc + 16u);
    }
  }

  flush_dirty();
  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
}

}  // namespace

REX_EXTERN(__imp__sub_82670260);
DSF_HOT_DECL(sub_82670260);
REX_HOOK_RAW(sub_82670260) {
  const uint32_t a0 = ctx.r3.u32;
  const uint32_t desc = ctx.r4.u32;
  const uint32_t a2 = ctx.r5.u32;
  if (!PlainGuestRange(desc, 20u)) [[unlikely]] {
    __imp__sub_82670260(ctx, base);
    return;
  }
  const uint32_t count = LoadGuestU32(base, desc + 4u);
  if (count == 0u)
    return;
  if (count > 0x01000000u) [[unlikely]] {
    __imp__sub_82670260(ctx, base);
    return;
  }
  NativeSub82670260Body(ctx, base, a0, desc, a2, count);
}

// ---------------------------------------------------------------------------
// 12. sub_824BB000: Wwise 4-channel FDN Reverb delay-line + Hadamard matrix
//     6.5% of Audio thread (XT@82450258)! Exact match to n_824BB000.h.
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot]] bool NativeSub824BB000Body(uint8_t* __restrict base, uint32_t state, uint32_t in_buf,
                                        uint32_t out0, uint32_t out1, uint32_t out2,
                                        uint32_t count) {
  if (!PlainGuestRange(state, 96u) || count > 65536u) [[unlikely]]
    return false;

  uint32_t pos[4] = {
      LoadGuestU32(base, state + 8u),
      LoadGuestU32(base, state + 20u),
      LoadGuestU32(base, state + 32u),
      LoadGuestU32(base, state + 44u),
  };
  float lp[4] = {
      LoadGuestF32(base, state + 48u),
      LoadGuestF32(base, state + 60u),
      LoadGuestF32(base, state + 72u),
      LoadGuestF32(base, state + 84u),
  };

  if (count != 0u) {
    const uint32_t len[4] = {
        LoadGuestU32(base, state + 0u),
        LoadGuestU32(base, state + 12u),
        LoadGuestU32(base, state + 24u),
        LoadGuestU32(base, state + 36u),
    };
    const uint32_t buf[4] = {
        LoadGuestU32(base, state + 4u),
        LoadGuestU32(base, state + 16u),
        LoadGuestU32(base, state + 28u),
        LoadGuestU32(base, state + 40u),
    };
    if (!PlainGuestRange(in_buf, count << 2) || !PlainGuestRange(out0, count << 2) ||
        !PlainGuestRange(out1, count << 2) || !PlainGuestRange(out2, count << 2)) [[unlikely]]
      return false;
    for (int i = 0; i < 4; ++i) {
      if (len[i] == 0u || pos[i] >= len[i] || len[i] > 0x01000000u ||
          !PlainGuestRange(buf[i], len[i] << 2)) [[unlikely]]
        return false;
    }

    const float b0[4] = {
        LoadGuestF32(base, state + 52u),
        LoadGuestF32(base, state + 64u),
        LoadGuestF32(base, state + 76u),
        LoadGuestF32(base, state + 88u),
    };
    const float a1[4] = {
        LoadGuestF32(base, state + 56u),
        LoadGuestF32(base, state + 68u),
        LoadGuestF32(base, state + 80u),
        LoadGuestF32(base, state + 92u),
    };
    constexpr uint32_t kFbScaleEa =
        static_cast<uint32_t>(int32_t(-2113601536)) + static_cast<uint32_t>(int32_t(-6032));
    const float fb_scale = LoadGuestF32(base, kFbScaleEa);

    uint32_t p0 = pos[0], p1 = pos[1], p2 = pos[2], p3 = pos[3];
    const uint32_t len0 = len[0], len1 = len[1], len2 = len[2], len3 = len[3];
    uint8_t* __restrict ptr0 = base + buf[0];
    uint8_t* __restrict ptr1 = base + buf[1];
    uint8_t* __restrict ptr2 = base + buf[2];
    uint8_t* __restrict ptr3 = base + buf[3];
    const uint8_t* __restrict in_ptr = base + in_buf;
    uint8_t* __restrict out0_ptr = base + out0;
    uint8_t* __restrict out1_ptr = base + out1;
    uint8_t* __restrict out2_ptr = base + out2;

#if defined(__aarch64__)
    const float32x4_t b0_v = vld1q_f32(b0);
    const float32x4_t a1_v = vld1q_f32(a1);
    float32x4_t lp_v = vld1q_f32(lp);

    for (uint32_t k = 0; k < count; ++k) {
      uint32_t raw_d[4];
      std::memcpy(&raw_d[0], ptr0 + (p0 << 2), 4);
      std::memcpy(&raw_d[1], ptr1 + (p1 << 2), 4);
      std::memcpy(&raw_d[2], ptr2 + (p2 << 2), 4);
      std::memcpy(&raw_d[3], ptr3 + (p3 << 2), 4);
      const float32x4_t d_v = vreinterpretq_f32_u8(vrev32q_u8(vreinterpretq_u8_u32(vld1q_u32(raw_d))));

      lp_v = vsubq_f32(vmulq_f32(b0_v, d_v), vmulq_f32(a1_v, lp_v));

      const float lp0 = vgetq_lane_f32(lp_v, 0);
      const float lp1 = vgetq_lane_f32(lp_v, 1);
      const float lp2 = vgetq_lane_f32(lp_v, 2);
      const float lp3 = vgetq_lane_f32(lp_v, 3);

      const float in_s = LoadGuestF32(in_ptr, k << 2);
      const float o0 = LoadGuestF32(out0_ptr, k << 2);
      const float o1 = LoadGuestF32(out1_ptr, k << 2);
      const float o2 = LoadGuestF32(out2_ptr, k << 2);

      const float f5_a = lp3 + lp2;
      const float f4_a = lp0 - lp1;
      const float f3_a = lp1 + lp0;
      const float f2_a = f5_a + lp1;
      const float f1_a = f4_a + lp2;
      const float f5_b = f3_a - lp2;
      const float f4_b = f4_a - lp2;
      const float f3_b = f2_a + lp0;
      const float f2_b = f1_a - lp3;
      const float f1_b = f5_b - lp3;
      const float fb = f3_b * fb_scale;

      StoreGuestF32(out0_ptr, k << 2, f2_b + o0);
      StoreGuestF32(out1_ptr, k << 2, f1_b + o1);
      StoreGuestF32(out2_ptr, k << 2, (f4_b + o2) + lp3);

      const float32x4_t rot_lp = vextq_f32(lp_v, lp_v, 1);
      const float32x4_t wb_v = vaddq_f32(vaddq_f32(rot_lp, vdupq_n_f32(fb)), vdupq_n_f32(in_s));
      uint32_t raw_wb[4];
      vst1q_u32(raw_wb, vreinterpretq_u32_u8(vrev32q_u8(vreinterpretq_u8_f32(wb_v))));
      std::memcpy(ptr0 + (p0 << 2), &raw_wb[0], 4);
      std::memcpy(ptr1 + (p1 << 2), &raw_wb[1], 4);
      std::memcpy(ptr2 + (p2 << 2), &raw_wb[2], 4);
      std::memcpy(ptr3 + (p3 << 2), &raw_wb[3], 4);

      if (++p0 == len0) p0 = 0u;
      if (++p1 == len1) p1 = 0u;
      if (++p2 == len2) p2 = 0u;
      if (++p3 == len3) p3 = 0u;
    }

    vst1q_f32(lp, lp_v);
#else
    float lp0 = lp[0], lp1 = lp[1], lp2 = lp[2], lp3 = lp[3];
    for (uint32_t k = 0; k < count; ++k) {
      const float d0 = LoadGuestF32(ptr0, p0 << 2);
      const float d1 = LoadGuestF32(ptr1, p1 << 2);
      const float d2 = LoadGuestF32(ptr2, p2 << 2);
      const float d3 = LoadGuestF32(ptr3, p3 << 2);

      lp0 = b0[0] * d0 - a1[0] * lp0;
      lp1 = b0[1] * d1 - a1[1] * lp1;
      lp2 = b0[2] * d2 - a1[2] * lp2;
      lp3 = b0[3] * d3 - a1[3] * lp3;

      const float in_s = LoadGuestF32(in_ptr, k << 2);
      const float o0 = LoadGuestF32(out0_ptr, k << 2);
      const float o1 = LoadGuestF32(out1_ptr, k << 2);
      const float o2 = LoadGuestF32(out2_ptr, k << 2);

      const float f5_a = lp3 + lp2;
      const float f4_a = lp0 - lp1;
      const float f3_a = lp1 + lp0;
      const float f2_a = f5_a + lp1;
      const float f1_a = f4_a + lp2;
      const float f5_b = f3_a - lp2;
      const float f4_b = f4_a - lp2;
      const float f3_b = f2_a + lp0;
      const float f2_b = f1_a - lp3;
      const float f1_b = f5_b - lp3;
      const float fb = f3_b * fb_scale;

      StoreGuestF32(out0_ptr, k << 2, f2_b + o0);
      StoreGuestF32(out1_ptr, k << 2, f1_b + o1);
      StoreGuestF32(out2_ptr, k << 2, (f4_b + o2) + lp3);

      StoreGuestF32(ptr0, p0 << 2, (lp1 + fb) + in_s);
      StoreGuestF32(ptr1, p1 << 2, (lp2 + fb) + in_s);
      StoreGuestF32(ptr2, p2 << 2, (lp3 + fb) + in_s);
      StoreGuestF32(ptr3, p3 << 2, (lp0 + fb) + in_s);

      if (++p0 == len0) p0 = 0u;
      if (++p1 == len1) p1 = 0u;
      if (++p2 == len2) p2 = 0u;
      if (++p3 == len3) p3 = 0u;
    }

    lp[0] = lp0;
    lp[1] = lp1;
    lp[2] = lp2;
    lp[3] = lp3;
#endif
    pos[0] = p0;
    pos[1] = p1;
    pos[2] = p2;
    pos[3] = p3;

    banjo::hot::Card(base, out0, count << 2);
    banjo::hot::Card(base, out1, count << 2);
    banjo::hot::Card(base, out2, count << 2);
    for (int i = 0; i < 4; ++i)
      banjo::hot::Card(base, buf[i], len[i] << 2);
  }

  StoreGuestU32(base, state + 8u, pos[0]);
  StoreGuestU32(base, state + 20u, pos[1]);
  StoreGuestU32(base, state + 32u, pos[2]);
  StoreGuestU32(base, state + 44u, pos[3]);

  constexpr uint32_t kDcEa =
      static_cast<uint32_t>(int32_t(-2113732608)) + static_cast<uint32_t>(int32_t(-9996));
  const float dc = LoadGuestF32(base, kDcEa);
  StoreGuestF32(base, state + 48u, (lp[0] + dc) - dc);
  StoreGuestF32(base, state + 60u, (lp[1] + dc) - dc);
  StoreGuestF32(base, state + 72u, (lp[2] + dc) - dc);
  StoreGuestF32(base, state + 84u, (lp[3] + dc) - dc);
  banjo::hot::Card(base, state, 96u);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_824BB000);
DSF_HOT_DECL(sub_824BB000);
REX_HOOK_RAW(sub_824BB000) {
  if (!NativeSub824BB000Body(base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32, ctx.r7.u32,
                             ctx.r8.u32)) [[unlikely]] {
    __imp__sub_824BB000(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 13. sub_824C5370: 4x oversampled wavetable oscillator + 3x cascaded biquads
//     4.8% of Audio thread (XT@82450258), previously unlocalized!
//     Eliminates 48x REX_STORE_U32_C per output sample (exact match to
//     renut_recomp.74.cpp:14144-14704).
// ---------------------------------------------------------------------------
namespace {

struct BiquadState {
  float b0, b1, b2, a1, a2;
  float x1, x2, y1, y2;

  [[gnu::always_inline]] inline void Load(const uint8_t* base, uint32_t ea) {
    b0 = LoadGuestF32(base, ea + 0u);
    b1 = LoadGuestF32(base, ea + 4u);
    b2 = LoadGuestF32(base, ea + 8u);
    a1 = LoadGuestF32(base, ea + 12u);
    a2 = LoadGuestF32(base, ea + 16u);
    x1 = LoadGuestF32(base, ea + 20u);
    x2 = LoadGuestF32(base, ea + 24u);
    y1 = LoadGuestF32(base, ea + 28u);
    y2 = LoadGuestF32(base, ea + 32u);
  }

  [[gnu::always_inline]] inline void StoreState(uint8_t* base, uint32_t ea) const {
    StoreGuestF32(base, ea + 20u, x1);
    StoreGuestF32(base, ea + 24u, x2);
    StoreGuestF32(base, ea + 28u, y1);
    StoreGuestF32(base, ea + 32u, y2);
  }

  [[gnu::always_inline]] inline float Step(float x) {
    const float y = (b0 * x + b1 * x1 + b2 * x2) - (a1 * y1 + a2 * y2);
    x2 = x1;
    x1 = x;
    y2 = y1;
    y1 = y;
    return y;
  }
};

[[gnu::hot]] bool NativeSub824C5370Body(PPCContext& ctx, uint8_t* __restrict base, uint32_t obj,
                                        uint32_t out_buf, uint32_t num_samples) {
  if (!PlainGuestRange(obj, 336u) || num_samples > 65536u ||
      (num_samples != 0u && !PlainGuestRange(out_buf, num_samples << 2))) [[unlikely]]
    return false;

  const uint32_t p300 = LoadGuestU32(base, obj + 300u);
  const uint32_t wt_ea = LoadGuestU32(base, obj + 128u);
  if (!PlainGuestRange(p300, 12u) || (num_samples != 0u && !PlainGuestRange(wt_ea, 512u << 2)))
      [[unlikely]]
    return false;

  constexpr uint32_t kC_82000B20 =
      static_cast<uint32_t>(int32_t(-2113929216)) + static_cast<uint32_t>(int32_t(2848));
  constexpr uint32_t kC_82000B2C =
      static_cast<uint32_t>(int32_t(-2113929216)) + static_cast<uint32_t>(int32_t(2860));
  constexpr uint32_t kC_82011358 =
      static_cast<uint32_t>(int32_t(-2113863680)) + static_cast<uint32_t>(int32_t(4952));
  constexpr uint32_t kC_8202C258 =
      static_cast<uint32_t>(int32_t(-2113732608)) + static_cast<uint32_t>(int32_t(-15784));
  constexpr uint32_t kC_82048230 =
      static_cast<uint32_t>(int32_t(-2113601536)) + static_cast<uint32_t>(int32_t(-32208));
  constexpr uint32_t kC_8204EE18 =
      static_cast<uint32_t>(int32_t(-2113601536)) + static_cast<uint32_t>(int32_t(-4584));

  const float p300_4 = LoadGuestF32(base, p300 + 4u);
  const float p300_8 = LoadGuestF32(base, p300 + 8u);
  const float c_mul = LoadGuestF32(base, kC_82000B2C);

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 144u;
  StoreGuestU32(base, new_r1, orig_r1);

  ctx.r1.u32 = new_r1;
  ctx.f1.u64 = LoadGuestU64(base, kC_82011358);
  ctx.f2.f64 = static_cast<double>(p300_4 * c_mul);
  ctx.lr = 0x824C53B4u;
  __imp__sub_825BD168(ctx, base);
  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;

  const float ramp_target = static_cast<float>(ctx.f1.f64);
  float ramp_cur = LoadGuestF32(base, obj + 320u);
  float ramp_step_abs = LoadGuestF32(base, obj + 308u);
  const float zero_c = LoadGuestF32(base, kC_82000B20);

  const float diff = ramp_target - ramp_cur;
  const double steps_d = static_cast<double>(std::fabs(diff) / ramp_step_abs);
  int64_t ramp_steps64;
  if (std::isnan(steps_d)) {
    ramp_steps64 = static_cast<int64_t>(0x8000000000000000ULL);
  } else if (steps_d >= 9223372036854775808.0) {
    ramp_steps64 = std::numeric_limits<int64_t>::max();
  } else {
    ramp_steps64 = static_cast<int64_t>(steps_d);
  }
  const uint32_t ramp_len = static_cast<uint32_t>(ramp_steps64);
  const float ramp_step = (diff > zero_c) ? ramp_step_abs : -ramp_step_abs;
  uint32_t ramp_pos = 0u;

  StoreGuestF32(base, obj + 312u, ramp_step);
  StoreGuestF32(base, obj + 316u, ramp_target);
  StoreGuestU32(base, obj + 324u, 0u);
  StoreGuestU32(base, obj + 328u, ramp_len);

  const float wrap_c = LoadGuestF32(base, kC_82048230);
  const float min_f = LoadGuestF32(base, kC_8202C258);
  float freq = LoadGuestF32(base, obj + 40u) + p300_8;
  if (freq < min_f) {
    freq = min_f;
  } else {
    const float max_f = LoadGuestF32(base, obj + 44u);
    if (!(freq < max_f))
      freq = max_f - wrap_c;
  }

  const float sr_scale = LoadGuestF32(base, kC_8204EE18);
  const float sr_div = LoadGuestF32(base, obj + 76u);
  const float inc_f = (freq * sr_scale) / sr_div;
  StoreGuestF32(base, obj + 36u, inc_f);

  int64_t inc_i64;
  if (std::isnan(inc_f)) {
    inc_i64 = static_cast<int64_t>(0x8000000000000000ULL);
  } else if (static_cast<double>(inc_f) >= 9223372036854775808.0) {
    inc_i64 = std::numeric_limits<int64_t>::max();
  } else {
    inc_i64 = static_cast<int64_t>(static_cast<double>(inc_f));
  }
  const uint32_t step_int = static_cast<uint32_t>(inc_i64);
  const float step_frac = inc_f - static_cast<float>(static_cast<double>(static_cast<uint64_t>(step_int)));

  if (num_samples != 0u) {
    uint32_t phase_int = LoadGuestU32(base, obj + 28u);
    float phase_frac = LoadGuestF32(base, obj + 32u);
    uint16_t env_idx = LoadGuestU16(base, obj + 96u);
    uint32_t env_cnt = LoadGuestU32(base, obj + 116u);
    float env_val = LoadGuestF32(base, obj + 120u);
    uint32_t cycle_pos = LoadGuestU32(base, obj + 16u);
    const uint32_t cycle_len = LoadGuestU32(base, obj + 24u);

    BiquadState bq0, bq1, bq2;
    bq0.Load(base, obj + 192u);
    bq1.Load(base, obj + 228u);
    bq2.Load(base, obj + 264u);

    for (uint32_t s = 0; s < num_samples; ++s) {
      float y = 0.0f;
      for (int sub = 0; sub < 4; ++sub) {
        const uint32_t i0 = phase_int & 0x1FFu;
        const uint32_t i1 = (i0 + 1u) & 0x1FFu;
        const float w0 = LoadGuestF32(base, wt_ea + (i0 << 2));
        const float w1 = LoadGuestF32(base, wt_ea + (i1 << 2));
        const float osc = (w1 - w0) * phase_frac + w0;

        phase_int += step_int;
        phase_frac += step_frac;
        if (phase_frac > wrap_c) {
          ++phase_int;
          phase_frac -= wrap_c;
        }
        phase_int &= 0x1FFu;

        y = bq2.Step(bq1.Step(bq0.Step(osc)));
      }

      const uint32_t env_thresh = LoadGuestU32(base, obj + ((static_cast<uint32_t>(env_idx) + 25u) << 2));
      if (env_cnt >= env_thresh) {
        ++env_idx;
        env_cnt = 0u;
      }
      const float env_delta = LoadGuestF32(base, obj + ((static_cast<uint32_t>(env_idx) + 20u) << 2));
      ++env_cnt;
      env_val += env_delta;
      y *= env_val;

      if (ramp_pos >= ramp_len) {
        ramp_cur = ramp_target;
      } else {
        ramp_cur += ramp_step;
        ++ramp_pos;
      }

      StoreGuestF32(base, out_buf + (s << 2), ramp_cur * y);

      ++cycle_pos;
      if (cycle_pos >= cycle_len) {
        cycle_pos = 0u;
        env_idx = 0u;
        env_cnt = 0u;
      }
    }

    StoreGuestU32(base, obj + 16u, cycle_pos);
    StoreGuestU32(base, obj + 28u, phase_int);
    StoreGuestF32(base, obj + 32u, phase_frac);
    StoreGuestU16(base, obj + 96u, env_idx);
    StoreGuestU32(base, obj + 116u, env_cnt);
    StoreGuestF32(base, obj + 120u, env_val);
    StoreGuestF32(base, obj + 320u, ramp_cur);
    StoreGuestU32(base, obj + 324u, ramp_pos);
    bq0.StoreState(base, obj + 192u);
    bq1.StoreState(base, obj + 228u);
    bq2.StoreState(base, obj + 264u);

    banjo::hot::Card(base, out_buf, num_samples << 2);
  }

  StoreGuestU32(base, obj + 12u, LoadGuestU32(base, obj + 12u) + num_samples);
  banjo::hot::Card(base, obj, 336u);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_824C5370);
DSF_HOT_DECL(sub_824C5370);
REX_HOOK_RAW(sub_824C5370) {
  if (!NativeSub824C5370Body(ctx, base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32)) [[unlikely]] {
    __imp__sub_824C5370(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 13. sub_8267BA68 / sub_8267B8D0 (closest point) &
//     sub_8267B138 / sub_8267B6E0 (ray-segment intersection)
//     2D XZ road/collision BSP tree queries that dominate the 3 XT@82689580#B47
//     physics workers during city driving dips (175.7% combined CPU spike).
//     Original PPC VMX executes 18x REX_BSWAP128, 8x REX_CARD, 11x vperm, and
//     59 live VMX registers per 8-byte tree node; native C++ keeps state in
//     scalar FP registers and writes outputs once on exit only when improved.
// ---------------------------------------------------------------------------
namespace {

[[gnu::always_inline]] inline void StoreGuestVec4(uint8_t* base, uint32_t ea,
                                                  float x, float y, float z, float w) {
  StoreGuestF32(base, ea + 0u, x);
  StoreGuestF32(base, ea + 4u, y);
  StoreGuestF32(base, ea + 8u, z);
  StoreGuestF32(base, ea + 12u, w);
}

[[gnu::always_inline]] inline void StoreGuestSplatF32(uint8_t* base, uint32_t ea, float val) {
  uint32_t bits;
  std::memcpy(&bits, &val, 4);
  const uint32_t raw = __builtin_bswap32(bits);
  StoreGuestU32Raw(base, ea + 0u, raw);
  StoreGuestU32Raw(base, ea + 4u, raw);
  StoreGuestU32Raw(base, ea + 8u, raw);
  StoreGuestU32Raw(base, ea + 12u, raw);
}

[[gnu::always_inline]] inline bool IsSplattedVec4(const uint8_t* base, uint32_t ea, float& out_val) {
  const uint32_t r0 = LoadGuestU32Raw(base, ea + 0u);
  const uint32_t r1 = LoadGuestU32Raw(base, ea + 4u);
  const uint32_t r2 = LoadGuestU32Raw(base, ea + 8u);
  const uint32_t r3 = LoadGuestU32Raw(base, ea + 12u);
  if (r0 != r1 || r0 != r2 || r0 != r3) [[unlikely]]
    return false;
  const uint32_t bits = __builtin_bswap32(r0);
  std::memcpy(&out_val, &bits, 4);
  return true;
}

[[gnu::always_inline]] inline bool IsSplattedReg(const PPCVRegister& v) {
  return v.u32[0] == v.u32[1] && v.u32[0] == v.u32[2] && v.u32[0] == v.u32[3];
}

struct Closest2DState {
  float best_d2;
  float best_t_raw;
  float cx, cz;
  float p0x, p0z, p1x, p1z;
  float e0x, e0z, e1x, e1z;
  uint32_t payload_id;
  bool updated;
};

[[gnu::always_inline]] inline void EvalClosest2DNode(const uint8_t* __restrict verts,
                                                     const uint8_t* __restrict node,
                                                     uint32_t filter_mask,
                                                     float qx, float qz, float qy2_qw2,
                                                     uint32_t payload_id,
                                                     Closest2DState& st) {
  if ((filter_mask & static_cast<uint32_t>(node[0])) != 0u)
    return;

  const uint8_t* __restrict va = verts + (static_cast<uint32_t>(node[1]) << 4);
  const uint8_t* __restrict vb = verts + (static_cast<uint32_t>(node[2]) << 4);

  float p0x, p0z, p1x, p1z;
  LoadGuestF32x2(va, p0x, p0z);
  LoadGuestF32x2(vb, p1x, p1z);

  const float dx = p1x - p0x;
  const float dz = p1z - p0z;
  const float dd = dx * dx + dz * dz;
  if (!(dd > 0.0f)) [[unlikely]]
    return;

  const float vd = (qx - p0x) * dx + (qz - p0z) * dz;
  float cx, cz, t_raw;
  if (vd <= 0.0f) {
    cx = p0x;
    cz = p0z;
    const float rx = qx - cx;
    const float rz = qz - cz;
    const float d2 = rx * rx + rz * rz + qy2_qw2;
    if (!(d2 < st.best_d2))
      return;
    t_raw = vd / dd;
    st.best_d2 = d2;
  } else if (vd >= dd) {
    cx = p1x;
    cz = p1z;
    const float rx = qx - cx;
    const float rz = qz - cz;
    const float d2 = rx * rx + rz * rz + qy2_qw2;
    if (!(d2 < st.best_d2))
      return;
    t_raw = vd / dd;
    st.best_d2 = d2;
  } else {
    t_raw = vd / dd;
    cx = p0x + dx * t_raw;
    cz = p0z + dz * t_raw;
    const float rx = qx - cx;
    const float rz = qz - cz;
    const float d2 = rx * rx + rz * rz + qy2_qw2;
    if (!(d2 < st.best_d2))
      return;
    st.best_d2 = d2;
  }

  st.best_t_raw = t_raw;
  st.cx = cx;
  st.cz = cz;
  st.p0x = p0x;
  st.p0z = p0z;
  st.p1x = p1x;
  st.p1z = p1z;
  LoadGuestF32x2(va + 8u, st.e0x, st.e0z);
  LoadGuestF32x2(vb + 8u, st.e1x, st.e1z);
  st.payload_id = payload_id;
  st.updated = true;
}

[[gnu::always_inline]] inline bool RunClosest2DTree(const uint8_t* __restrict base,
                                                    uint32_t root_ea,
                                                    uint32_t verts_ea,
                                                    uint32_t filter_mask,
                                                    float qx, float qz, float qw, float qy2_qw2,
                                                    uint32_t payload_id,
                                                    Closest2DState& st) {
  const uint8_t* __restrict verts = base + (verts_ea & ~0xFu);
  const uint8_t* root_node = base + root_ea;
  EvalClosest2DNode(verts, root_node, filter_mask, qx, qz, qy2_qw2, payload_id, st);

  uint32_t stk[2][64];
  int top[2] = {0, 0};
  const uint32_t rc0 = root_node[5];
  const uint32_t rc1 = root_node[6];
  if (rc0 != 255u) stk[0][top[0]++] = root_ea + (rc0 << 3);
  if (rc1 != 255u) stk[1][top[1]++] = root_ea + (rc1 << 3);
  if (top[0] == 0 && top[1] == 0)
    return true;

  int q = (top[0] != 0) ? 0 : 1;
  for (;;) {
    const uint32_t node_ea = stk[q][--top[q]];
    const uint8_t* node = base + node_ea;
    const uint32_t b0 = node[0];

    EvalClosest2DNode(verts, node, filter_mask, qx, qz, qy2_qw2, payload_id, st);

    const uint32_t c0 = node[5];
    const uint32_t c1 = node[6];
    if (c0 != 255u || c1 != 255u) {
      const bool is_z = (b0 & 1u) != 0u;
      const uint32_t coord_off = is_z ? 4u : 0u;
      const float q_axis = is_z ? qz : qx;

      if (c0 != 255u) {
        const float v3_coord = LoadGuestF32(verts, (static_cast<uint32_t>(node[3]) << 4) + coord_off);
        const float d_left = v3_coord * qw - q_axis;
        if (d_left < 0.0f || d_left * d_left < st.best_d2) {
          if (top[q] >= 62) [[unlikely]]
            return false;
          const uint32_t child_ea = root_ea + (c0 << 3);
          __builtin_prefetch(base + child_ea, 0, 3);
          stk[q][top[q]++] = child_ea;
        }
      }
      if (c1 != 255u) {
        const float v4_coord = LoadGuestF32(verts, (static_cast<uint32_t>(node[4]) << 4) + coord_off);
        const float d_right = q_axis - v4_coord * qw;
        if (d_right < 0.0f || d_right * d_right < st.best_d2) {
          if (top[q] >= 62) [[unlikely]]
            return false;
          const uint32_t child_ea = root_ea + (c1 << 3);
          __builtin_prefetch(base + child_ea, 0, 3);
          stk[q][top[q]++] = child_ea;
        }
      }
    }

    q ^= 1;
    if (top[q] == 0) {
      q ^= 1;
      if (top[q] == 0)
        break;
    }
  }
  return true;
}

[[gnu::always_inline]] inline void RunClosest2DLinear(const uint8_t* __restrict base,
                                                      uint32_t root_ea,
                                                      uint32_t verts_ea,
                                                      uint32_t count,
                                                      uint32_t filter_mask,
                                                      float qx, float qz, float qy2_qw2,
                                                      uint32_t payload_id,
                                                      Closest2DState& st) {
  const uint8_t* __restrict verts = base + (verts_ea & ~0xFu);
  const uint8_t* node = base + root_ea;
  for (uint32_t i = 0; i < count; ++i, node += 8) {
    EvalClosest2DNode(verts, node, filter_mask, qx, qz, qy2_qw2, payload_id, st);
  }
}

[[gnu::always_inline]] inline void FlushClosest2DOutputs(uint8_t* __restrict base,
                                                         const Closest2DState& st,
                                                         const PPCVRegister& payload,
                                                         uint32_t out_best_d2_ea,
                                                         uint32_t out_closest_ea,
                                                         uint32_t out_t_raw_ea,
                                                         uint32_t out_seg_a_ea,
                                                         uint32_t out_seg_b_ea,
                                                         uint32_t out_ext_a_ea,
                                                         uint32_t out_ext_b_ea,
                                                         uint32_t out_payload_ea) {
  StoreGuestVec4(base, out_ext_b_ea, st.e1x, 0.0f, st.e1z, 0.0f);
  StoreGuestU32(base, out_payload_ea + 0u, payload.u32[3]);
  StoreGuestU32(base, out_payload_ea + 4u, payload.u32[2]);
  StoreGuestU32(base, out_payload_ea + 8u, payload.u32[1]);
  StoreGuestU32(base, out_payload_ea + 12u, payload.u32[0]);
  StoreGuestVec4(base, out_ext_a_ea, st.e0x, 0.0f, st.e0z, 0.0f);
  StoreGuestVec4(base, out_seg_b_ea, st.p1x, 0.0f, st.p1z, 1.0f);
  StoreGuestVec4(base, out_seg_a_ea, st.p0x, 0.0f, st.p0z, 1.0f);
  StoreGuestSplatF32(base, out_t_raw_ea, st.best_t_raw);
  StoreGuestSplatF32(base, out_best_d2_ea, st.best_d2);
  StoreGuestVec4(base, out_closest_ea, st.cx, 0.0f, st.cz, 1.0f);

  banjo::hot::Card(base, out_ext_b_ea, 16u);
  banjo::hot::Card(base, out_payload_ea, 16u);
  banjo::hot::Card(base, out_ext_a_ea, 16u);
  banjo::hot::Card(base, out_seg_b_ea, 16u);
  banjo::hot::Card(base, out_seg_a_ea, 16u);
  banjo::hot::Card(base, out_t_raw_ea, 16u);
  banjo::hot::Card(base, out_best_d2_ea, 16u);
  banjo::hot::Card(base, out_closest_ea, 16u);
}

[[gnu::hot]] bool NativeSub8267BA68Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t tree_ea = ctx.r3.u32;
  const uint32_t mesh_ea = ctx.r4.u32;
  const uint32_t sp = ctx.r1.u32;
  if (!PlainGuestRange(tree_ea, 32u) || !PlainGuestRange(mesh_ea, 48u) ||
      !PlainGuestRange(sp + 132u, 16u) || !IsSplattedReg(ctx.v2)) [[unlikely]] {
    return false;
  }

  const uint32_t out_best_d2_ea = LoadGuestU32(base, sp + 132u) & ~0xFu;
  const uint32_t out_closest_ea = LoadGuestU32(base, sp + 140u) & ~0xFu;
  const uint32_t out_payload_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_seg_a_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_seg_b_ea = ctx.r7.u32 & ~0xFu;
  const uint32_t out_ext_a_ea = ctx.r8.u32 & ~0xFu;
  const uint32_t out_ext_b_ea = ctx.r9.u32 & ~0xFu;
  const uint32_t out_t_raw_ea = ctx.r10.u32 & ~0xFu;

  if (!PlainGuestRange(out_best_d2_ea, 16u) || !PlainGuestRange(out_closest_ea, 16u) ||
      !PlainGuestRange(out_payload_ea, 16u) || !PlainGuestRange(out_seg_a_ea, 16u) ||
      !PlainGuestRange(out_seg_b_ea, 16u) || !PlainGuestRange(out_ext_a_ea, 16u) ||
      !PlainGuestRange(out_ext_b_ea, 16u) || !PlainGuestRange(out_t_raw_ea, 16u)) [[unlikely]] {
    return false;
  }
  if (out_best_d2_ea == out_closest_ea || out_best_d2_ea == out_payload_ea ||
      out_best_d2_ea == out_seg_a_ea || out_best_d2_ea == out_seg_b_ea ||
      out_best_d2_ea == out_ext_a_ea || out_best_d2_ea == out_ext_b_ea ||
      out_best_d2_ea == out_t_raw_ea) [[unlikely]] {
    return false;
  }

  float init_best_d2 = 0.0f;
  if (!IsSplattedVec4(base, out_best_d2_ea, init_best_d2)) [[unlikely]]
    return false;

  const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
  const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
  if (!PlainGuestRange(root_ea, 2048u) || !PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
    return false;

  const float qx = ctx.v1.f32[3];
  const float qy = ctx.v1.f32[2];
  const float qz = ctx.v1.f32[1];
  const float qw = ctx.v1.f32[0];
  const float qy2_qw2 = qy * qy + (qw - 1.0f) * (qw - 1.0f);
  const uint32_t filter_mask = ctx.v2.u32[0];

  Closest2DState st{};
  st.best_d2 = init_best_d2;
  st.updated = false;

  if (!RunClosest2DTree(base, root_ea, verts_ea, filter_mask, qx, qz, qw, qy2_qw2, 0u, st)) [[unlikely]]
    return false;

  if (st.updated) {
    FlushClosest2DOutputs(base, st, ctx.v3, out_best_d2_ea, out_closest_ea, out_t_raw_ea,
                          out_seg_a_ea, out_seg_b_ea, out_ext_a_ea, out_ext_b_ea, out_payload_ea);
  }
  return true;
}

[[gnu::hot]] bool NativeSub8267B8D0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t tree_ea = ctx.r3.u32;
  const uint32_t mesh_ea = ctx.r4.u32;
  const uint32_t sp = ctx.r1.u32;
  if (!PlainGuestRange(tree_ea, 32u) || !PlainGuestRange(mesh_ea, 48u) ||
      !PlainGuestRange(sp + 132u, 16u) || !IsSplattedReg(ctx.v2)) [[unlikely]] {
    return false;
  }

  const uint32_t count = base[tree_ea + 28u];
  if (count == 0u)
    return true;

  const uint32_t out_best_d2_ea = LoadGuestU32(base, sp + 132u) & ~0xFu;
  const uint32_t out_closest_ea = LoadGuestU32(base, sp + 140u) & ~0xFu;
  const uint32_t out_payload_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_seg_a_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_seg_b_ea = ctx.r7.u32 & ~0xFu;
  const uint32_t out_ext_a_ea = ctx.r8.u32 & ~0xFu;
  const uint32_t out_ext_b_ea = ctx.r9.u32 & ~0xFu;
  const uint32_t out_t_raw_ea = ctx.r10.u32 & ~0xFu;

  if (!PlainGuestRange(out_best_d2_ea, 16u) || !PlainGuestRange(out_closest_ea, 16u) ||
      !PlainGuestRange(out_payload_ea, 16u) || !PlainGuestRange(out_seg_a_ea, 16u) ||
      !PlainGuestRange(out_seg_b_ea, 16u) || !PlainGuestRange(out_ext_a_ea, 16u) ||
      !PlainGuestRange(out_ext_b_ea, 16u) || !PlainGuestRange(out_t_raw_ea, 16u)) [[unlikely]] {
    return false;
  }
  if (out_best_d2_ea == out_closest_ea || out_best_d2_ea == out_payload_ea ||
      out_best_d2_ea == out_seg_a_ea || out_best_d2_ea == out_seg_b_ea ||
      out_best_d2_ea == out_ext_a_ea || out_best_d2_ea == out_ext_b_ea ||
      out_best_d2_ea == out_t_raw_ea) [[unlikely]] {
    return false;
  }

  float init_best_d2 = 0.0f;
  if (!IsSplattedVec4(base, out_best_d2_ea, init_best_d2)) [[unlikely]]
    return false;

  const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
  const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
  if (!PlainGuestRange(root_ea, count << 3) || !PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
    return false;

  const float qx = ctx.v1.f32[3];
  const float qy = ctx.v1.f32[2];
  const float qz = ctx.v1.f32[1];
  const float qw = ctx.v1.f32[0];
  const float qy2_qw2 = qy * qy + (qw - 1.0f) * (qw - 1.0f);
  const uint32_t filter_mask = ctx.v2.u32[0];

  Closest2DState st{};
  st.best_d2 = init_best_d2;
  st.updated = false;

  RunClosest2DLinear(base, root_ea, verts_ea, count, filter_mask, qx, qz, qy2_qw2, 0u, st);

  if (st.updated) {
    FlushClosest2DOutputs(base, st, ctx.v3, out_best_d2_ea, out_closest_ea, out_t_raw_ea,
                          out_seg_a_ea, out_seg_b_ea, out_ext_a_ea, out_ext_b_ea, out_payload_ea);
  }
  return true;
}

[[gnu::always_inline]] inline bool RunClosestRoadQueryCore(
    PPCContext& ctx, uint8_t* __restrict base, uint32_t sector_cache_ea, uint32_t inout_id_ea,
    float qx, float qy, float qz, float qw, uint32_t filter_mask,
    Closest2DState& st, bool& out_inside, float& out_nx, float& out_nz, float& out_nd) {
  const uint32_t orig_r3 = ctx.r3.u32;
  const uint64_t orig_r4 = ctx.r4.u64;
  const uint64_t orig_r5 = ctx.r5.u64;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t key = LoadGuestU16(base, inout_id_ea);
  const float flt_max = LoadGuestF32(base, 0x82B15F20u);
  const float qy2_qw2 = qy * qy + (qw - 1.0f) * (qw - 1.0f);

  st = Closest2DState{};
  st.best_d2 = flt_max;
  st.best_t_raw = 0.0f;
  st.payload_id = key;
  st.updated = false;

  for (uint32_t i = 0; i < 4u; ++i) {
    const uint32_t mesh_ea = LoadGuestU32(base, sector_cache_ea + (i << 3));
    if (mesh_ea == 0u)
      continue;
    if (!PlainGuestRange(mesh_ea, 48u)) [[unlikely]]
      return false;

    const uint32_t slot_ea = sector_cache_ea + i * 1168u;
    uint32_t rec_ea;
    if (LoadGuestU16(base, slot_ea + 1184u) == key) [[likely]] {
      rec_ea = slot_ea + 32u;
    } else {
      ctx.r3.u64 = sector_cache_ea;
      ctx.r4.u64 = i;
      ctx.r5.u64 = key;
      ctx.lr = 0x8267FA74u;
      __imp__sub_8267D950(ctx, base);
      rec_ea = ctx.r3.u32;
      ctx.r3.u64 = orig_r3;
      ctx.r4.u64 = orig_r4;
      ctx.r5.u64 = orig_r5;
      ctx.lr = orig_lr;
    }
    if (!PlainGuestRange(rec_ea, 1168u)) [[unlikely]]
      return false;

    const uint32_t num_trees = base[rec_ea + 1154u];
    if (num_trees == 0u)
      continue;

    const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
    if (!PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
      return false;

    float cached_best_d2 = -1.0f;
    float cached_best_d = 0.0f;
    bool run_cur = true;
    for (uint32_t j = 0; j < num_trees; ++j) {
      bool run_next = true;
      if (j + 1u < num_trees) {
        const uint32_t c_ea = (rec_ea + 16u + (j << 4)) & ~0xFu;
        const uint32_t r_ea = (rec_ea + 528u + (j << 4)) & ~0xFu;
        float cx, cy, cz, cw, rx, ry, rz, rw;
        LoadGuestF32x2(base + c_ea, cx, cy);
        LoadGuestF32x2(base + c_ea + 8u, cz, cw);
        LoadGuestF32x2(base + r_ea, rx, ry);
        LoadGuestF32x2(base + r_ea + 8u, rz, rw);
        const float dcx = qx - cx;
        const float dcy = qy - cy;
        const float dcz = qz - cz;
        const float dcw = qw - cw;
        const float dist2 = dcx * dcx + dcy * dcy + dcz * dcz + dcw * dcw;
        if (dist2 > rx * rx) {
          if (rx == ry && rx == rz && rx == rw && rx >= 0.0f) [[likely]] {
            if (st.best_d2 < flt_max) {
              if (st.best_d2 != cached_best_d2) {
                cached_best_d2 = st.best_d2;
                cached_best_d = std::sqrt(st.best_d2);
              }
              const float lim = rx + cached_best_d;
              if (dist2 > lim * lim)
                run_next = false;
            }
          } else {
            const float inv_d = 1.0f / std::sqrt(dist2);
            const float px = (cx + dcx * inv_d * rx) - qx;
            const float py = (cy + dcy * inv_d * ry) - qy;
            const float pz = (cz + dcz * inv_d * rz) - qz;
            const float pw = (cw + dcw * inv_d * rw) - qw;
            const float surf_d2 = px * px + py * py + pz * pz + pw * pw;
            if (surf_d2 > st.best_d2)
              run_next = false;
          }
        }
      }

      if (run_cur) {
        const uint32_t tree_ea = LoadGuestU32(base, rec_ea + 1024u + (j << 2));
        if (!PlainGuestRange(tree_ea, 32u)) [[unlikely]]
          return false;
        const uint32_t tree_id = LoadGuestU16(base, tree_ea + 26u);
        const uint32_t tree_cnt = base[tree_ea + 28u];
        const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
        if (tree_cnt > 4u) {
          if (!PlainGuestRange(root_ea, 2048u)) [[unlikely]]
            return false;
          if (!RunClosest2DTree(base, root_ea, verts_ea, filter_mask, qx, qz, qw, qy2_qw2, tree_id, st)) [[unlikely]]
            return false;
        } else if (tree_cnt > 0u) {
          if (!PlainGuestRange(root_ea, tree_cnt << 3)) [[unlikely]]
            return false;
          RunClosest2DLinear(base, root_ea, verts_ea, tree_cnt, filter_mask, qx, qz, qy2_qw2, tree_id, st);
        }
      }
      run_cur = run_next;
    }
  }

  if (st.updated) {
    if (st.best_t_raw > 1.0f) {
      out_nx = st.e1x;
      out_nz = st.e1z;
      out_nd = -(out_nx * st.p1x + out_nz * st.p1z);
    } else if (st.best_t_raw < 0.0f) {
      out_nx = st.e0x;
      out_nz = st.e0z;
      out_nd = -(out_nx * st.p0x + out_nz * st.p0z);
    } else {
      out_nx = st.p1z - st.p0z;
      out_nz = -(st.p1x - st.p0x);
      out_nd = -(out_nx * st.p0x + out_nz * st.p0z);
    }
    const float side = out_nx * qx + out_nz * qz + out_nd * qw;
    out_inside = (side > 0.0f);
  } else {
    out_nx = 0.0f;
    out_nz = 0.0f;
    out_nd = 0.0f;
    out_inside = false;
  }
  return true;
}

[[gnu::hot]] bool NativeSub8267F9A0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t out_inside_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t sector_cache_ea = ctx.r4.u32;
  const uint32_t inout_id_ea = ctx.r5.u32;
  const uint32_t out_closest_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_best_d2_ea = ctx.r7.u32 & ~0xFu;
  const uint32_t out_plane_ea = ctx.r8.u32 & ~0xFu;

  if (!PlainGuestRange(sector_cache_ea, 4u * 1168u + 32u) ||
      !PlainGuestRange(inout_id_ea, 2u) || !PlainGuestRange(out_inside_ea, 16u) ||
      !PlainGuestRange(out_closest_ea, 16u) || !PlainGuestRange(out_best_d2_ea, 16u) ||
      !PlainGuestRange(out_plane_ea, 16u) || !IsSplattedReg(ctx.v2)) [[unlikely]] {
    return false;
  }

  const uint32_t orig_r3 = ctx.r3.u32;
  const float qx = ctx.v1.f32[3];
  const float qy = ctx.v1.f32[2];
  const float qz = ctx.v1.f32[1];
  const float qw = ctx.v1.f32[0];
  const uint32_t filter_mask = ctx.v2.u32[0];

  Closest2DState st{};
  bool inside = false;
  float nx = 0.0f, nz = 0.0f, nd = 0.0f;
  if (!RunClosestRoadQueryCore(ctx, base, sector_cache_ea, inout_id_ea,
                               qx, qy, qz, qw, filter_mask, st, inside, nx, nz, nd)) [[unlikely]] {
    return false;
  }

  StoreGuestU16(base, inout_id_ea, static_cast<uint16_t>(st.payload_id));
  StoreGuestSplatF32(base, out_best_d2_ea, st.best_d2);
  if (st.updated) {
    StoreGuestVec4(base, out_closest_ea, st.cx, 0.0f, st.cz, 1.0f);
    StoreGuestVec4(base, out_plane_ea, nx, 0.0f, nz, nd);
    const uint32_t mask_raw = inside ? 0xFFFFFFFFu : 0x00000000u;
    StoreGuestU32Raw(base, out_inside_ea + 0u, mask_raw);
    StoreGuestU32Raw(base, out_inside_ea + 4u, mask_raw);
    StoreGuestU32Raw(base, out_inside_ea + 8u, mask_raw);
    StoreGuestU32Raw(base, out_inside_ea + 12u, mask_raw);
  } else {
    StoreGuestVec4(base, out_closest_ea, 0.0f, 0.0f, 0.0f, 0.0f);
    StoreGuestVec4(base, out_plane_ea, 0.0f, 0.0f, 0.0f, 0.0f);
    StoreGuestU32Raw(base, out_inside_ea + 0u, 0u);
    StoreGuestU32Raw(base, out_inside_ea + 4u, 0u);
    StoreGuestU32Raw(base, out_inside_ea + 8u, 0u);
    StoreGuestU32Raw(base, out_inside_ea + 12u, 0u);
  }

  banjo::hot::Card(base, inout_id_ea, 2u);
  banjo::hot::Card(base, out_best_d2_ea, 16u);
  banjo::hot::Card(base, out_closest_ea, 16u);
  banjo::hot::Card(base, out_plane_ea, 16u);
  banjo::hot::Card(base, out_inside_ea, 16u);

  ctx.r3.u64 = orig_r3;
  return true;
}

struct Raycast2DState {
  float best_d2;
  float hx, hy, hz, hw;
  float ex, ez;
  bool updated;
};

[[gnu::always_inline]] inline void EvalRaycast2DNode(const uint8_t* __restrict verts,
                                                     const uint8_t* __restrict node,
                                                     uint32_t filter_mask,
                                                     float ax, float ay, float az, float aw,
                                                     float dx, float dy, float dz, float dw,
                                                     float dlen2, float eps,
                                                     Raycast2DState& st) {
  if ((filter_mask & static_cast<uint32_t>(node[0])) != 0u)
    return;

  float p0x, p0z, p1x, p1z;
  LoadGuestF32x2(verts + (static_cast<uint32_t>(node[1]) << 4), p0x, p0z);
  LoadGuestF32x2(verts + (static_cast<uint32_t>(node[2]) << 4), p1x, p1z);

  const float ex = p1x - p0x;
  const float ez = p1z - p0z;
  const float denom = dx * ez - dz * ex;
  const float wx = ax - p0x;
  const float wz = az - p0z;
  const float num_u = wz * ex - wx * ez;

  if (denom > eps) {
    if (!(num_u >= 0.0f && num_u <= denom))
      return;
    const float num_v = wz * dx - wx * dz;
    if (!(num_v >= 0.0f && num_v <= denom))
      return;
  } else if (denom < -eps) {
    if (!(num_u <= 0.0f && num_u >= denom))
      return;
    const float num_v = wz * dx - wx * dz;
    if (!(num_v <= 0.0f && num_v >= denom))
      return;
  } else {
    return;
  }

  const float u = num_u / denom;
  const float d2 = dlen2 * (u * u);

  if (d2 < st.best_d2) {
    st.best_d2 = d2;
    st.hx = ax + dx * u;
    st.hy = ay + dy * u;
    st.hz = az + dz * u;
    st.hw = aw + dw * u;
    st.ex = ex;
    st.ez = ez;
    st.updated = true;
  }
}

[[gnu::always_inline]] inline bool RunRaycast2DTree(const uint8_t* __restrict base,
                                                    uint32_t root_ea,
                                                    uint32_t verts_ea,
                                                    uint32_t filter_mask,
                                                    float ax, float ay, float az, float aw,
                                                    float dx, float dy, float dz, float dw,
                                                    float dlen2, float eps,
                                                    Raycast2DState& st) {
  const uint8_t* __restrict verts = base + (verts_ea & ~0xFu);
  const uint8_t* root_node = base + root_ea;
  EvalRaycast2DNode(verts, root_node, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st);

  uint32_t stk[2][64];
  int top[2] = {0, 0};
  const uint32_t rc0 = root_node[5];
  const uint32_t rc1 = root_node[6];
  if (rc0 != 255u) stk[0][top[0]++] = root_ea + (rc0 << 3);
  if (rc1 != 255u) stk[1][top[1]++] = root_ea + (rc1 << 3);
  if (top[0] == 0 && top[1] == 0)
    return true;

  int q = (top[0] != 0) ? 0 : 1;
  for (;;) {
    const uint32_t node_ea = stk[q][--top[q]];
    const uint8_t* node = base + node_ea;
    const uint32_t b0 = node[0];

    EvalRaycast2DNode(verts, node, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st);

    const uint32_t c0 = node[5];
    const uint32_t c1 = node[6];
    if (c0 != 255u || c1 != 255u) {
      const bool is_z = (b0 & 1u) != 0u;
      const uint32_t coord_off = is_z ? 4u : 0u;
      const float a_axis = is_z ? az : ax;

      if (c0 != 255u) {
        const float v3_coord = LoadGuestF32(verts, (static_cast<uint32_t>(node[3]) << 4) + coord_off);
        const float d_left = v3_coord * aw - a_axis;
        if (d_left < 0.0f || d_left * d_left < st.best_d2) {
          if (top[q] >= 62) [[unlikely]]
            return false;
          const uint32_t child_ea = root_ea + (c0 << 3);
          __builtin_prefetch(base + child_ea, 0, 3);
          stk[q][top[q]++] = child_ea;
        }
      }
      if (c1 != 255u) {
        const float v4_coord = LoadGuestF32(verts, (static_cast<uint32_t>(node[4]) << 4) + coord_off);
        const float d_right = a_axis - v4_coord * aw;
        if (d_right < 0.0f || d_right * d_right < st.best_d2) {
          if (top[q] >= 62) [[unlikely]]
            return false;
          const uint32_t child_ea = root_ea + (c1 << 3);
          __builtin_prefetch(base + child_ea, 0, 3);
          stk[q][top[q]++] = child_ea;
        }
      }
    }

    q ^= 1;
    if (top[q] == 0) {
      q ^= 1;
      if (top[q] == 0)
        break;
    }
  }
  return true;
}

[[gnu::always_inline]] inline void RunRaycast2DLinear(const uint8_t* __restrict base,
                                                      uint32_t root_ea,
                                                      uint32_t verts_ea,
                                                      uint32_t count,
                                                      uint32_t filter_mask,
                                                      float ax, float ay, float az, float aw,
                                                      float dx, float dy, float dz, float dw,
                                                      float dlen2, float eps,
                                                      Raycast2DState& st) {
  const uint8_t* __restrict verts = base + (verts_ea & ~0xFu);
  const uint8_t* node = base + root_ea;
  for (uint32_t i = 0; i < count; ++i, node += 8) {
    EvalRaycast2DNode(verts, node, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st);
  }
}

[[gnu::always_inline]] inline void FlushRaycast2DOutputs(uint8_t* __restrict base,
                                                         const Raycast2DState& st,
                                                         uint32_t out_best_d2_ea,
                                                         uint32_t out_hit_pt_ea,
                                                         uint32_t out_hit_edge_ea) {
  StoreGuestSplatF32(base, out_best_d2_ea, st.best_d2);
  StoreGuestVec4(base, out_hit_pt_ea, st.hx, st.hy, st.hz, st.hw);
  StoreGuestVec4(base, out_hit_edge_ea, st.ex, 0.0f, st.ez, 0.0f);
  banjo::hot::Card(base, out_best_d2_ea, 16u);
  banjo::hot::Card(base, out_hit_pt_ea, 16u);
  banjo::hot::Card(base, out_hit_edge_ea, 16u);
}

[[gnu::hot]] bool NativeSub8267B138Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t tree_ea = ctx.r3.u32;
  const uint32_t mesh_ea = ctx.r4.u32;
  const uint32_t out_best_d2_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_hit_pt_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_hit_edge_ea = ctx.r7.u32 & ~0xFu;

  if (!PlainGuestRange(tree_ea, 32u) || !PlainGuestRange(mesh_ea, 48u) ||
      !PlainGuestRange(out_best_d2_ea, 16u) || !PlainGuestRange(out_hit_pt_ea, 16u) ||
      !PlainGuestRange(out_hit_edge_ea, 16u) || !IsSplattedReg(ctx.v3)) [[unlikely]] {
    return false;
  }
  if (out_best_d2_ea == out_hit_pt_ea || out_best_d2_ea == out_hit_edge_ea) [[unlikely]]
    return false;

  float init_best_d2 = 0.0f;
  if (!IsSplattedVec4(base, out_best_d2_ea, init_best_d2)) [[unlikely]]
    return false;

  const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
  const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
  if (!PlainGuestRange(root_ea, 2048u) || !PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
    return false;

  const float ax = ctx.v1.f32[3];
  const float ay = ctx.v1.f32[2];
  const float az = ctx.v1.f32[1];
  const float aw = ctx.v1.f32[0];
  const float dx = ctx.v2.f32[3] - ax;
  const float dy = ctx.v2.f32[2] - ay;
  const float dz = ctx.v2.f32[1] - az;
  const float dw = ctx.v2.f32[0] - aw;
  const float dlen2 = dx * dx + dy * dy + dz * dz + dw * dw;
  const uint32_t filter_mask = ctx.v3.u32[0];
  const float eps = LoadGuestF32(base, 0x82B15F40u);

  Raycast2DState st{};
  st.best_d2 = init_best_d2;
  st.updated = false;

  if (!RunRaycast2DTree(base, root_ea, verts_ea, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st)) [[unlikely]]
    return false;

  if (st.updated) {
    FlushRaycast2DOutputs(base, st, out_best_d2_ea, out_hit_pt_ea, out_hit_edge_ea);
  }
  return true;
}

[[gnu::hot]] bool NativeSub8267B6E0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t tree_ea = ctx.r3.u32;
  const uint32_t mesh_ea = ctx.r4.u32;
  const uint32_t out_best_d2_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_hit_pt_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_hit_edge_ea = ctx.r7.u32 & ~0xFu;

  if (!PlainGuestRange(tree_ea, 32u) || !PlainGuestRange(mesh_ea, 48u) ||
      !PlainGuestRange(out_best_d2_ea, 16u) || !PlainGuestRange(out_hit_pt_ea, 16u) ||
      !PlainGuestRange(out_hit_edge_ea, 16u) || !IsSplattedReg(ctx.v3)) [[unlikely]] {
    return false;
  }
  if (out_best_d2_ea == out_hit_pt_ea || out_best_d2_ea == out_hit_edge_ea) [[unlikely]]
    return false;

  const uint32_t count = base[tree_ea + 28u];
  if (count == 0u)
    return true;

  float init_best_d2 = 0.0f;
  if (!IsSplattedVec4(base, out_best_d2_ea, init_best_d2)) [[unlikely]]
    return false;

  const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
  const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
  if (!PlainGuestRange(root_ea, count << 3) || !PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
    return false;

  const float ax = ctx.v1.f32[3];
  const float ay = ctx.v1.f32[2];
  const float az = ctx.v1.f32[1];
  const float aw = ctx.v1.f32[0];
  const float dx = ctx.v2.f32[3] - ax;
  const float dy = ctx.v2.f32[2] - ay;
  const float dz = ctx.v2.f32[1] - az;
  const float dw = ctx.v2.f32[0] - aw;
  const float dlen2 = dx * dx + dy * dy + dz * dz + dw * dw;
  const uint32_t filter_mask = ctx.v3.u32[0];
  const float eps = LoadGuestF32(base, 0x82B15F40u);

  Raycast2DState st{};
  st.best_d2 = init_best_d2;
  st.updated = false;

  RunRaycast2DLinear(base, root_ea, verts_ea, count, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st);

  if (st.updated) {
    FlushRaycast2DOutputs(base, st, out_best_d2_ea, out_hit_pt_ea, out_hit_edge_ea);
  }
  return true;
}

[[gnu::hot]] bool NativeSub8267F828Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t out_hit_mask_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t sector_cache_ea = ctx.r4.u32;
  const uint32_t key_ea = ctx.r5.u32;
  const uint32_t out_best_d2_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t out_hit_pt_ea = ctx.r7.u32 & ~0xFu;
  const uint32_t out_normal_ea = ctx.r8.u32 & ~0xFu;

  if (!PlainGuestRange(sector_cache_ea, 4u * 1168u + 32u) ||
      !PlainGuestRange(key_ea, 2u) || !PlainGuestRange(out_hit_mask_ea, 16u) ||
      !PlainGuestRange(out_best_d2_ea, 16u) || !PlainGuestRange(out_hit_pt_ea, 16u) ||
      !PlainGuestRange(out_normal_ea, 16u) || !IsSplattedReg(ctx.v3)) [[unlikely]] {
    return false;
  }

  const uint32_t orig_r3 = ctx.r3.u32;
  const uint64_t orig_r4 = ctx.r4.u64;
  const uint64_t orig_r5 = ctx.r5.u64;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t key = LoadGuestU16(base, key_ea);
  const float flt_max = LoadGuestF32(base, 0x82B15F20u);
  const float eps = LoadGuestF32(base, 0x82B15F40u);

  const float ax = ctx.v1.f32[3];
  const float ay = ctx.v1.f32[2];
  const float az = ctx.v1.f32[1];
  const float aw = ctx.v1.f32[0];
  const float dx = ctx.v2.f32[3] - ax;
  const float dy = ctx.v2.f32[2] - ay;
  const float dz = ctx.v2.f32[1] - az;
  const float dw = ctx.v2.f32[0] - aw;
  const float dlen2 = dx * dx + dy * dy + dz * dz + dw * dw;
  const uint32_t filter_mask = ctx.v3.u32[0];

  Raycast2DState st{};
  st.best_d2 = flt_max;
  st.hx = flt_max;
  st.hy = flt_max;
  st.hz = flt_max;
  st.hw = flt_max;
  st.ex = 1.0f;
  st.ez = 0.0f;
  st.updated = false;

  for (uint32_t i = 0; i < 4u; ++i) {
    const uint32_t mesh_ea = LoadGuestU32(base, sector_cache_ea + (i << 3));
    if (mesh_ea == 0u)
      continue;
    if (!PlainGuestRange(mesh_ea, 48u)) [[unlikely]]
      return false;

    const uint32_t slot_ea = sector_cache_ea + i * 1168u;
    uint32_t rec_ea;
    if (LoadGuestU16(base, slot_ea + 1184u) == key) [[likely]] {
      rec_ea = slot_ea + 32u;
    } else {
      ctx.r3.u64 = sector_cache_ea;
      ctx.r4.u64 = i;
      ctx.r5.u64 = key;
      ctx.lr = 0x8267F8B8u;
      __imp__sub_8267D950(ctx, base);
      rec_ea = ctx.r3.u32;
      ctx.r3.u64 = orig_r3;
      ctx.r4.u64 = orig_r4;
      ctx.r5.u64 = orig_r5;
      ctx.lr = orig_lr;
    }
    if (!PlainGuestRange(rec_ea, 1168u)) [[unlikely]]
      return false;

    const uint32_t num_trees = base[rec_ea + 1154u];
    if (num_trees == 0u)
      continue;

    const uint32_t verts_ea = mesh_ea + LoadGuestU32(base, mesh_ea + 32u);
    if (!PlainGuestRange(verts_ea, 4096u)) [[unlikely]]
      return false;

    for (uint32_t j = 0; j < num_trees; ++j) {
      const uint32_t tree_ea = LoadGuestU32(base, rec_ea + 1024u + (j << 2));
      if (!PlainGuestRange(tree_ea, 32u)) [[unlikely]]
        return false;
      const uint32_t tree_cnt = base[tree_ea + 28u];
      const uint32_t root_ea = mesh_ea + LoadGuestU32(base, tree_ea + 16u);
      if (tree_cnt > 4u) {
        if (!PlainGuestRange(root_ea, 2048u)) [[unlikely]]
          return false;
        if (!RunRaycast2DTree(base, root_ea, verts_ea, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st)) [[unlikely]]
          return false;
      } else if (tree_cnt > 0u) {
        if (!PlainGuestRange(root_ea, tree_cnt << 3)) [[unlikely]]
          return false;
        RunRaycast2DLinear(base, root_ea, verts_ea, tree_cnt, filter_mask, ax, ay, az, aw, dx, dy, dz, dw, dlen2, eps, st);
      }
    }
  }

  StoreGuestSplatF32(base, out_best_d2_ea, st.best_d2);
  StoreGuestVec4(base, out_hit_pt_ea, st.hx, st.hy, st.hz, st.hw);
  const uint32_t hit_mask_raw = (st.best_d2 == flt_max) ? 0x00000000u : 0xFFFFFFFFu;
  StoreGuestU32Raw(base, out_hit_mask_ea + 0u, hit_mask_raw);
  StoreGuestU32Raw(base, out_hit_mask_ea + 4u, hit_mask_raw);
  StoreGuestU32Raw(base, out_hit_mask_ea + 8u, hit_mask_raw);
  StoreGuestU32Raw(base, out_hit_mask_ea + 12u, hit_mask_raw);

  const float len2 = st.ex * st.ex + st.ez * st.ez;
  const float inv_len = (len2 > 0.0f) ? (1.0f / std::sqrt(len2)) : 0.0f;
  StoreGuestVec4(base, out_normal_ea, st.ez * inv_len, 0.0f, -st.ex * inv_len, 0.0f);

  banjo::hot::Card(base, out_best_d2_ea, 16u);
  banjo::hot::Card(base, out_hit_pt_ea, 16u);
  banjo::hot::Card(base, out_hit_mask_ea, 16u);
  banjo::hot::Card(base, out_normal_ea, 16u);

  ctx.r3.u64 = orig_r3;
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_8267BA68);
DSF_HOT_DECL(sub_8267BA68);
REX_HOOK_RAW(sub_8267BA68) {
  if (!NativeSub8267BA68Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267BA68(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8267B8D0);
DSF_HOT_DECL(sub_8267B8D0);
REX_HOOK_RAW(sub_8267B8D0) {
  if (!NativeSub8267B8D0Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267B8D0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8267F9A0);
DSF_HOT_DECL(sub_8267F9A0);
REX_HOOK_RAW(sub_8267F9A0) {
  if (!NativeSub8267F9A0Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267F9A0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8267B138);
DSF_HOT_DECL(sub_8267B138);
REX_HOOK_RAW(sub_8267B138) {
  if (!NativeSub8267B138Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267B138(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8267B6E0);
DSF_HOT_DECL(sub_8267B6E0);
REX_HOOK_RAW(sub_8267B6E0) {
  if (!NativeSub8267B6E0Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267B6E0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8267F828);
DSF_HOT_DECL(sub_8267F828);
REX_HOOK_RAW(sub_8267F828) {
  if (!NativeSub8267F828Body(ctx, base)) [[unlikely]] {
    __imp__sub_8267F828(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 14. AI Trajectory Planner Native Hooks (mission-car 158% CPU dip killers!):
//     - sub_829E8250: Road boundary + obstacle zone query (4.6-6.4% of AI
//       workers) calling RunClosestRoadQueryCore directly with zero stack
//       VMX spills and skipping sub_829E3340 when zone count == 0.
//     - sub_829EB370 / sub_829EB4F0: Rollout physics step wrappers chaining
//       sub_829E6098 -> sub_826C9F80 natively (eliminates 160-byte dead
//       memcpy and VMX stack bounces).
//     - sub_829F5E10: Trajectory throttle/brake variant evaluator with
//       100%-exact zero-cost early-exit when strict-< cannot beat cost 0.
//     - sub_829F6350: Top-level AI maneuver trajectory planner with
//       100%-exact zero-cost early-exit in Loop 1 & Loop 2 once a new
//       candidate achieves best_cost == 0 (eliminates 70-83% dead rollouts!).
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot]] bool NativeSub829E8250Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t sector_cache_ea = ctx.r3.u32;
  const uint32_t extra_zones_ea = ctx.r4.u32;
  const uint32_t out_closest_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_best_d2_ea = ctx.r6.u32 & ~0xFu;
  const uint32_t inout_id_ea = ctx.r7.u32;
  const uint32_t filter_vec_ea = ctx.r8.u32 & ~0xFu;

  if (!PlainGuestRange(sector_cache_ea, 4u * 1168u + 32u) ||
      !PlainGuestRange(extra_zones_ea, 324u) ||
      !PlainGuestRange(out_closest_ea, 16u) ||
      !PlainGuestRange(out_best_d2_ea, 16u) ||
      !PlainGuestRange(inout_id_ea, 2u) ||
      !PlainGuestRange(filter_vec_ea, 16u)) [[unlikely]] {
    return false;
  }

  const uint32_t fm0 = LoadGuestU32Raw(base, filter_vec_ea + 0u);
  const uint32_t fm1 = LoadGuestU32Raw(base, filter_vec_ea + 4u);
  const uint32_t fm2 = LoadGuestU32Raw(base, filter_vec_ea + 8u);
  const uint32_t fm3 = LoadGuestU32Raw(base, filter_vec_ea + 12u);
  if (fm0 != fm1 || fm0 != fm2 || fm0 != fm3) [[unlikely]]
    return false;
  const uint32_t filter_mask = __builtin_bswap32(fm0);

  const PPCVRegister saved_v1 = ctx.v1;
  const float qx = saved_v1.f32[3];
  const float qy = saved_v1.f32[2];
  const float qz = saved_v1.f32[1];
  const float qw = saved_v1.f32[0];

  Closest2DState st{};
  bool inside = false;
  float nx = 0.0f, nz = 0.0f, nd = 0.0f;
  if (!RunClosestRoadQueryCore(ctx, base, sector_cache_ea, inout_id_ea,
                               qx, qy, qz, qw, filter_mask, st, inside, nx, nz, nd)) [[unlikely]] {
    return false;
  }

  StoreGuestU16(base, inout_id_ea, static_cast<uint16_t>(st.payload_id));
  banjo::hot::Card(base, inout_id_ea, 2u);

  const float road_d2 = st.best_d2;
  const float road_cx = st.updated ? st.cx : 0.0f;
  const float road_cz = st.updated ? st.cz : 0.0f;
  const float road_cw = st.updated ? 1.0f : 0.0f;

  if (!inside) {
    StoreGuestSplatF32(base, out_best_d2_ea, road_d2);
    StoreGuestVec4(base, out_closest_ea, road_cx, 0.0f, road_cz, road_cw);
    banjo::hot::Card(base, out_best_d2_ea, 16u);
    banjo::hot::Card(base, out_closest_ea, 16u);
    ctx.r3.u64 = 0u;
    return true;
  }

  if (base[extra_zones_ea + 320u] == 0u) [[likely]] {
    const float flt_max = LoadGuestF32(base, 0x820CB1D4u);  // 0x820CB1A0 + 52 = FLT_MAX
    if (!(road_d2 > flt_max)) [[likely]] {
      StoreGuestSplatF32(base, out_best_d2_ea, road_d2);
      StoreGuestVec4(base, out_closest_ea, road_cx, 0.0f, road_cz, road_cw);
    } else {
      StoreGuestSplatF32(base, out_best_d2_ea, flt_max);
      StoreGuestVec4(base, out_closest_ea, 0.0f, 0.0f, 0.0f, 1.0f);
    }
    banjo::hot::Card(base, out_best_d2_ea, 16u);
    banjo::hot::Card(base, out_closest_ea, 16u);
    ctx.r3.u64 = 1u;
    return true;
  }

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 240u;
  StoreGuestU32(base, new_r1, orig_r1);
  StoreGuestVec4(base, new_r1 + 96u, 0.0f, 0.0f, 0.0f, 1.0f);

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = new_r1 + 160u;
  ctx.r4.u64 = extra_zones_ea;
  ctx.r5.u64 = new_r1 + 96u;
  ctx.r6.u64 = new_r1 + 144u;
  ctx.v1 = saved_v1;
  ctx.lr = 0x829E82ECu;
  __imp__sub_829E3340(ctx, base);

  const uint32_t mask_ea = ctx.r3.u32 & ~0xFu;
  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;

  const uint32_t m0 = LoadGuestU32Raw(base, mask_ea + 0u);
  const uint32_t m1 = LoadGuestU32Raw(base, mask_ea + 4u);
  const uint32_t m2 = LoadGuestU32Raw(base, mask_ea + 8u);
  const uint32_t m3 = LoadGuestU32Raw(base, mask_ea + 12u);
  const bool all_clear = (m0 != 0xFFFFFFFFu && m1 != 0xFFFFFFFFu &&
                          m2 != 0xFFFFFFFFu && m3 != 0xFFFFFFFFu);

  const float road_c[4] = {road_cx, 0.0f, road_cz, road_cw};
  for (uint32_t lane = 0u; lane < 4u; ++lane) {
    const float extra_d2 = LoadGuestF32(base, new_r1 + 144u + (lane << 2));
    const bool take_extra = (road_d2 > extra_d2);
    StoreGuestF32(base, out_best_d2_ea + (lane << 2), take_extra ? extra_d2 : road_d2);
    StoreGuestF32(base, out_closest_ea + (lane << 2),
                  take_extra ? LoadGuestF32(base, new_r1 + 96u + (lane << 2)) : road_c[lane]);
  }
  banjo::hot::Card(base, out_best_d2_ea, 16u);
  banjo::hot::Card(base, out_closest_ea, 16u);
  ctx.r3.u64 = all_clear ? 1u : 0u;
  return true;
}

[[gnu::hot]] bool NativeSub829EB370Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t sim = ctx.r3.u32;
  const uint32_t arg4 = ctx.r4.u32;
  const uint32_t arg5 = ctx.r5.u32;
  if (!PlainGuestRange(sim, 208u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 160u;
  StoreGuestU32(base, new_r1, orig_r1);

  const uint32_t r29 = (LoadGuestF32(base, sim + 4u) > 0.0f) ? 1u : 0u;
  StoreGuestU32Raw(base, new_r1 + 112u, 0u);
  StoreGuestU32Raw(base, new_r1 + 116u, 0u);
  StoreGuestU32Raw(base, new_r1 + 120u, 0u);
  base[new_r1 + 124u] = 0u;

  const uint32_t sim_obj = LoadGuestU32(base, sim + 8u);
  const uint32_t sim_state = sim + 32u;

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = sim_obj;
  ctx.r4.u64 = sim_state;
  ctx.r5.u64 = arg4;
  ctx.r6.u64 = new_r1 + 112u;
  ctx.lr = 0x829EB3D4u;
  sub_829E6098(ctx, base);

  StoreGuestU32(base, sim + 12u, ctx.r3.u32);
  std::memcpy(base + sim + 16u, base + new_r1 + 112u, 16u);

  const uint32_t pos_ea = sim_state & ~0xFu;
  float ox, oy, oz, ow;
  LoadGuestF32x2(base + pos_ea, ox, oy);
  LoadGuestF32x2(base + pos_ea + 8u, oz, ow);

  float ovx = 0.0f, ovy = 0.0f, ovz = 0.0f;
  if (r29 == 0u) {
    const uint32_t vel_ea = (sim + 48u) & ~0xFu;
    LoadGuestF32x2(base + vel_ea, ovx, ovy);
    ovz = LoadGuestF32(base, vel_ea + 8u);
  }

  ctx.r3.u64 = sim_state;
  ctx.r4.u64 = LoadGuestU32(base, sim + 8u);
  ctx.r9.u64 = base[new_r1 + 124u];
  ctx.f1.f64 = static_cast<double>(LoadGuestF32(base, sim + 0u));
  ctx.f2.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 112u));
  ctx.f3.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 116u));
  ctx.f4.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 120u));
  ctx.f5.f64 = static_cast<double>(LoadGuestF32(base, sim + 196u));
  const uint32_t v1_ea = (sim + 176u) & ~0xFu;
  LoadGuestF32x2(base + v1_ea, ctx.v1.f32[3], ctx.v1.f32[2]);
  LoadGuestF32x2(base + v1_ea + 8u, ctx.v1.f32[1], ctx.v1.f32[0]);
  base[new_r1 + 111u] = static_cast<uint8_t>(r29);
  ctx.lr = 0x829EB448u;
  sub_826C9F80(ctx, base);

  float nx, ny, nz, nw;
  LoadGuestF32x2(base + pos_ea, nx, ny);
  LoadGuestF32x2(base + pos_ea + 8u, nz, nw);
  const float dx = nx - ox;
  const float dy = ny - oy;
  const float dz = nz - oz;
  const float dw = nw - ow;

  if (r29 != 0u) {
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz + dw * dw);
    StoreGuestF32(base, sim + 4u, LoadGuestF32(base, sim + 4u) - dist);
    banjo::hot::Card(base, sim + 4u, 28u);
    ctx.r3.u64 = 1u;
  } else {
    const uint32_t vel_ea = (sim + 48u) & ~0xFu;
    float nvx, nvy, nvz;
    LoadGuestF32x2(base + vel_ea, nvx, nvy);
    nvz = LoadGuestF32(base, vel_ea + 8u);

    const float ov2 = ovx * ovx + ovy * ovy + ovz * ovz;
    const float nv2 = nvx * nvx + nvy * nvy + nvz * nvz;
    const float old_spd = (ov2 == 0.0f) ? 0.0f : std::sqrt(ov2);
    const float new_spd = (nv2 == 0.0f) ? 0.0f : std::sqrt(nv2);

    ctx.r3.u64 = arg5;
    ctx.f1.f64 = static_cast<double>(LoadGuestF32(base, sim + 4u));
    ctx.v1.f32[3] = ox; ctx.v1.f32[2] = oy; ctx.v1.f32[1] = oz; ctx.v1.f32[0] = ow;
    ctx.v2.f32[3] = dx; ctx.v2.f32[2] = dy; ctx.v2.f32[1] = dz; ctx.v2.f32[0] = dw;
    ctx.v3.f32[0] = ctx.v3.f32[1] = ctx.v3.f32[2] = ctx.v3.f32[3] = old_spd;
    ctx.v4.f32[0] = ctx.v4.f32[1] = ctx.v4.f32[2] = ctx.v4.f32[3] = new_spd;
    ctx.lr = 0x829EB4DCu;
    __imp__sub_82A13190(ctx, base);

    StoreGuestF32(base, sim + 4u, static_cast<float>(ctx.f1.f64));
    banjo::hot::Card(base, sim + 4u, 28u);
    ctx.r3.u64 = 0u;
  }

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

[[gnu::hot]] bool NativeSub829EB4F0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t sim = ctx.r3.u32;
  const uint32_t arg4 = ctx.r4.u32;
  if (!PlainGuestRange(sim, 208u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 160u;
  StoreGuestU32(base, new_r1, orig_r1);

  StoreGuestU32Raw(base, new_r1 + 112u, 0u);
  StoreGuestU32Raw(base, new_r1 + 116u, 0u);
  StoreGuestU32Raw(base, new_r1 + 120u, 0u);
  base[new_r1 + 124u] = 0u;

  const uint32_t sim_obj = LoadGuestU32(base, sim + 8u);
  const uint32_t sim_state = sim + 32u;

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = sim_obj;
  ctx.r4.u64 = sim_state;
  ctx.r5.u64 = arg4;
  ctx.r6.u64 = new_r1 + 112u;
  ctx.lr = 0x829EB538u;
  sub_829E6098(ctx, base);

  StoreGuestU32(base, sim + 12u, ctx.r3.u32);
  std::memcpy(base + sim + 16u, base + new_r1 + 112u, 16u);
  banjo::hot::Card(base, sim + 12u, 20u);

  ctx.r3.u64 = sim_state;
  ctx.r4.u64 = LoadGuestU32(base, sim + 8u);
  ctx.r9.u64 = base[new_r1 + 124u];
  ctx.f1.f64 = static_cast<double>(LoadGuestF32(base, sim + 0u));
  ctx.f2.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 112u));
  ctx.f3.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 116u));
  ctx.f4.f64 = static_cast<double>(LoadGuestF32(base, new_r1 + 120u));
  ctx.f5.f64 = static_cast<double>(LoadGuestF32(base, sim + 196u));
  const uint32_t v1_ea = (sim + 176u) & ~0xFu;
  LoadGuestF32x2(base + v1_ea, ctx.v1.f32[3], ctx.v1.f32[2]);
  LoadGuestF32x2(base + v1_ea + 8u, ctx.v1.f32[1], ctx.v1.f32[0]);
  base[new_r1 + 111u] = 0u;
  ctx.lr = 0x829EB590u;
  sub_826C9F80(ctx, base);

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

[[gnu::hot]] bool NativeSub829F5E10Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t r30 = ctx.r3.u32;
  const uint32_t r31 = ctx.r4.u32;
  const uint32_t r29 = ctx.r5.u32;
  const uint32_t r28 = ctx.r6.u32;
  const uint32_t r20 = ctx.r7.u32;
  const uint32_t r22 = ctx.r8.u32;
  const uint32_t r26 = ctx.r9.u32;

  if (!PlainGuestRange(r30, 0x14350u) || !PlainGuestRange(r31, 5680u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 320u;
  StoreGuestU32(base, new_r1, orig_r1);

  base[new_r1 + 80u] = 0u;
  StoreGuestU32(base, new_r1 + 84u, 0u);

  std::memset(base + new_r1 + 128u, 0, 176u);
  StoreGuestVec4(base, new_r1 + 128u, 0.0f, 0.0f, 0.0f, 1.0f);
  StoreGuestF32(base, new_r1 + 252u, 0.5f);
  StoreGuestVec4(base, new_r1 + 272u, 0.0f, 1.0f, 0.0f, 0.0f);
  StoreGuestF32(base, new_r1 + 292u, 1.0f);

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = r30;
  ctx.r4.u64 = r31;
  ctx.r5.u64 = r29;
  ctx.r6.u64 = r20;
  ctx.r7.u64 = new_r1 + 84u;
  ctx.r8.u64 = new_r1 + 80u;
  ctx.lr = 0x829F5ED8u;
  sub_829F0590(ctx, base);

  uint32_t best_cost = ctx.r3.u32;
  uint32_t r27_val = LoadGuestU32(base, new_r1 + 84u);
  uint8_t r19 = base[new_r1 + 80u];

  StoreGuestU32(base, r31 + 2728u, 0u);
  StoreGuestU32(base, r31 + 2732u, best_cost);
  StoreGuestU32(base, r31 + 2736u, r27_val);
  StoreGuestU32(base, r31 + 2740u, best_cost);
  StoreGuestU32(base, r31 + 2744u, r27_val);
  base[r31 + 2748u] = r19;
  banjo::hot::Card(base, r31 + 2728u, 24u);

  const uint8_t flag_1434C = base[r30 + 0x1434Cu];
  const uint8_t r21 = (flag_1434C != 0u && LoadGuestF32(base, r30 + 0x14320u) == 0.0f) ? 1u : 0u;
  const uint32_t r23 = (r26 != 0u) ? 1u : 0u;
  const uint32_t r24 = (r23 != 0u) ? r26 : 1u;

  auto run_variant = [&](uint32_t cfg_ea, uint32_t lr_eval) -> uint32_t {
    ctx.r3.u64 = r30;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = r29;
    ctx.r7.u64 = r26;
    ctx.lr = lr_eval - 0x4Cu;
    sub_829E7448(ctx, base);

    ctx.r3.u64 = r30;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = new_r1 + 128u;
    ctx.r7.u64 = r22;
    ctx.r8.u64 = cfg_ea;
    ctx.r9.u64 = r24;
    ctx.r10.u64 = r23;
    ctx.lr = lr_eval - 0x28u;
    sub_829EB598(ctx, base);

    ctx.r3.u64 = r30;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r29;
    ctx.r6.u64 = r20;
    ctx.r7.u64 = new_r1 + 84u;
    ctx.r8.u64 = new_r1 + 80u;
    ctx.lr = lr_eval;
    sub_829F0590(ctx, base);
    return ctx.r3.u32;
  };

  if (r21 == 0u && (flag_1434C != 0u || best_cost == 0u)) {
    const bool strict_lt = (base[r30 + 0x13F40u] != 0u);
    if (strict_lt && best_cost == 0u) {
      // Exact early-exit: neither variant can satisfy new_cost < 0u.
      ctx.r1.u32 = orig_r1;
      ctx.lr = orig_lr;
      return true;
    }

    uint8_t best_buf[2752];
    std::memcpy(best_buf, base + r31, 2752u);

    StoreGuestU32(base, new_r1 + 88u, 0x820CE644u);
    const uint32_t cost2 = run_variant(new_r1 + 88u, 0x829F5FF4u);
    if (strict_lt ? (cost2 < best_cost) : (cost2 <= best_cost)) {
      best_cost = cost2;
      StoreGuestU32(base, r31 + 2728u, 2u);
      StoreGuestU32(base, r31 + 2740u, cost2);
      StoreGuestU32(base, r31 + 2744u, LoadGuestU32(base, new_r1 + 84u));
      base[r31 + 2748u] = base[new_r1 + 80u];
      std::memcpy(best_buf, base + r31, 2752u);
      std::memcpy(base + r31 + 5504u, base + new_r1 + 128u, 176u);
      banjo::hot::Card(base, r31 + 5504u, 176u);
    }

    if (REXCVAR_GET(dsf_ai_extra_variants) && !(strict_lt && best_cost == 0u)) {
      StoreGuestU32(base, new_r1 + 96u, 0x820CE63Cu);
      StoreGuestU32Raw(base, new_r1 + 100u, LoadGuestU32Raw(base, r30 + 0x14320u));
      const uint32_t cost3 = run_variant(new_r1 + 96u, 0x829F60C8u);
      if (strict_lt ? (cost3 < best_cost) : (cost3 <= best_cost)) {
        best_cost = cost3;
        StoreGuestU32(base, r31 + 2728u, 1u);
        StoreGuestU32(base, r31 + 2740u, cost3);
        StoreGuestU32(base, r31 + 2744u, LoadGuestU32(base, new_r1 + 84u));
        base[r31 + 2748u] = base[new_r1 + 80u];
        std::memcpy(best_buf, base + r31, 2752u);
        std::memcpy(base + r31 + 5504u, base + new_r1 + 128u, 176u);
        banjo::hot::Card(base, r31 + 5504u, 176u);
      }
    }

    std::memcpy(base + r31, best_buf, 2752u);
    banjo::hot::Card(base, r31, 2752u);
  } else {
    uint8_t best_buf[2752];
    std::memcpy(best_buf, base + r31, 2752u);

    StoreGuestU32(base, new_r1 + 112u, 0x820CE634u);
    StoreGuestU32(base, new_r1 + 116u, r27_val);
    const bool accept_tie4 =
        (r21 != 0u) || (base[r30 + 0x13EA4u] != 0u && r19 != 0u) || (base[r30 + 0x13EACu] != 0u);
    const uint32_t cost4 = run_variant(new_r1 + 112u, 0x829F61ACu);
    const uint32_t r25_val = LoadGuestU32(base, new_r1 + 84u);
    r19 = base[new_r1 + 80u];
    if (accept_tie4 ? (cost4 <= best_cost) : (cost4 < best_cost)) {
      best_cost = cost4;
      StoreGuestU32(base, r31 + 2728u, 3u);
      StoreGuestU32(base, r31 + 2740u, cost4);
      StoreGuestU32(base, r31 + 2744u, r25_val);
      base[r31 + 2748u] = r19;
      std::memcpy(best_buf, base + r31, 2752u);
      std::memcpy(base + r31 + 5504u, base + new_r1 + 128u, 176u);
      banjo::hot::Card(base, r31 + 5504u, 176u);
    }

    if (REXCVAR_GET(dsf_ai_extra_variants) && base[r30 + 0x13EABu] == 0u) {
      const bool accept_tie5 =
          (r21 != 0u) || (base[r30 + 0x13EA4u] != 0u && r19 != 0u) || (base[r30 + 0x13EACu] != 0u);
      if (accept_tie5 || best_cost != 0u) {
        StoreGuestU32(base, new_r1 + 104u, 0x820CE62Cu);
        StoreGuestU32(base, new_r1 + 108u, r25_val);
        const uint32_t cost5 = run_variant(new_r1 + 104u, 0x829F62C8u);
        if (accept_tie5 ? (cost5 <= best_cost) : (cost5 < best_cost)) {
          best_cost = cost5;
          StoreGuestU32(base, r31 + 2728u, 4u);
          StoreGuestU32(base, r31 + 2740u, cost5);
          StoreGuestU32(base, r31 + 2744u, LoadGuestU32(base, new_r1 + 84u));
          base[r31 + 2748u] = base[new_r1 + 80u];
          std::memcpy(best_buf, base + r31, 2752u);
          std::memcpy(base + r31 + 5504u, base + new_r1 + 128u, 176u);
          banjo::hot::Card(base, r31 + 5504u, 176u);
        }
      }
    }

    std::memcpy(base + r31, best_buf, 2752u);
    banjo::hot::Card(base, r31, 2752u);
  }

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

[[gnu::hot]] bool NativeSub829EBD20Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t r29 = ctx.r3.u32;
  const uint32_t r27 = ctx.r4.u32;
  const uint32_t r28 = ctx.r5.u32;
  const uint32_t r23 = ctx.r6.u32;
  const uint32_t r31 = ctx.r7.u32;
  const uint32_t r26 = ctx.r8.u32;

  if (!PlainGuestRange(r31, 6688u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 160u;
  StoreGuestU32(base, new_r1, orig_r1);

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = r27;
  ctx.r4.u64 = r31;
  ctx.lr = 0x829EBD50u;
  __imp__sub_829E28D0(ctx, base);

  ctx.r3.u64 = r27;
  ctx.r4.u64 = r31;
  ctx.r5.u64 = r26;
  ctx.lr = 0x829EBD60u;
  __imp__sub_829E27F0(ctx, base);

  const uint8_t is_old = (r26 != 0u) ? 1u : 0u;
  const uint32_t r24 = (is_old != 0u) ? r26 : 1u;
  base[r31 + 2749u] = is_old;
  banjo::hot::Card(base, r31 + 2749u, 1u);

  const uint32_t r25 = r31 + 5504u;
  ctx.r3.u64 = r29;
  ctx.r4.u64 = r31;
  ctx.r5.u64 = r28;
  ctx.r6.u64 = r25;
  ctx.r7.u64 = r27;
  ctx.r8.u64 = 0u;
  ctx.r9.u64 = r24;
  ctx.r10.u64 = is_old;
  ctx.lr = 0x829EBDA4u;
  sub_829EB598(ctx, base);

  // 100%-exact fixed-point convergence check: sub_829E7448 ONLY mutates
  // r31+1664..1871 (208B) and r31+5856..6687 (832B). If both regions are
  // byte-identical before and after sub_829E7448, all remaining iterations of
  // sub_829EB598 are guaranteed 100% bit-identical and can exit immediately.
  uint8_t prev_dist[208];
  uint8_t prev_wp[832];
  const int max_fp_iters = std::clamp(static_cast<int>(REXCVAR_GET(dsf_ai_fp_iters)), 0, 5);
  for (int iter = 0; iter < max_fp_iters; ++iter) {
    std::memcpy(prev_dist, base + r31 + 1664u, 208u);
    std::memcpy(prev_wp, base + r31 + 5856u, 832u);

    ctx.r3.u64 = r29;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = r23;
    ctx.r7.u64 = r26;
    ctx.lr = 0x829EBDC0u;
    sub_829E7448(ctx, base);

    if (std::memcmp(prev_wp, base + r31 + 5856u, 832u) == 0 &&
        std::memcmp(prev_dist, base + r31 + 1664u, 208u) == 0) {
      break;
    }

    ctx.r3.u64 = r29;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = r25;
    ctx.r7.u64 = r27;
    ctx.r8.u64 = 0u;
    ctx.r9.u64 = r24;
    ctx.r10.u64 = base[r31 + 2749u];
    ctx.lr = 0x829EBDE4u;
    sub_829EB598(ctx, base);
  }

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

[[gnu::hot]] bool NativeSub829EBDF8Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t r29 = ctx.r3.u32;
  const uint32_t cand_idx = ctx.r4.u32;
  const uint32_t r28 = ctx.r5.u32;
  const uint32_t r23 = ctx.r6.u32;
  const uint32_t r31 = ctx.r7.u32;
  const uint32_t r27 = ctx.r8.u32;

  if (!PlainGuestRange(r31, 6688u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 160u;
  StoreGuestU32(base, new_r1, orig_r1);

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = r29;
  ctx.r4.u64 = cand_idx;
  ctx.r5.u64 = r28;
  ctx.r6.u64 = r31;
  ctx.r7.u64 = r27;
  ctx.lr = 0x829EBE24u;
  __imp__sub_829E2578(ctx, base);

  const uint8_t is_old = (r27 != 0u) ? 1u : 0u;
  const uint32_t r25 = (is_old != 0u) ? r27 : 1u;
  base[r31 + 2749u] = is_old;
  banjo::hot::Card(base, r31 + 2749u, 1u);

  const uint32_t r26 = r31 + 5504u;
  ctx.r3.u64 = r29;
  ctx.r4.u64 = r31;
  ctx.r5.u64 = r28;
  ctx.r6.u64 = r26;
  ctx.r7.u64 = 0xFFFFFFFFu;
  ctx.r8.u64 = 0u;
  ctx.r9.u64 = r25;
  ctx.r10.u64 = is_old;
  ctx.lr = 0x829EBE6Cu;
  sub_829EB598(ctx, base);

  uint8_t prev_dist[208];
  uint8_t prev_wp[832];
  const int max_fp_iters = std::clamp(static_cast<int>(REXCVAR_GET(dsf_ai_fp_iters)), 0, 5);
  for (int iter = 0; iter < max_fp_iters; ++iter) {
    std::memcpy(prev_dist, base + r31 + 1664u, 208u);
    std::memcpy(prev_wp, base + r31 + 5856u, 832u);

    ctx.r3.u64 = r29;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = r23;
    ctx.r7.u64 = r27;
    ctx.lr = 0x829EBE88u;
    sub_829E7448(ctx, base);

    if (std::memcmp(prev_wp, base + r31 + 5856u, 832u) == 0 &&
        std::memcmp(prev_dist, base + r31 + 1664u, 208u) == 0) {
      break;
    }

    ctx.r3.u64 = r29;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r28;
    ctx.r6.u64 = r26;
    ctx.r7.u64 = 0xFFFFFFFFu;
    ctx.r8.u64 = 0u;
    ctx.r9.u64 = r25;
    ctx.r10.u64 = base[r31 + 2749u];
    ctx.lr = 0x829EBEACu;
    sub_829EB598(ctx, base);
  }

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

[[gnu::hot]] bool NativeSub829F6350Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t r29 = ctx.r3.u32;
  const uint32_t r27 = ctx.r4.u32;
  const uint32_t r24 = ctx.r5.u32;
  const uint32_t r26 = ctx.r6.u32;
  const uint32_t r31 = ctx.r7.u32;

  if (!PlainGuestRange(r29, 0x14350u) || !PlainGuestRange(r31, 8752u)) [[unlikely]]
    return false;

  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 128u;
  StoreGuestU32(base, new_r1, orig_r1);

  StoreGuestF32(base, r31 + 5476u, 0.0f);
  StoreGuestU32(base, r31 + 5480u, 0u);
  StoreGuestU32(base, r31 + 5484u, 0xFFFFFFFFu);
  StoreGuestU32(base, r31 + 5488u, 0u);
  StoreGuestU32(base, r31 + 5492u, 0xFFFFFFFFu);
  StoreGuestU32(base, r31 + 5496u, 0u);
  base[r31 + 5501u] = 0u;
  StoreGuestU32(base, r31 + 8740u, 0xFFFFFFFFu);
  banjo::hot::Card(base, r31 + 5476u, 28u);
  banjo::hot::Card(base, r31 + 8740u, 4u);

  std::memcpy(base + r29 + 0x141E0u, base + r31 + 5504u, 176u);
  banjo::hot::Card(base, r29 + 0x141E0u, 176u);

  // Count leading non-zero waypoints (0..40) using exact big-endian AltiVec vperm
  // with the guest mask at 0x8380D350 (zeroes masked lanes, then 4D dot < eps).
  const uint8_t* const mask96 = base + 0x8380D350u;
  const float eps = LoadGuestF32(base, 0x820CB9B4u);
  uint32_t r28 = 0u;
  for (; r28 < 40u; ++r28) {
    const uint8_t* const wp = base + ((r31 + (r28 << 4)) & ~0xFu);
    uint8_t out_be[16];
    for (int b = 0; b < 16; ++b) {
      const uint8_t idx = mask96[b] & 0x1Fu;
      out_be[b] = (idx < 16u) ? wp[idx] : 0u;
    }
    float f0, f1, f2, f3;
    LoadGuestF32x2(out_be, f0, f1);
    LoadGuestF32x2(out_be + 8u, f2, f3);
    const float len2 = f0 * f0 + f1 * f1 + f2 * f2 + f3 * f3;
    if (len2 < eps)
      break;
  }

  auto accept_best = [&](bool set_target, uint32_t target_idx) {
    const uint32_t cur_cost = LoadGuestU32(base, r31 + 2740u);
    const uint32_t best_cost = LoadGuestU32(base, r31 + 5492u);
    const uint8_t best_is_old = base[r31 + 5501u];
    if (cur_cost < best_cost || (best_is_old != 0u && cur_cost == best_cost)) {
      std::memcpy(base + r31 + 2752u, base + r31, 2752u);
      std::memcpy(base + r31 + 5680u, base + r31 + 5504u, 176u);
      banjo::hot::Card(base, r31 + 2752u, 2752u);
      banjo::hot::Card(base, r31 + 5680u, 176u);
      if (set_target) {
        StoreGuestU32(base, r31 + 8740u, target_idx);
        banjo::hot::Card(base, r31 + 8740u, 4u);
      }
    }
  };

  auto call_eval = [&](uint32_t target_arg, uint32_t wp_count) {
    ctx.r1.u32 = new_r1;
    ctx.r3.u64 = r29;
    ctx.r4.u64 = r31;
    ctx.r5.u64 = r27;
    ctx.r6.u64 = r26;
    ctx.r7.u64 = r24;
    ctx.r8.u64 = target_arg;
    ctx.r9.u64 = wp_count;
    ctx.lr = 0x829F65C0u;
    if (!NativeSub829F5E10Body(ctx, base)) [[unlikely]] {
      __imp__sub_829F5E10(ctx, base);
    }
  };

  if (r28 != 0u) {
    ctx.r1.u32 = new_r1;
    ctx.r3.u64 = r29;
    ctx.r4.u64 = 0u;
    ctx.r5.u64 = r26;
    ctx.r6.u64 = r27;
    ctx.r7.u64 = r31;
    ctx.r8.u64 = r28;
    if (LoadGuestU32(base, r31 + 8736u) > 0u) {
      StoreGuestU32(base, r31 + 8740u, 0u);
      ctx.lr = 0x829F656Cu;
      if (!NativeSub829EBD20Body(ctx, base)) [[unlikely]]
        __imp__sub_829EBD20(ctx, base);
      const uint32_t t_idx = LoadGuestU32(base, r31 + 8740u);
      call_eval(t_idx, r28);
      accept_best(true, LoadGuestU32(base, r31 + 8740u));
    } else {
      ctx.lr = 0x829F65A0u;
      if (!NativeSub829EBDF8Body(ctx, base)) [[unlikely]]
        __imp__sub_829EBDF8(ctx, base);
      call_eval(0xFFFFFFFFu, r28);
      accept_best(false, 0u);
    }
  }

  const uint8_t flag_1434C = base[r29 + 0x1434Cu];
  const int32_t raw_cand_cap = REXCVAR_GET(dsf_ai_cand_limit);
  const uint32_t cand_cap = (raw_cand_cap > 0) ? static_cast<uint32_t>(raw_cand_cap) : 0u;
  if (flag_1434C == 0u && LoadGuestU32(base, r31 + 8736u) != 0u) {
    for (uint32_t r30 = 0u;;) {
      ctx.r1.u32 = new_r1;
      ctx.r3.u64 = r29;
      ctx.r4.u64 = r30;
      ctx.r5.u64 = r26;
      ctx.r6.u64 = r27;
      ctx.r7.u64 = r31;
      ctx.r8.u64 = 0u;
      ctx.lr = 0x829F6604u;
      if (!NativeSub829EBD20Body(ctx, base)) [[unlikely]]
        __imp__sub_829EBD20(ctx, base);

      call_eval(r30, 0u);
      accept_best(true, r30);

      // 100%-exact zero-cost early-exit: cur_cost < 0u is impossible and
      // best_is_old (r31+5501) is 0, so no later candidate can ever replace BEST.
      if (LoadGuestU32(base, r31 + 5492u) == 0u && base[r31 + 5501u] == 0u)
        break;

      ++r30;
      const uint32_t n_cand = LoadGuestU32(base, r31 + 8736u);
      const uint32_t max_cand = (cand_cap > 0u && cand_cap < n_cand) ? cand_cap : n_cand;
      if (r30 >= max_cand)
        break;
    }
  } else {
    uint32_t limit = 6u;
    if (flag_1434C == 0u && !(LoadGuestF32(base, r31 + 6688u) < LoadGuestF32(base, 0x820CB29Cu))) {
      limit = 5u;
    }
    if (cand_cap > 0u && limit > cand_cap) {
      limit = cand_cap;
    }
    for (uint32_t r30 = 0u; r30 < limit; ++r30) {
      ctx.r1.u32 = new_r1;
      ctx.r3.u64 = r29;
      ctx.r4.u64 = r30;
      ctx.r5.u64 = r26;
      ctx.r6.u64 = r27;
      ctx.r7.u64 = r31;
      ctx.r8.u64 = 0u;
      ctx.lr = 0x829F6688u;
      if (!NativeSub829EBDF8Body(ctx, base)) [[unlikely]]
        __imp__sub_829EBDF8(ctx, base);

      call_eval(0xFFFFFFFFu, 0u);
      accept_best(false, 0u);

      // 100%-exact zero-cost early-exit: eliminates up to 83% dead rollouts!
      if (LoadGuestU32(base, r31 + 5492u) == 0u && base[r31 + 5501u] == 0u)
        break;
    }
  }

  ctx.r1.u32 = new_r1;
  ctx.r3.u64 = r29;
  ctx.r4.u64 = r24;
  ctx.r5.u64 = r27 + 30720u;
  ctx.r6.u64 = r31 + 2752u;
  ctx.lr = 0x829F670Cu;
  __imp__sub_829F5CD8(ctx, base);

  // Exact tail big-endian AltiVec vperm from r31+3376 and {0,0,0,1.0f}
  // using guest mask at 0x8380D340 -> r31+5680.
  const uint8_t* const v45_be = base + ((r31 + 3376u) & ~0xFu);
  const uint8_t* const mask80 = base + 0x8380D340u;
  static constexpr uint8_t kVec0001BE[16] = {
      0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
      0x00, 0x00, 0x00, 0x00, 0x3F, 0x80, 0x00, 0x00,
  };
  const uint32_t out5680_ea = (r31 + 5680u) & ~0xFu;
  uint8_t* const dst5680 = base + out5680_ea;
  for (int b = 0; b < 16; ++b) {
    const uint8_t idx = mask80[b] & 0x1Fu;
    dst5680[b] = (idx < 16u) ? v45_be[idx] : kVec0001BE[idx - 16u];
  }
  banjo::hot::Card(base, out5680_ea, 16u);

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_829E8250);
DSF_HOT_DECL(sub_829E8250);
REX_HOOK_RAW(sub_829E8250) {
  if (!NativeSub829E8250Body(ctx, base)) [[unlikely]] {
    __imp__sub_829E8250(ctx, base);
  }
}

REX_EXTERN(__imp__sub_829EB370);
DSF_HOT_DECL(sub_829EB370);
REX_HOOK_RAW(sub_829EB370) {
  if (!NativeSub829EB370Body(ctx, base)) [[unlikely]] {
    __imp__sub_829EB370(ctx, base);
  }
}

REX_EXTERN(__imp__sub_829EB4F0);
DSF_HOT_DECL(sub_829EB4F0);
REX_HOOK_RAW(sub_829EB4F0) {
  if (!NativeSub829EB4F0Body(ctx, base)) [[unlikely]] {
    __imp__sub_829EB4F0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_829F5E10);
DSF_HOT_DECL(sub_829F5E10);
REX_HOOK_RAW(sub_829F5E10) {
  if (!NativeSub829F5E10Body(ctx, base)) [[unlikely]] {
    __imp__sub_829F5E10(ctx, base);
  }
}

REX_EXTERN(__imp__sub_829F6350);
DSF_HOT_DECL(sub_829F6350);
REX_HOOK_RAW(sub_829F6350) {
  if (!NativeSub829F6350Body(ctx, base)) [[unlikely]] {
    __imp__sub_829F6350(ctx, base);
  }
}

DSF_HOT_DECL(sub_829EBD20);
REX_HOOK_RAW(sub_829EBD20) {
  if (!NativeSub829EBD20Body(ctx, base)) [[unlikely]] {
    __imp__sub_829EBD20(ctx, base);
  }
}

DSF_HOT_DECL(sub_829EBDF8);
REX_HOOK_RAW(sub_829EBDF8) {
  if (!NativeSub829EBDF8Body(ctx, base)) [[unlikely]] {
    __imp__sub_829EBDF8(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 15. sub_829E1F98: AI steering heading/angle calculation (46 console samples
//     on AI workers, called 7x inside sub_829E6098). Replaces 142 VMX ops +
//     288B stack frame + 2 trig calls with pure scalar float math.
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot]] bool NativeSub829E1F98Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t cfg = ctx.r3.u32;
  const uint32_t state = ctx.r4.u32;
  const uint32_t out_ea = ctx.r7.u32;
  if (!PlainGuestRange(cfg, 56u) || !PlainGuestRange(state, 128u) || !PlainGuestRange(out_ea, 4u))
      [[unlikely]] {
    return false;
  }

  const float scale = static_cast<float>(ctx.f1.f64);
  const float dt = static_cast<float>(ctx.f2.f64);
  const float yaw = LoadGuestF32(base, state + 112u);
  const float yaw_rate = LoadGuestF32(base, state + 116u);
  const float max_steer = LoadGuestF32(base, cfg + 48u);
  if (max_steer == 0.0f) [[unlikely]]
    return false;

  const float angle = yaw_rate * dt + yaw;
  const float hx = std::sin(angle);
  const float hz = std::cos(angle);

  const float vx = ctx.v1.f32[3];
  const float vy = ctx.v1.f32[2];
  const float vz = ctx.v1.f32[1];

  float d = vx * hx + vz * hz;
  if (d > 1.0f) d = 1.0f;
  if (d < -1.0f) d = -1.0f;
  const float ang = std::acos(d);

  // Exact big-endian AltiVec vperm(heading, -heading, mask64) using base+0x8380D330.
  uint8_t h_be[16], nh_be[16], perp_be[16];
  StoreGuestVec4(h_be, 0u, hx, 0.0f, hz, 0.0f);
  StoreGuestVec4(nh_be, 0u, -hx, -0.0f, -hz, -0.0f);
  const uint8_t* const mask64 = base + 0x8380D330u;
  for (int b = 0; b < 16; ++b) {
    const uint8_t idx = mask64[b] & 0x1Fu;
    perp_be[b] = (idx < 16u) ? h_be[idx] : nh_be[idx - 16u];
  }
  float px, py, pz;
  LoadGuestF32x2(perp_be, px, py);
  pz = LoadGuestF32(perp_be, 8u);

  const float cross_dot = vx * px + vy * py + vz * pz;
  float steer = std::copysign(1.0f, cross_dot) * ang;
  if (steer > max_steer) steer = max_steer;
  if (steer < -max_steer) steer = -max_steer;

  const uint32_t v50_ea = (state + 16u) & ~0xFu;
  const uint32_t v52_ea = (state + 32u) & ~0xFu;
  float a0, a1, a2, b0, b1, b2;
  LoadGuestF32x2(base + v50_ea, a0, a1);
  a2 = LoadGuestF32(base, v50_ea + 8u);
  LoadGuestF32x2(base + v52_ea, b0, b1);
  b2 = LoadGuestF32(base, v52_ea + 8u);
  if (a0 * b0 + a1 * b1 + a2 * b2 < 0.0f) {
    steer = -steer;
  }

  float out = (steer / max_steer) * scale;
  if (out > 1.0f) out = 1.0f;
  if (out < -1.0f) out = -1.0f;
  StoreGuestF32(base, out_ea, out);
  banjo::hot::Card(base, out_ea, 4u);
  return true;
}

// ---------------------------------------------------------------------------
// 16. Render Worker Frustum / Visibility Culling Native Hooks (136 console
//     samples combined across the 4 render workers!):
//     - sub_82651F68 (34 samples, 536 VMX ops): quantized int16 OBB batch cull
//       with 100%-exact skip of already-culled boxes (vis_flags[i] == 0).
//     - sub_826526D0 (30 samples, 189 VMX ops): 8-corner AABB vs plane AND.
//     - sub_82653580 (28 samples, 149 VMX ops): 3-plane intersection (called
//       in sub_82653C18's 61-sample triple loop!).
//     - sub_82652850 (22 samples, 347 VMX ops): OBB vs SoA frustum vertices.
//     - sub_82864608 (22 samples): 5-level LOD threshold selector.
// ---------------------------------------------------------------------------
[[gnu::hot]] bool NativeSub82651F68Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t plane_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t boxes_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t count = ctx.r5.u32;
  const uint32_t flags_ea = ctx.r6.u32;
  const bool keep_existing = (ctx.r7.u32 & 0xFFu) != 0u;

  if (count == 0u) [[unlikely]]
    return true;
  if (count > 65536u || !PlainGuestRange(plane_ea, 16u) ||
      !PlainGuestRange(boxes_ea, count << 5) || !PlainGuestRange(flags_ea, count)) [[unlikely]] {
    return false;
  }

  float px, py, pz, pw;
  LoadGuestF32x2(base + plane_ea, px, py);
  LoadGuestF32x2(base + plane_ea + 8u, pz, pw);

  uint8_t* __restrict flags = base + flags_ea;
  const uint8_t* __restrict box_ptr = base + boxes_ea;

  auto load_s16 = [](const uint8_t* p, uint32_t off) -> float {
    uint16_t raw;
    std::memcpy(&raw, p + off, 2);
    return static_cast<float>(static_cast<int16_t>(__builtin_bswap16(raw)));
  };
  auto float_bits = [](float f) -> uint32_t {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
  };
  auto bits_float = [](uint32_t u) -> float {
    float f;
    std::memcpy(&f, &u, 4);
    return f;
  };

  for (uint32_t i = 0u; i < count; ++i, box_ptr += 32u) {
    if (keep_existing && flags[i] == 0u)
      continue;

    const float a0x = px * load_s16(box_ptr, 0u);
    const float a0y = py * load_s16(box_ptr, 2u);
    const float a0z = pz * load_s16(box_ptr, 4u);
    const float a0w = pw * load_s16(box_ptr, 6u);

    const float a1x = px * load_s16(box_ptr, 8u);
    const float a1y = py * load_s16(box_ptr, 10u);
    const float a1z = pz * load_s16(box_ptr, 12u);
    const float a1w = pw * load_s16(box_ptr, 14u);

    const float a2x = px * load_s16(box_ptr, 16u);
    const float a2y = py * load_s16(box_ptr, 18u);
    const float a2z = pz * load_s16(box_ptr, 20u);
    const float a2w = pw * load_s16(box_ptr, 22u);

    const float a3x = px * load_s16(box_ptr, 24u);
    const float a3y = py * load_s16(box_ptr, 26u);
    const float a3z = pz * load_s16(box_ptr, 28u);
    const float a3w = pw * load_s16(box_ptr, 30u);

    const float b1x = a0x + a1x, b1y = a0y + a1y, b1z = a0z + a1z, b1w = a0w + a1w;
    const float b2x = a0x + a2x, b2y = a0y + a2y, b2z = a0z + a2z, b2w = a0w + a2w;
    const float b3x = a0x + a3x, b3y = a0y + a3y, b3z = a0z + a3z, b3w = a0w + a3w;
    const float b12x = b1x + a2x, b12y = b1y + a2y, b12z = b1z + a2z, b12w = b1w + a2w;
    const float b13x = b1x + a3x, b13y = b1y + a3y, b13z = b1z + a3z, b13w = b1w + a3w;
    const float b23x = b2x + a3x, b23y = b2y + a3y, b23z = b2z + a3z, b23w = b2w + a3w;
    const float b123x = b12x + a3x, b123y = b12y + a3y, b123z = b12z + a3z, b123w = b12w + a3w;

    const float c0 = ((a0x + a0y) + a0z) + a0w;
    const float c1 = ((b2x + b2y) + b2z) + b2w;
    const float c2 = ((b1x + b1y) + b1z) + b1w;
    const float c3 = ((b12x + b12y) + b12z) + b12w;
    const float c4 = ((b3x + b3y) + b3z) + b3w;
    const float c5 = ((b23x + b23y) + b23z) + b23w;
    const float c6 = ((b13x + b13y) + b13z) + b13w;
    const float c7 = ((b123x + b123y) + b123z) + b123w;

    const bool vis =
        (bits_float(float_bits(c0) & float_bits(c4)) >= 0.0f) ||
        (bits_float(float_bits(c1) & float_bits(c5)) >= 0.0f) ||
        (bits_float(float_bits(c2) & float_bits(c6)) >= 0.0f) ||
        (bits_float(float_bits(c3) & float_bits(c7)) >= 0.0f);

    flags[i] = keep_existing ? static_cast<uint8_t>((flags[i] & (vis ? 1u : 0u)) & 1u)
                             : static_cast<uint8_t>(vis ? 1u : 0u);
  }

  banjo::hot::Card(base, flags_ea, count);
  return true;
}

[[gnu::hot]] bool NativeSub826526D0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t out_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t plane_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t aabb_ea = ctx.r5.u32 & ~0xFu;

  if (!PlainGuestRange(out_ea, 16u) || !PlainGuestRange(plane_ea, 16u) ||
      !PlainGuestRange(aabb_ea, 32u)) [[unlikely]] {
    return false;
  }

  float px, py, pz, pw, ax, ay, az, aw, bx, by, bz, bw;
  LoadGuestF32x2(base + plane_ea, px, py);
  LoadGuestF32x2(base + plane_ea + 8u, pz, pw);
  LoadGuestF32x2(base + aabb_ea, ax, ay);
  LoadGuestF32x2(base + aabb_ea + 8u, az, aw);
  LoadGuestF32x2(base + aabb_ea + 16u, bx, by);
  LoadGuestF32x2(base + aabb_ea + 24u, bz, bw);

  if (bw != aw) [[unlikely]]
    return false;

  const float x0 = px * ax;
  const float y0 = py * ay;
  const float z0 = pz * az;
  const float w0 = pw * aw;
  const float x1 = x0 + px * (bx - ax);
  const float y1 = y0 + py * (by - ay);
  const float z1 = z0 + pz * (bz - az);

  auto fbits = [](float f) -> uint32_t {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
  };
  const uint32_t res =
      fbits(((x0 + y0) + z0) + w0) &
      fbits(((x0 + y1) + z0) + w0) &
      fbits(((x1 + y0) + z0) + w0) &
      fbits(((x1 + y1) + z0) + w0) &
      fbits(((x0 + y0) + z1) + w0) &
      fbits(((x0 + y1) + z1) + w0) &
      fbits(((x1 + y0) + z1) + w0) &
      fbits(((x1 + y1) + z1) + w0);

  const uint32_t raw = __builtin_bswap32(res);
  StoreGuestU32Raw(base, out_ea + 0u, raw);
  StoreGuestU32Raw(base, out_ea + 4u, raw);
  StoreGuestU32Raw(base, out_ea + 8u, raw);
  StoreGuestU32Raw(base, out_ea + 12u, raw);
  banjo::hot::Card(base, out_ea, 16u);
  return true;
}

[[gnu::hot]] bool NativeSub82653580Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t ok_ea = ctx.r3.u32;
  if (!PlainGuestRange(ok_ea, 1u)) [[unlikely]]
    return false;

  const float a0 = ctx.v1.f32[3], a1 = ctx.v1.f32[2], a2 = ctx.v1.f32[1], a3 = ctx.v1.f32[0];
  const float b0 = ctx.v2.f32[3], b1 = ctx.v2.f32[2], b2 = ctx.v2.f32[1], b3 = ctx.v2.f32[0];
  const float c0 = ctx.v3.f32[3], c1 = ctx.v3.f32[2], c2 = ctx.v3.f32[1], c3 = ctx.v3.f32[0];

  const float n23x = b1 * c2 - b2 * c1;
  const float n23y = b2 * c0 - b0 * c2;
  const float n23z = b0 * c1 - b1 * c0;

  const float det = a0 * n23x + a1 * n23y + a2 * n23z;
  const float eps = LoadGuestF32(base, 0x820CB334u);  // 1e-5f
  if (std::fabs(det) <= eps) {
    base[ok_ea] = 0u;
    banjo::hot::Card(base, ok_ea, 1u);
    ctx.v1.u32[3] = 0x7F7FFFFFu;
    ctx.v1.u32[2] = 0x7F7FFFFFu;
    ctx.v1.u32[1] = 0x7F7FFFFFu;
    ctx.v1.u32[0] = 0x3F800000u;
    return true;
  }

  const float inv_det = 1.0f / det;
  const float n31x = c1 * a2 - c2 * a1;
  const float n31y = c2 * a0 - c0 * a2;
  const float n31z = c0 * a1 - c1 * a0;

  const float n12x = a1 * b2 - a2 * b1;
  const float n12y = a2 * b0 - a0 * b2;
  const float n12z = a0 * b1 - a1 * b0;

  const float sx = b3 * n31x + a3 * n23x + c3 * n12x;
  const float sy = b3 * n31y + a3 * n23y + c3 * n12y;
  const float sz = b3 * n31z + a3 * n23z + c3 * n12z;

  base[ok_ea] = 1u;
  banjo::hot::Card(base, ok_ea, 1u);
  ctx.v1.f32[3] = (-sx) * inv_det;
  ctx.v1.f32[2] = (-sy) * inv_det;
  ctx.v1.f32[1] = (-sz) * inv_det;
  ctx.v1.f32[0] = 1.0f;
  return true;
}

[[gnu::hot]] bool NativeSub82652850Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t frustum_ea = ctx.r3.u32;
  if (!PlainGuestRange(frustum_ea, 388u)) [[unlikely]]
    return false;

  const uint32_t n_verts = LoadGuestU32(base, frustum_ea + 384u);
  const uint32_t r7 = (n_verts * 3u) >> 2;
  const uint32_t n_blocks = (r7 != 0u) ? ((r7 - 1u) / 3u + 1u) : 0u;
  if (n_blocks > 64u || (n_blocks != 0u && !PlainGuestRange(frustum_ea + 144u, n_blocks * 48u)))
      [[unlikely]] {
    return false;
  }

  if (n_blocks == 0u) [[unlikely]] {
    // When r7 == 0, v60 remains all-ones so the first plane immediately returns 0.
    ctx.r3.u64 = 0u;
    return true;
  }

  const float o_x = ctx.v1.f32[3], o_y = ctx.v1.f32[2], o_z = ctx.v1.f32[1], o_w = ctx.v1.f32[0];
  const float e1x = ctx.v2.f32[3], e1y = ctx.v2.f32[2], e1z = ctx.v2.f32[1], e1w = ctx.v2.f32[0];
  const float e2x = ctx.v3.f32[3], e2y = ctx.v3.f32[2], e2z = ctx.v3.f32[1], e2w = ctx.v3.f32[0];
  const float e3x = ctx.v4.f32[3], e3y = ctx.v4.f32[2], e3z = ctx.v4.f32[1], e3w = ctx.v4.f32[0];

  const float fx = ((o_x + e1x) + e2x) + e3x;
  const float fy = ((o_y + e1y) + e2y) + e3y;
  const float fz = ((o_z + e1z) + e2z) + e3z;
  const float fw = ((o_w + e1w) + e2w) + e3w;

  const float n0x = e1y * e2z - e1z * e2y;
  const float n0y = e1z * e2x - e1x * e2z;
  const float n0z = e1x * e2y - e1y * e2x;

  const float n1x = e3y * e1z - e3z * e1y;
  const float n1y = e3z * e1x - e3x * e1z;
  const float n1z = e3x * e1y - e3y * e1x;

  const float n2x = e2y * e3z - e2z * e3y;
  const float n2y = e2z * e3x - e2x * e3z;
  const float n2z = e2x * e3y - e2y * e3x;

  float planes[6][4] = {
      { n0x,  n0y,  n0z, -(n0x * o_x + n0y * o_y + n0z * o_z)},
      { n1x,  n1y,  n1z, -(n1x * o_x + n1y * o_y + n1z * o_z)},
      { n2x,  n2y,  n2z, -(n2x * o_x + n2y * o_y + n2z * o_z)},
      {-n0x, -n0y, -n0z,  (n0x * fx + n0y * fy + n0z * fz)},
      {-n1x, -n1y, -n1z,  (n1x * fx + n1y * fy + n1z * fz)},
      {-n2x, -n2y, -n2z,  (n2x * fx + n2y * fy + n2z * fz)},
  };

  const float orient = planes[0][0] * fx + planes[0][1] * fy + planes[0][2] * fz + planes[0][3] * fw;
  if (std::signbit(orient)) {
    for (int p = 0; p < 6; ++p) {
      planes[p][0] = -planes[p][0];
      planes[p][1] = -planes[p][1];
      planes[p][2] = -planes[p][2];
      planes[p][3] = -planes[p][3];
    }
  }

  const uint8_t* const soa_base = base + ((frustum_ea + 144u) & ~0xFu);
  for (int p = 0; p < 6; ++p) {
    const float px = planes[p][0];
    const float py = planes[p][1];
    const float pz = planes[p][2];
    const float pw = planes[p][3];
    bool all_neg = true;
    const uint8_t* blk = soa_base;
    for (uint32_t b = 0u; b < n_blocks; ++b, blk += 48u) {
      float x0, x1, x2, x3, y0, y1, y2, y3, z0, z1, z2, z3;
      LoadGuestF32x2(blk + 0u, x0, x1);
      LoadGuestF32x2(blk + 8u, x2, x3);
      LoadGuestF32x2(blk + 16u, y0, y1);
      LoadGuestF32x2(blk + 24u, y2, y3);
      LoadGuestF32x2(blk + 32u, z0, z1);
      LoadGuestF32x2(blk + 40u, z2, z3);
      if (!(0.0f > (x0 * px + (y0 * py + (z0 * pz + pw)))) ||
          !(0.0f > (x1 * px + (y1 * py + (z1 * pz + pw)))) ||
          !(0.0f > (x2 * px + (y2 * py + (z2 * pz + pw)))) ||
          !(0.0f > (x3 * px + (y3 * py + (z3 * pz + pw))))) {
        all_neg = false;
        break;
      }
    }
    if (all_neg) {
      ctx.r3.u64 = 0u;
      return true;
    }
  }

  ctx.r3.u64 = 1u;
  return true;
}

[[gnu::hot]] bool NativeSub82864608Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t table_ea = ctx.r3.u32;
  const uint32_t group_idx = ctx.r4.u32;
  const uint32_t out_blend_ea = ctx.r6.u32;
  const uint32_t out_u32_ea = ctx.r7.u32;
  const uint32_t scale_table_ea = ctx.r8.u32;
  const float metric = static_cast<float>(ctx.f1.f64);

  const uint32_t first_ea = table_ea + (group_idx * 5u) * 20u;
  if (!PlainGuestRange(first_ea, 100u) || !PlainGuestRange(out_blend_ea, 4u) ||
      !PlainGuestRange(out_u32_ea, 4u)) [[unlikely]] {
    return false;
  }

  StoreGuestU32(base, out_u32_ea, 2u);
  uint32_t entry_ea = first_ea;
  for (uint32_t i = 0u; i < 5u; ++i, entry_ea += 20u) {
    float val = metric;
    if (scale_table_ea != 0u) {
      const uint32_t idx = LoadGuestU32(base, entry_ea + 12u) + 20u;
      const uint32_t sc_ea = scale_table_ea + (idx << 2);
      if (!PlainGuestRange(sc_ea, 4u)) [[unlikely]]
        return false;
      val = LoadGuestF32(base, sc_ea) * metric;
    }
    const float thresh = LoadGuestF32(base, entry_ea + 0u);
    if (!(val < thresh)) {
      const float div = LoadGuestF32(base, entry_ea + 4u);
      const float ratio = (val - thresh) / div;
      const float blend = ((1.0f - ratio) >= 0.0f) ? ratio : 1.0f;
      StoreGuestF32(base, out_blend_ea, blend);
      StoreGuestU32(base, out_u32_ea, LoadGuestU32(base, entry_ea + 16u));
      banjo::hot::Card(base, out_blend_ea, 4u);
      banjo::hot::Card(base, out_u32_ea, 4u);
      ctx.r3.u64 = LoadGuestU32(base, entry_ea + 8u);
      return true;
    }
  }

  StoreGuestF32(base, out_blend_ea, 0.0f);
  banjo::hot::Card(base, out_blend_ea, 4u);
  banjo::hot::Card(base, out_u32_ea, 4u);
  ctx.r3.u64 = 0u;
  return true;
}

// ---------------------------------------------------------------------------
// 17. Audio Thread Wwise DSP Native Hooks (61 console samples on Audio thread):
//     - sub_824443C0 (41 samples, 149 VMX ops): NEON 4-wide channel mix-add
//       with constant gain or linear per-sample ramp.
//     - sub_824AAD38 (20 samples): multi-channel 2nd-order Biquad IIR filter.
// ---------------------------------------------------------------------------
[[gnu::hot]] bool NativeSub824443C0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t cnt_ea = ctx.r3.u32;
  const uint32_t src_ea = ctx.r4.u32;
  const uint32_t dst_ea = ctx.r5.u32;
  const float gain = static_cast<float>(ctx.f1.f64);
  const float delta = static_cast<float>(ctx.f2.f64);

  if (!PlainGuestRange(cnt_ea, 2u)) [[unlikely]]
    return false;
  const uint32_t n = LoadGuestU16(base, cnt_ea);
  if (n == 0u || (n & 15u) != 0u || (src_ea & 15u) != 0u || (dst_ea & 15u) != 0u) [[unlikely]]
    return false;
  const uint32_t bytes = n << 2;
  if (!PlainGuestRange(src_ea, bytes) || !PlainGuestRange(dst_ea, bytes)) [[unlikely]]
    return false;

  if (delta == 0.0f && gain == 0.0f)
    return true;

  const uint8_t* __restrict src = base + src_ea;
  uint8_t* __restrict dst = base + dst_ea;

#if defined(__aarch64__)
  auto load_be4 = [](const uint8_t* p) -> float32x4_t {
    return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(p)));
  };
  auto store_be4 = [](uint8_t* p, float32x4_t v) {
    vst1q_u8(p, vrev32q_u8(vreinterpretq_u8_f32(v)));
  };

  if (delta == 0.0f) {
    if (gain == 1.0f) {
      for (uint32_t off = 0u; off < bytes; off += 64u) {
        if (off + 128u < bytes) {
          __builtin_prefetch(src + off + 128u, 0, 3);
          __builtin_prefetch(dst + off + 128u, 1, 3);
        }
        store_be4(dst + off + 0u,  vaddq_f32(load_be4(dst + off + 0u),  load_be4(src + off + 0u)));
        store_be4(dst + off + 16u, vaddq_f32(load_be4(dst + off + 16u), load_be4(src + off + 16u)));
        store_be4(dst + off + 32u, vaddq_f32(load_be4(dst + off + 32u), load_be4(src + off + 32u)));
        store_be4(dst + off + 48u, vaddq_f32(load_be4(dst + off + 48u), load_be4(src + off + 48u)));
      }
    } else {
      const float32x4_t g = vdupq_n_f32(gain);
      for (uint32_t off = 0u; off < bytes; off += 64u) {
        if (off + 128u < bytes) {
          __builtin_prefetch(src + off + 128u, 0, 3);
          __builtin_prefetch(dst + off + 128u, 1, 3);
        }
        store_be4(dst + off + 0u,  vfmaq_f32(load_be4(dst + off + 0u),  load_be4(src + off + 0u),  g));
        store_be4(dst + off + 16u, vfmaq_f32(load_be4(dst + off + 16u), load_be4(src + off + 16u), g));
        store_be4(dst + off + 32u, vfmaq_f32(load_be4(dst + off + 32u), load_be4(src + off + 32u), g));
        store_be4(dst + off + 48u, vfmaq_f32(load_be4(dst + off + 48u), load_be4(src + off + 48u), g));
      }
    }
  } else {
    const float g_init[4] = {gain, gain + delta, gain + delta * 2.0f, gain + delta * 3.0f};
    const float32x4_t step4 = vdupq_n_f32(delta * 4.0f);
    const float32x4_t step16 = vdupq_n_f32(delta * 16.0f);
    float32x4_t g0 = vld1q_f32(g_init);
    float32x4_t g1 = vaddq_f32(g0, step4);
    float32x4_t g2 = vaddq_f32(g1, step4);
    float32x4_t g3 = vaddq_f32(g2, step4);
    for (uint32_t off = 0u; off < bytes; off += 64u) {
      if (off + 128u < bytes) {
        __builtin_prefetch(src + off + 128u, 0, 3);
        __builtin_prefetch(dst + off + 128u, 1, 3);
      }
      store_be4(dst + off + 0u,  vfmaq_f32(load_be4(dst + off + 0u),  load_be4(src + off + 0u),  g0));
      store_be4(dst + off + 16u, vfmaq_f32(load_be4(dst + off + 16u), load_be4(src + off + 16u), g1));
      store_be4(dst + off + 32u, vfmaq_f32(load_be4(dst + off + 32u), load_be4(src + off + 32u), g2));
      store_be4(dst + off + 48u, vfmaq_f32(load_be4(dst + off + 48u), load_be4(src + off + 48u), g3));
      g0 = vaddq_f32(g0, step16);
      g1 = vaddq_f32(g1, step16);
      g2 = vaddq_f32(g2, step16);
      g3 = vaddq_f32(g3, step16);
    }
  }
#else
  if (delta == 0.0f) {
    for (uint32_t i = 0u; i < n; ++i) {
      const float s = LoadGuestF32(src, i << 2);
      const float d = LoadGuestF32(dst, i << 2);
      StoreGuestF32(dst, i << 2, d + s * gain);
    }
  } else {
    float g = gain;
    for (uint32_t i = 0u; i < n; ++i, g += delta) {
      const float s = LoadGuestF32(src, i << 2);
      const float d = LoadGuestF32(dst, i << 2);
      StoreGuestF32(dst, i << 2, d + s * g);
    }
  }
#endif

  banjo::hot::Card(base, dst_ea, bytes);
  return true;
}

[[gnu::hot]] bool NativeSub824AAD38Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t buf_ea = ctx.r3.u32;
  const uint32_t coef_ea = ctx.r4.u32;
  const uint32_t mem_ea = ctx.r5.u32;
  const uint32_t num_ch = ctx.r6.u32;

  if (num_ch == 0u)
    return true;
  if (num_ch > 16u || !PlainGuestRange(buf_ea, 16u) ||
      !PlainGuestRange(coef_ea, 20u) || !PlainGuestRange(mem_ea, num_ch << 4)) [[unlikely]] {
    return false;
  }

  const float b0 = LoadGuestF32(base, coef_ea + 0u);
  const float b1 = LoadGuestF32(base, coef_ea + 4u);
  const float b2 = LoadGuestF32(base, coef_ea + 8u);
  const float a1 = LoadGuestF32(base, coef_ea + 12u);
  const float a2 = LoadGuestF32(base, coef_ea + 16u);

  const uint32_t data_ea = LoadGuestU32(base, buf_ea + 0u);
  const uint32_t max_frames = LoadGuestU16(base, buf_ea + 12u);
  const uint32_t valid_frames = LoadGuestU16(base, buf_ea + 14u);
  if (valid_frames == 0u)
    return true;
  if (valid_frames > 65536u || max_frames < valid_frames ||
      !PlainGuestRange(data_ea, (num_ch * max_frames) << 2)) [[unlikely]] {
    return false;
  }

  for (uint32_t ch = 0u; ch < num_ch; ++ch) {
    const uint32_t m_ea = mem_ea + (ch << 4);
    float x1 = LoadGuestF32(base, m_ea + 0u);
    float x2 = LoadGuestF32(base, m_ea + 4u);
    float y1 = LoadGuestF32(base, m_ea + 8u);
    float y2 = LoadGuestF32(base, m_ea + 12u);

    const uint32_t ch_ea = data_ea + ((ch * max_frames) << 2);
    uint8_t* __restrict p = base + ch_ea;
    for (uint32_t k = 0u; k < valid_frames; ++k) {
      const float x0 = LoadGuestF32(p, k << 2);
      const float y0 = (((x0 * b0 + x2 * b2) + x1 * b1) + y2 * a2) + y1 * a1;
      x2 = x1;
      x1 = x0;
      y2 = y1;
      y1 = y0;
      StoreGuestF32(p, k << 2, y0);
    }

    StoreGuestF32(base, m_ea + 0u, x1);
    StoreGuestF32(base, m_ea + 4u, x2);
    StoreGuestF32(base, m_ea + 8u, y1);
    StoreGuestF32(base, m_ea + 12u, y2);
    banjo::hot::Card(base, ch_ea, valid_frames << 2);
  }
  banjo::hot::Card(base, mem_ea, num_ch << 4);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_829E1F98);
DSF_HOT_DECL(sub_829E1F98);
REX_HOOK_RAW(sub_829E1F98) {
  if (!NativeSub829E1F98Body(ctx, base)) [[unlikely]] {
    __imp__sub_829E1F98(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82651F68);
DSF_HOT_DECL(sub_82651F68);
REX_HOOK_RAW(sub_82651F68) {
  if (!NativeSub82651F68Body(ctx, base)) [[unlikely]] {
    __imp__sub_82651F68(ctx, base);
  }
}

REX_EXTERN(__imp__sub_826526D0);
DSF_HOT_DECL(sub_826526D0);
REX_HOOK_RAW(sub_826526D0) {
  if (!NativeSub826526D0Body(ctx, base)) [[unlikely]] {
    __imp__sub_826526D0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82653580);
DSF_HOT_DECL(sub_82653580);
REX_HOOK_RAW(sub_82653580) {
  if (!NativeSub82653580Body(ctx, base)) [[unlikely]] {
    __imp__sub_82653580(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82652850);
DSF_HOT_DECL(sub_82652850);
REX_HOOK_RAW(sub_82652850) {
  if (!NativeSub82652850Body(ctx, base)) [[unlikely]] {
    __imp__sub_82652850(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82864608);
DSF_HOT_DECL(sub_82864608);
REX_HOOK_RAW(sub_82864608) {
  if (!NativeSub82864608Body(ctx, base)) [[unlikely]] {
    __imp__sub_82864608(ctx, base);
  }
}

REX_EXTERN(__imp__sub_824443C0);
DSF_HOT_DECL(sub_824443C0);
REX_HOOK_RAW(sub_824443C0) {
  if (!NativeSub824443C0Body(ctx, base)) [[unlikely]] {
    __imp__sub_824443C0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_824AAD38);
DSF_HOT_DECL(sub_824AAD38);
REX_HOOK_RAW(sub_824AAD38) {
  if (!NativeSub824AAD38Body(ctx, base)) [[unlikely]] {
    __imp__sub_824AAD38(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 17. X-Ray Stack-Sampled Pure-VMX & DSP Leaf Hooks:
//     - sub_829DF870 (6.5% / 111 AI samples, 339 VMX ops, 0 calls):
//       Closest road segment query with interpolated road-width clamping.
//     - sub_829DFAB0 (4.8% / 83 AI samples, 640 VMX ops, 0 calls):
//       Closest polyline segment query + signed lateral offset.
//     - sub_82653C18 (315 samples: 224 Render Workers + 91 Main XThread,
//       103 VMX ops): Convex frustum/polyhedron vertex extraction from <=8 planes.
//     - sub_82471A18 (3.2% / 53 Audio samples, 95 VMX ops, 0 calls):
//       Wwise 16-bit PCM mono 16.16 fixed-point linear audio resampler.
// ---------------------------------------------------------------------------
namespace {

[[gnu::hot, gnu::always_inline]] inline bool DecodeWordPermMask(const uint8_t* mask_be,
                                                                uint8_t sel[4]) {
  for (uint32_t w = 0; w < 4u; ++w) {
    const uint8_t b0 = mask_be[w * 4u + 0u] & 0x1Fu;
    if ((b0 & 3u) != 0u || (mask_be[w * 4u + 1u] & 0x1Fu) != b0 + 1u ||
        (mask_be[w * 4u + 2u] & 0x1Fu) != b0 + 2u || (mask_be[w * 4u + 3u] & 0x1Fu) != b0 + 3u)
        [[unlikely]] {
      return false;
    }
    sel[w] = static_cast<uint8_t>(b0 >> 2);
  }
  return true;
}

[[gnu::hot]] bool NativeSub829DF870Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t out_t_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t out_lat_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_idx_ea = ctx.r6.u32 & ~3u;

  if (!PlainGuestRange(obj, 1124u) || !PlainGuestRange(out_t_ea, 16u) ||
      !PlainGuestRange(out_lat_ea, 16u) || !PlainGuestRange(out_idx_ea, 4u)) [[unlikely]] {
    return false;
  }

  const int32_t n = static_cast<int32_t>(LoadGuestU32(base, obj + 1120u));
  const float kFltMax = LoadGuestF32(base, 0x82B15F20u);

  if (n <= 0) {
    StoreGuestVec4(base, out_t_ea, kFltMax, kFltMax, kFltMax, kFltMax);
    StoreGuestVec4(base, out_lat_ea, kFltMax, kFltMax, kFltMax, kFltMax);
    StoreGuestU32(base, out_idx_ea, 0xFFFFFFFFu);
    banjo::hot::Card(base, out_t_ea, 16u);
    banjo::hot::Card(base, out_lat_ea, 16u);
    banjo::hot::Card(base, out_idx_ea, 4u);
    return true;
  }

  if (n > 70 || !PlainGuestRange(obj, 1140u + static_cast<uint32_t>(n) * 12u)) [[unlikely]]
    return false;

  uint8_t m64[4], m80[4], m96[4];
  if (!DecodeWordPermMask(base + 0x8380D330u, m64) ||
      !DecodeWordPermMask(base + 0x8380D340u, m80) ||
      !DecodeWordPermMask(base + 0x8380D350u, m96)) [[unlikely]] {
    return false;
  }

  const float q0 = ctx.v1.f32[3];
  const float q1 = ctx.v1.f32[2];
  const float q2 = ctx.v1.f32[1];
  const float q3 = ctx.v1.f32[0];

  int32_t best_idx = -1;
  float best_t = kFltMax;
  float best_dist2 = kFltMax;
  float best_lat = kFltMax;

  uint32_t seg_ea = obj;
  uint32_t meta_ea = obj + 1140u;

  for (int32_t k = 0; k < n; ++k, seg_ea += 16u, meta_ea += 12u) {
    const uint8_t zone_idx = base[meta_ea + 4u];
    const uint32_t zone_base = obj + static_cast<uint32_t>(zone_idx) * 976u;
    if (!PlainGuestRange(zone_base + 1968u, 992u)) [[unlikely]]
      return false;

    const uint32_t cnt_a = LoadGuestU32(base, zone_base + 2460u);
    const uint32_t cnt_b = LoadGuestU32(base, zone_base + 2948u);
    if (cnt_a > 41u || cnt_b > 41u) [[unlikely]]
      return false;

    float s0, s1, s2, s3;
    LoadGuestF32x2(base + (seg_ea & ~0xFu), s0, s1);
    LoadGuestF32x2(base + (seg_ea & ~0xFu) + 8u, s2, s3);

    const float ab_dir[8] = {s0, s1, s2, s3, 0.0f, 0.0f, 0.0f, 0.0f};
    const float d0 = ab_dir[m96[0]];
    const float d1 = ab_dir[m96[1]];
    const float d2 = ab_dir[m96[2]];
    const float d3 = ab_dir[m96[3]];

    const float ab_orig[8] = {s0, s1, s2, s3, 0.0f, 0.0f, 0.0f, 1.0f};
    const float o0 = ab_orig[m80[0]];
    const float o1 = ab_orig[m80[1]];
    const float o2 = ab_orig[m80[2]];
    const float o3 = ab_orig[m80[3]];

    const float f_start = LoadGuestF32(base, meta_ea - 4u);
    const float f_end = LoadGuestF32(base, meta_ea);
    const float span = f_end - f_start;

    const float dir_len2_4 = d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;
    const float dir_len2_3 = d0 * d0 + d1 * d1 + d2 * d2;

    const float df0 = q0 - o0;
    const float df1 = q1 - o1;
    const float df2 = q2 - o2;
    const float df3 = q3 - o3;
    const float dot_dd = df0 * d0 + df1 * d1 + df2 * d2 + df3 * d3;

    const float inv_len2_4 =
        (dir_len2_4 != 0.0f) ? (1.0f / dir_len2_4) : std::numeric_limits<float>::infinity();
    const float t_raw = dot_dd * inv_len2_4;
    float t_clamped = (t_raw < 1.0f) ? t_raw : 1.0f;
    t_clamped = (t_clamped > 0.0f) ? t_clamped : 0.0f;

    const float u_raw = t_raw * span + f_start;
    float u_clamped = (u_raw < 1.0f) ? u_raw : 1.0f;
    u_clamped = (u_clamped > 0.0f) ? u_clamped : 0.0f;

    const float del0 = q0 - (d0 * t_clamped + o0);
    const float del1 = q1 - (d1 * t_clamped + o1);
    const float del2 = q2 - (d2 * t_clamped + o2);
    const float del3 = q3 - (d3 * t_clamped + o3);

    const float inv_len3 = (dir_len2_3 != 0.0f) ? (1.0f / std::sqrt(dir_len2_3))
                                                : std::numeric_limits<float>::infinity();
    const float dn0 = d0 * inv_len3;
    const float dn1 = d1 * inv_len3;
    const float dn2 = d2 * inv_len3;
    const float ab_perp[8] = {dn0, dn1, dn2, 0.0f, -dn0, -dn1, -dn2, -0.0f};
    const float p0 = ab_perp[m64[0]];
    const float p1 = ab_perp[m64[1]];
    const float p2 = ab_perp[m64[2]];
    const float p3 = ab_perp[m64[3]];

    const float lat = del0 * p0 + del1 * p1 + del2 * p2;

    const uint32_t r10 = zone_base + 1980u;
    const float w_a1 = LoadGuestF32(base, r10 + 972u);
    const float w_a0 = LoadGuestF32(base, r10 + 484u);
    const float w_b0 = LoadGuestF32(base, r10 + cnt_a * 12u - 12u);
    const float w_b1 = LoadGuestF32(base, r10 + 488u + cnt_b * 12u - 12u);

    const float one_m_u = 1.0f - u_clamped;
    const float w_pos = u_clamped * w_a1 + one_m_u * w_a0;
    const float w_neg = u_clamped * w_b1 + one_m_u * w_b0;

    float v0, v1, v2, v3;
    if (lat > 0.0f) {
      const float abs_wpos = std::fabs(w_pos);
      const float shift = (lat < abs_wpos) ? lat : abs_wpos;
      v0 = del0 - p0 * shift;
      v1 = del1 - p1 * shift;
      v2 = del2 - p2 * shift;
      v3 = del3 - p3 * shift;
    } else {
      const float abs_lat = std::fabs(lat);
      const float shift = (abs_lat < w_neg) ? abs_lat : w_neg;
      v0 = del0 + p0 * shift;
      v1 = del1 + p1 * shift;
      v2 = del2 + p2 * shift;
      v3 = del3 + p3 * shift;
    }

    const float dist2 = v0 * v0 + v1 * v1 + v2 * v2 + v3 * v3;
    if (best_dist2 > dist2) {
      best_dist2 = dist2;
      best_idx = k;
      best_t = t_raw;
      best_lat = lat;
    }
  }

  StoreGuestVec4(base, out_t_ea, best_t, best_t, best_t, best_t);
  StoreGuestVec4(base, out_lat_ea, best_lat, best_lat, best_lat, best_lat);
  StoreGuestU32(base, out_idx_ea, static_cast<uint32_t>(best_idx));
  banjo::hot::Card(base, out_t_ea, 16u);
  banjo::hot::Card(base, out_lat_ea, 16u);
  banjo::hot::Card(base, out_idx_ea, 4u);
  return true;
}

[[gnu::hot]] bool NativeSub829DFAB0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t out_lat_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t out_dist2_ea = ctx.r5.u32 & ~0xFu;
  const uint32_t out_idx_ea = ctx.r6.u32 & ~3u;

  if (!PlainGuestRange(obj + 75104u, 4u) || !PlainGuestRange(out_idx_ea, 4u)) [[unlikely]]
    return false;

  const int32_t n = static_cast<int32_t>(LoadGuestU32(base, obj + 75104u));
  if (n <= 0) {
    StoreGuestU32(base, out_idx_ea, 0xFFFFFFFFu);
    banjo::hot::Card(base, out_idx_ea, 4u);
    return true;
  }

  const uint32_t arr_ea = obj + 70304u;
  if (n > 1024 || !PlainGuestRange(arr_ea & ~0xFu, (static_cast<uint32_t>(n) << 4) + 16u) ||
      !PlainGuestRange(out_lat_ea, 16u) || !PlainGuestRange(out_dist2_ea, 16u)) [[unlikely]] {
    return false;
  }

  uint8_t m64[4], m80[4], m96[4];
  if (!DecodeWordPermMask(base + 0x8380D330u, m64) ||
      !DecodeWordPermMask(base + 0x8380D340u, m80) ||
      !DecodeWordPermMask(base + 0x8380D350u, m96)) [[unlikely]] {
    return false;
  }

  const float q0 = ctx.v1.f32[3];
  const float q1 = ctx.v1.f32[2];
  const float q2 = ctx.v1.f32[1];
  const float q3 = ctx.v1.f32[0];

  int32_t best_idx = -1;
  float best_dist2 = LoadGuestF32(base, 0x82B15F20u);
  float best_del0 = 0.0f, best_del1 = 0.0f, best_del2 = 0.0f;
  float best_dir0 = 0.0f, best_dir1 = 0.0f, best_dir2 = 0.0f;

  for (int32_t k = 0; k < n; ++k) {
    const uint32_t ea = (arr_ea + (static_cast<uint32_t>(k) << 4)) & ~0xFu;
    float s0, s1, s2, s3;
    LoadGuestF32x2(base + ea, s0, s1);
    LoadGuestF32x2(base + ea + 8u, s2, s3);

    const float ab_dir[8] = {s0, s1, s2, s3, 0.0f, 0.0f, 0.0f, 0.0f};
    const float d0 = ab_dir[m96[0]];
    const float d1 = ab_dir[m96[1]];
    const float d2 = ab_dir[m96[2]];
    const float d3 = ab_dir[m96[3]];

    const float ab_orig[8] = {s0, s1, s2, s3, 0.0f, 0.0f, 0.0f, 1.0f};
    const float o0 = ab_orig[m80[0]];
    const float o1 = ab_orig[m80[1]];
    const float o2 = ab_orig[m80[2]];
    const float o3 = ab_orig[m80[3]];

    const float df0 = q0 - o0;
    const float df1 = q1 - o1;
    const float df2 = q2 - o2;
    const float df3 = q3 - o3;

    const float dir_len2 = d0 * d0 + d1 * d1 + d2 * d2 + d3 * d3;
    const float dot_dd = df0 * d0 + df1 * d1 + df2 * d2 + df3 * d3;
    const float inv_len2 =
        (dir_len2 != 0.0f) ? (1.0f / dir_len2) : std::numeric_limits<float>::infinity();
    float t = dot_dd * inv_len2;
    t = (t < 1.0f) ? t : 1.0f;
    t = (t > 0.0f) ? t : 0.0f;

    const float del0 = q0 - (d0 * t + o0);
    const float del1 = q1 - (d1 * t + o1);
    const float del2 = q2 - (d2 * t + o2);
    const float del3 = q3 - (d3 * t + o3);
    const float dist2 = del0 * del0 + del1 * del1 + del2 * del2 + del3 * del3;

    if (best_dist2 > dist2) {
      best_dist2 = dist2;
      best_idx = k;
      best_del0 = del0;
      best_del1 = del1;
      best_del2 = del2;
      best_dir0 = d0;
      best_dir1 = d1;
      best_dir2 = d2;
    }
  }

  StoreGuestVec4(base, out_dist2_ea, best_dist2, best_dist2, best_dist2, best_dist2);

  const float len3_sq = best_dir0 * best_dir0 + best_dir1 * best_dir1 + best_dir2 * best_dir2;
  const float inv_len3 =
      (len3_sq != 0.0f) ? (1.0f / std::sqrt(len3_sq)) : std::numeric_limits<float>::infinity();
  const float dn0 = best_dir0 * inv_len3;
  const float dn1 = best_dir1 * inv_len3;
  const float dn2 = best_dir2 * inv_len3;
  const float ab_perp[8] = {dn0, dn1, dn2, 0.0f, -dn0, -dn1, -dn2, -0.0f};
  const float p0 = ab_perp[m64[0]];
  const float p1 = ab_perp[m64[1]];
  const float p2 = ab_perp[m64[2]];
  const float lat = best_del0 * p0 + best_del1 * p1 + best_del2 * p2;

  StoreGuestVec4(base, out_lat_ea, lat, lat, lat, lat);
  StoreGuestU32(base, out_idx_ea, static_cast<uint32_t>(best_idx));
  banjo::hot::Card(base, out_dist2_ea, 16u);
  banjo::hot::Card(base, out_lat_ea, 16u);
  banjo::hot::Card(base, out_idx_ea, 4u);
  return true;
}

[[gnu::hot]] bool NativeSub82653C18Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t frustum_ea = ctx.r3.u32;
  const uint32_t out_verts_ea = ctx.r4.u32;
  const uint32_t out_cnt_ea = ctx.r5.u32;
  const uint32_t out_other_ea = ctx.r6.u32;

  if (!PlainGuestRange(frustum_ea, 132u) || !PlainGuestRange(out_cnt_ea, 4u) ||
      !PlainGuestRange(out_other_ea, 4u)) [[unlikely]] {
    return false;
  }

  uint32_t n = LoadGuestU32(base, frustum_ea + 128u);
  const uint32_t max_verts = LoadGuestU32(base, out_cnt_ea);
  if (n > 8u || max_verts == 0u || max_verts > 256u ||
      !PlainGuestRange(out_verts_ea & ~0xFu, max_verts << 4)) [[unlikely]] {
    return false;
  }

  float P[8][4];
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t pea = (frustum_ea + (i << 4)) & ~0xFu;
    LoadGuestF32x2(base + pea, P[i][0], P[i][1]);
    LoadGuestF32x2(base + pea + 8u, P[i][2], P[i][3]);
  }

  if (n == 8u) {
    // Inline sub_8218ADA8(P[6], P[7]): if planes 6 and 7 are equal within 5e-6 relative tol, n = 6.
    const float eq_eps = LoadGuestF32(base, 0x820CB90Cu);  // 5e-6f
    const float eq_one = LoadGuestF32(base, 0x820CB1C4u);  // 1.0f
    bool same = true;
    for (uint32_t c = 0; c < 4u; ++c) {
      const float sum_abs = std::fabs(P[6][c]) + std::fabs(P[7][c]);
      const float scale = (sum_abs > eq_one) ? sum_abs : eq_one;
      if (!(eq_eps * scale >= std::fabs(P[6][c] - P[7][c]))) {
        same = false;
        break;
      }
    }
    if (same)
      n = 6u;
  }

  StoreGuestU32(base, out_other_ea, 0u);
  uint32_t out_count = 0u;
  const uint32_t max_emit = max_verts - 1u;

  if (n > 1u) {
    const float neg_eps = LoadGuestF32(base, 0x820CBAE8u);  // -1e-5f
    const float det_eps = LoadGuestF32(base, 0x820CB334u);  // 1e-5f
    uint8_t visited[8][8][8] = {};

    for (uint32_t p1 = 1u; p1 < n; ++p1) {
      const float a0 = P[p1][0], a1 = P[p1][1], a2 = P[p1][2], a3 = P[p1][3];
      for (uint32_t p2 = 0u; p2 < p1; ++p2) {
        const float b0 = P[p2][0], b1 = P[p2][1], b2 = P[p2][2], b3 = P[p2][3];
        const float n12x = a1 * b2 - a2 * b1;
        const float n12y = a2 * b0 - a0 * b2;
        const float n12z = a0 * b1 - a1 * b0;

        float pts[8][4];
        uint8_t ok[8];
        uint32_t valid_count = 0u;

        for (uint32_t k = 0u; k < n; ++k) {
          if (k == p1 || k == p2) {
            ok[k] = 0u;
            continue;
          }
          const float c0 = P[k][0], c1 = P[k][1], c2 = P[k][2], c3 = P[k][3];
          const float n23x = b1 * c2 - b2 * c1;
          const float n23y = b2 * c0 - b0 * c2;
          const float n23z = b0 * c1 - b1 * c0;
          const float det = a0 * n23x + a1 * n23y + a2 * n23z;
          if (std::fabs(det) <= det_eps) {
            ok[k] = 0u;
            continue;
          }
          const float inv_det = 1.0f / det;
          const float n31x = c1 * a2 - c2 * a1;
          const float n31y = c2 * a0 - c0 * a2;
          const float n31z = c0 * a1 - c1 * a0;
          const float sx = b3 * n31x + a3 * n23x + c3 * n12x;
          const float sy = b3 * n31y + a3 * n23y + c3 * n12y;
          const float sz = b3 * n31z + a3 * n23z + c3 * n12z;
          pts[k][0] = (-sx) * inv_det;
          pts[k][1] = (-sy) * inv_det;
          pts[k][2] = (-sz) * inv_det;
          pts[k][3] = 1.0f;
          ok[k] = 1u;
          ++valid_count;
        }

        for (uint32_t k = 0u; k < n; ++k) {
          if (!ok[k])
            continue;
          const float vx = pts[k][0], vy = pts[k][1], vz = pts[k][2];
          for (uint32_t m = 0u; m < n; ++m) {
            if (m == p1 || m == p2 || m == k)
              continue;
            const float d = vx * P[m][0] + vy * P[m][1] + vz * P[m][2] + P[m][3];
            if (d < neg_eps) {
              ok[k] = 0u;
              --valid_count;
              break;
            }
          }
        }

        if (valid_count < 2u)
          continue;

        uint32_t idx_prev = 0u, idx_last = 0u;
        float pt_prev[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float pt_last[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (uint32_t k = 0u; k < n; ++k) {
          if (ok[k]) {
            pt_prev[0] = pt_last[0];
            pt_prev[1] = pt_last[1];
            pt_prev[2] = pt_last[2];
            pt_prev[3] = pt_last[3];
            idx_prev = idx_last;
            pt_last[0] = pts[k][0];
            pt_last[1] = pts[k][1];
            pt_last[2] = pts[k][2];
            pt_last[3] = pts[k][3];
            idx_last = k;
          }
        }

        auto try_emit = [&](uint32_t k_idx, const float pt[4]) {
          uint32_t r9 = p1, r11 = p2, r8 = k_idx;
          if (k_idx > p2) {
            r11 = k_idx;
            r8 = p2;
          }
          if (r11 > p1) {
            r9 = k_idx;
            r11 = p1;
          }
          if (visited[r9][r11][r8] == 0u && out_count < max_emit) {
            visited[r9][r11][r8] = 1u;
            StoreGuestVec4(base, (out_verts_ea + (out_count << 4)) & ~0xFu, pt[0], pt[1], pt[2],
                           pt[3]);
            ++out_count;
          }
        };

        try_emit(idx_last, pt_last);
        try_emit(idx_prev, pt_prev);
      }
    }
  }

  StoreGuestU32(base, out_cnt_ea, out_count);
  banjo::hot::Card(base, out_cnt_ea, 4u);
  banjo::hot::Card(base, out_other_ea, 4u);
  if (out_count != 0u) {
    banjo::hot::Card(base, out_verts_ea & ~0xFu, out_count << 4);
  }
  return true;
}

[[gnu::hot]] bool NativeSub82471A18Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t in_buf = ctx.r3.u32;
  const uint32_t out_buf = ctx.r4.u32;
  const uint32_t max_out = ctx.r5.u32;
  const uint32_t state = ctx.r6.u32;

  if (!PlainGuestRange(in_buf, 16u) || !PlainGuestRange(out_buf, 16u) ||
      !PlainGuestRange(state, 40u)) [[unlikely]] {
    return false;
  }

  uint32_t phase = LoadGuestU32(base, state + 32u);
  const uint32_t step = LoadGuestU32(base, state + 36u);
  const uint32_t out_off = LoadGuestU32(base, state + 28u);
  const uint32_t in_off = LoadGuestU32(base, state + 24u);
  const uint16_t valid_frames = LoadGuestU16(base, in_buf + 14u);
  const uint32_t in_base = LoadGuestU32(base, in_buf + 0u);
  const uint32_t out_base = LoadGuestU32(base, out_buf + 0u);

  if (step == 0u || step >= 0x10000000u || phase >= 0x10000u || max_out < out_off) [[unlikely]]
    return false;

  const uint32_t out_rem = max_out - out_off;
  const uint32_t dst_start = out_base + (out_off << 2);
  const uint32_t src_start = in_base + (in_off << 1);

  if (out_rem > 65536u || !PlainGuestRange(dst_start, out_rem << 2) ||
      (valid_frames != 0u && !PlainGuestRange(src_start, static_cast<uint32_t>(valid_frames) << 1)))
      [[unlikely]] {
    return false;
  }

  const uint32_t n_prev_raw = (step - phase + 0xFFFFu) / step;
  const uint32_t n_prev = (out_rem < n_prev_raw) ? out_rem : n_prev_raw;
  if (n_prev != 0u && valid_frames == 0u) [[unlikely]]
    return false;

  const uint32_t limit_fp = static_cast<uint32_t>(valid_frames) << 16;
  const uint32_t phase_after_prev = phase + n_prev * step;
  const uint32_t avail_out = out_rem - n_prev;
  if (avail_out != 0u && (phase_after_prev >= limit_fp + step || (phase_after_prev >> 16) == 0u))
      [[unlikely]]
    return false;

  constexpr float kInv2G = 1.0f / 2147483648.0f;
  constexpr float kInv32768 = 1.0f / 32768.0f;
  constexpr float kInv65536 = 1.0f / 65536.0f;
  uint32_t dst_ea = dst_start;

  if (n_prev != 0u) {
    const int32_t s0 = static_cast<int16_t>(LoadGuestU16(base, state + 0u));
    const int32_t s1 = static_cast<int16_t>(LoadGuestU16(base, src_start));
    const int32_t diff = s1 - s0;
    const int32_t base_s0 = static_cast<int32_t>(static_cast<uint32_t>(s0) << 16);
    for (uint32_t k = 0; k < n_prev; ++k) {
      const int32_t frac = static_cast<int32_t>(phase & 0xFFFFu);
      const float val = static_cast<float>(diff * frac + base_s0) * kInv2G;
      StoreGuestF32(base, dst_ea, val);
      dst_ea += 4u;
      phase += step;
    }
  }

  uint32_t n_main = 0u;
  if (avail_out != 0u) {
    const uint32_t max_from_in = (limit_fp - phase + step - 1u) / step;
    n_main = (avail_out < max_from_in) ? avail_out : max_from_in;
    const uint32_t src_m1 = src_start - 2u;
    for (uint32_t k = 0; k < n_main; ++k) {
      const uint32_t idx = phase >> 16;
      const float frac = static_cast<float>(phase & 0xFFFFu) * kInv65536;
      const float f0 =
          static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, src_m1 + (idx << 1)))) *
          kInv32768;
      const float f1 =
          static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, src_m1 + (idx << 1) + 2u))) *
          kInv32768;
      StoreGuestF32(base, dst_ea, (f1 - f0) * frac + f0);
      dst_ea += 4u;
      phase += step;
    }
  }

  uint32_t consumed = phase >> 16;
  if (consumed > valid_frames)
    consumed = valid_frames;
  if (consumed != 0u) {
    const uint16_t last_val = LoadGuestU16(base, src_start + ((consumed - 1u) << 1));
    StoreGuestU16(base, state + 0u, last_val);
  }

  const uint32_t total_produced = n_prev + n_main;
  const uint32_t new_out_off = out_off + total_produced;

  StoreGuestU32(base, state + 32u, phase - (consumed << 16));
  StoreGuestU16(base, in_buf + 14u, static_cast<uint16_t>(valid_frames - consumed));
  StoreGuestU16(base, out_buf + 14u, static_cast<uint16_t>(new_out_off));
  StoreGuestU32(base, state + 24u, (consumed == valid_frames) ? 0u : (in_off + consumed));

  if (total_produced == out_rem) {
    ctx.r3.s64 = 45;
  } else {
    StoreGuestU32(base, state + 28u, new_out_off);
    ctx.r3.s64 = 43;
  }

  if (total_produced != 0u)
    banjo::hot::Card(base, dst_start, total_produced << 2);
  banjo::hot::Card(base, in_buf + 14u, 2u);
  banjo::hot::Card(base, out_buf + 14u, 2u);
  banjo::hot::Card(base, state, 40u);
  return true;
}

// sub_82471D40: Wwise stereo 16-bit PCM linear-interpolation pitch resampler
// (exact stereo twin of sub_82471A18; eliminates 25+ emulated VMX128 lvlx/vmrghh/
// vcuxwfp128 ops per 4 frames and PPC stack-bounce int->float conversions).
[[gnu::hot]] bool NativeSub82471D40Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t in_buf = ctx.r3.u32;
  const uint32_t out_buf = ctx.r4.u32;
  const uint32_t max_out = ctx.r5.u32;
  const uint32_t state = ctx.r6.u32;

  if (!PlainGuestRange(in_buf, 16u) || !PlainGuestRange(out_buf, 16u) ||
      !PlainGuestRange(state, 40u)) [[unlikely]] {
    return false;
  }

  uint32_t phase = LoadGuestU32(base, state + 32u);
  const uint32_t step = LoadGuestU32(base, state + 36u);
  const uint32_t out_off = LoadGuestU32(base, state + 28u);
  const uint32_t in_off = LoadGuestU32(base, state + 24u);
  const uint16_t valid_frames = LoadGuestU16(base, in_buf + 14u);
  const uint16_t out_stride_frames = LoadGuestU16(base, out_buf + 12u);
  const uint32_t in_base = LoadGuestU32(base, in_buf + 0u);
  const uint32_t out_base = LoadGuestU32(base, out_buf + 0u);

  if (step == 0u || step >= 0x10000000u || phase >= 0x10000u || max_out < out_off) [[unlikely]]
    return false;

  const uint32_t out_rem = max_out - out_off;
  const uint32_t dst_l_start = out_base + (out_off << 2);
  const uint32_t dst_r_start = out_base + ((static_cast<uint32_t>(out_stride_frames) + out_off) << 2);
  const uint32_t src_start = in_base + (in_off << 2);

  if (out_rem > 65536u || !PlainGuestRange(dst_l_start, out_rem << 2) ||
      !PlainGuestRange(dst_r_start, out_rem << 2) ||
      (valid_frames != 0u && !PlainGuestRange(src_start, static_cast<uint32_t>(valid_frames) << 2)))
      [[unlikely]] {
    return false;
  }

  const uint32_t n_prev_raw = (step - phase + 0xFFFFu) / step;
  const uint32_t n_prev = (out_rem < n_prev_raw) ? out_rem : n_prev_raw;
  if (n_prev != 0u && valid_frames == 0u) [[unlikely]]
    return false;

  const uint32_t limit_fp = static_cast<uint32_t>(valid_frames) << 16;
  const uint32_t phase_after_prev = phase + n_prev * step;
  const uint32_t avail_out = out_rem - n_prev;
  if (avail_out != 0u && (phase_after_prev >= limit_fp + step || (phase_after_prev >> 16) == 0u))
      [[unlikely]]
    return false;

  constexpr float kInv2G = 1.0f / 2147483648.0f;
  constexpr float kInv32768 = 1.0f / 32768.0f;
  constexpr float kInv65536 = 1.0f / 65536.0f;
  uint32_t dst_l_ea = dst_l_start;
  uint32_t dst_r_ea = dst_r_start;

  if (n_prev != 0u) {
    const int32_t s0_l = static_cast<int16_t>(LoadGuestU16(base, state + 0u));
    const int32_t s0_r = static_cast<int16_t>(LoadGuestU16(base, state + 2u));
    const int32_t s1_l = static_cast<int16_t>(LoadGuestU16(base, src_start + 0u));
    const int32_t s1_r = static_cast<int16_t>(LoadGuestU16(base, src_start + 2u));
    const int32_t diff_l = s1_l - s0_l;
    const int32_t diff_r = s1_r - s0_r;
    const int32_t base_l = static_cast<int32_t>(static_cast<uint32_t>(s0_l) << 16);
    const int32_t base_r = static_cast<int32_t>(static_cast<uint32_t>(s0_r) << 16);
    for (uint32_t k = 0; k < n_prev; ++k) {
      const int32_t frac = static_cast<int32_t>(phase & 0xFFFFu);
      StoreGuestF32(base, dst_l_ea, static_cast<float>(diff_l * frac + base_l) * kInv2G);
      StoreGuestF32(base, dst_r_ea, static_cast<float>(diff_r * frac + base_r) * kInv2G);
      dst_l_ea += 4u;
      dst_r_ea += 4u;
      phase += step;
    }
  }

  uint32_t n_main = 0u;
  if (avail_out != 0u) {
    const uint32_t max_from_in = (limit_fp - phase + step - 1u) / step;
    n_main = (avail_out < max_from_in) ? avail_out : max_from_in;
    const uint32_t src_m1 = src_start - 4u;
    for (uint32_t k = 0; k < n_main; ++k) {
      const uint32_t idx = phase >> 16;
      const float frac = static_cast<float>(phase & 0xFFFFu) * kInv65536;
      const uint32_t p = src_m1 + (idx << 2);
      const float l0 = static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, p + 0u))) * kInv32768;
      const float r0 = static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, p + 2u))) * kInv32768;
      const float l1 = static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, p + 4u))) * kInv32768;
      const float r1 = static_cast<float>(static_cast<int16_t>(LoadGuestU16(base, p + 6u))) * kInv32768;
      StoreGuestF32(base, dst_l_ea, (l1 - l0) * frac + l0);
      StoreGuestF32(base, dst_r_ea, (r1 - r0) * frac + r0);
      dst_l_ea += 4u;
      dst_r_ea += 4u;
      phase += step;
    }
  }

  uint32_t consumed = phase >> 16;
  if (consumed > valid_frames)
    consumed = valid_frames;
  if (consumed != 0u) {
    const uint32_t last_ea = src_start + ((consumed - 1u) << 2);
    StoreGuestU16(base, state + 0u, LoadGuestU16(base, last_ea + 0u));
    StoreGuestU16(base, state + 2u, LoadGuestU16(base, last_ea + 2u));
  }

  const uint32_t total_produced = n_prev + n_main;
  const uint32_t new_out_off = out_off + total_produced;

  StoreGuestU32(base, state + 32u, phase - (consumed << 16));
  StoreGuestU16(base, in_buf + 14u, static_cast<uint16_t>(valid_frames - consumed));
  StoreGuestU16(base, out_buf + 14u, static_cast<uint16_t>(new_out_off));
  StoreGuestU32(base, state + 24u, (consumed == valid_frames) ? 0u : (in_off + consumed));

  if (total_produced == out_rem) {
    ctx.r3.s64 = 45;
  } else {
    StoreGuestU32(base, state + 28u, new_out_off);
    ctx.r3.s64 = 43;
  }

  if (total_produced != 0u) {
    banjo::hot::Card(base, dst_l_start, total_produced << 2);
    banjo::hot::Card(base, dst_r_start, total_produced << 2);
  }
  banjo::hot::Card(base, in_buf + 14u, 2u);
  banjo::hot::Card(base, out_buf + 14u, 2u);
  banjo::hot::Card(base, state, 40u);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_829DF870);
DSF_HOT_DECL(sub_829DF870);
REX_HOOK_RAW(sub_829DF870) {
  if (!NativeSub829DF870Body(ctx, base)) [[unlikely]] {
    __imp__sub_829DF870(ctx, base);
  }
}

REX_EXTERN(__imp__sub_829DFAB0);
DSF_HOT_DECL(sub_829DFAB0);
REX_HOOK_RAW(sub_829DFAB0) {
  if (!NativeSub829DFAB0Body(ctx, base)) [[unlikely]] {
    __imp__sub_829DFAB0(ctx, base);
  }
}

DSF_HOT_DECL(sub_82653C18);
REX_HOOK_RAW(sub_82653C18) {
  if (!NativeSub82653C18Body(ctx, base)) [[unlikely]] {
    __imp__sub_82653C18(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82471A18);
DSF_HOT_DECL(sub_82471A18);
REX_HOOK_RAW(sub_82471A18) {
  if (!NativeSub82471A18Body(ctx, base)) [[unlikely]] {
    __imp__sub_82471A18(ctx, base);
  }
}

REX_EXTERN(__imp__sub_82471D40);
DSF_HOT_DECL(sub_82471D40);
REX_HOOK_RAW(sub_82471D40) {
  if (!NativeSub82471D40Body(ctx, base)) [[unlikely]] {
    __imp__sub_82471D40(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 21. Global SIMD matrix/vector/memcpy leaf helpers + render state hooks
//     (sub_82175678, sub_82175930, sub_821AA7E0, sub_825C18A8,
//      sub_8266E6E0, sub_8265E498, sub_8265DDA8, sub_82670670)
// ---------------------------------------------------------------------------
namespace {

#if defined(__aarch64__)
[[gnu::always_inline]] inline float32x4_t LoadBeF32x4(const uint8_t* ptr) {
  return vreinterpretq_f32_u8(vrev32q_u8(vld1q_u8(ptr)));
}

[[gnu::always_inline]] inline void StoreBeF32x4(uint8_t* ptr, float32x4_t v) {
  vst1q_u8(ptr, vrev32q_u8(vreinterpretq_u8_f32(v)));
}

[[gnu::always_inline]] inline void Transpose4x4NEON(float32x4_t r0, float32x4_t r1, float32x4_t r2,
                                                  float32x4_t r3, float32x4_t& o0, float32x4_t& o1,
                                                  float32x4_t& o2, float32x4_t& o3) {
  const uint32x4_t t0 = vtrn1q_u32(vreinterpretq_u32_f32(r0), vreinterpretq_u32_f32(r1));
  const uint32x4_t t1 = vtrn2q_u32(vreinterpretq_u32_f32(r0), vreinterpretq_u32_f32(r1));
  const uint32x4_t t2 = vtrn1q_u32(vreinterpretq_u32_f32(r2), vreinterpretq_u32_f32(r3));
  const uint32x4_t t3 = vtrn2q_u32(vreinterpretq_u32_f32(r2), vreinterpretq_u32_f32(r3));
  o0 = vreinterpretq_f32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2)));
  o1 = vreinterpretq_f32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3)));
  o2 = vreinterpretq_f32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2)));
  o3 = vreinterpretq_f32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3)));
}

[[gnu::always_inline]] inline float32x4_t MulVecMatNEON(float32x4_t v, float32x4_t m0,
                                                        float32x4_t m1, float32x4_t m2,
                                                        float32x4_t m3) {
  float32x4_t acc = vmulq_laneq_f32(m0, v, 0);
  acc = vfmaq_laneq_f32(acc, m1, v, 1);
  acc = vfmaq_laneq_f32(acc, m2, v, 2);
  acc = vfmaq_laneq_f32(acc, m3, v, 3);
  return acc;
}
#endif

[[gnu::always_inline]] inline void Mat4MulRaw(uint8_t* __restrict base, uint32_t dst_ea,
                                              uint32_t a_ea, uint32_t b_ea) {
#if defined(__aarch64__)
  const float32x4_t a0 = LoadBeF32x4(base + a_ea);
  const float32x4_t a1 = LoadBeF32x4(base + a_ea + 16u);
  const float32x4_t a2 = LoadBeF32x4(base + a_ea + 32u);
  const float32x4_t a3 = LoadBeF32x4(base + a_ea + 48u);
  const float32x4_t b0 = LoadBeF32x4(base + b_ea);
  const float32x4_t b1 = LoadBeF32x4(base + b_ea + 16u);
  const float32x4_t b2 = LoadBeF32x4(base + b_ea + 32u);
  const float32x4_t b3 = LoadBeF32x4(base + b_ea + 48u);
  const float32x4_t d0 = MulVecMatNEON(b0, a0, a1, a2, a3);
  const float32x4_t d1 = MulVecMatNEON(b1, a0, a1, a2, a3);
  const float32x4_t d2 = MulVecMatNEON(b2, a0, a1, a2, a3);
  const float32x4_t d3 = MulVecMatNEON(b3, a0, a1, a2, a3);
  StoreBeF32x4(base + dst_ea, d0);
  StoreBeF32x4(base + dst_ea + 16u, d1);
  StoreBeF32x4(base + dst_ea + 32u, d2);
  StoreBeF32x4(base + dst_ea + 48u, d3);
#else
  float a[4][4], b[4][4], d[4][4];
  for (uint32_t i = 0; i < 4u; ++i) {
    for (uint32_t j = 0; j < 4u; ++j) {
      a[i][j] = LoadGuestF32(base, a_ea + i * 16u + j * 4u);
      b[i][j] = LoadGuestF32(base, b_ea + i * 16u + j * 4u);
    }
  }
  for (uint32_t i = 0; i < 4u; ++i) {
    for (uint32_t j = 0; j < 4u; ++j) {
      d[i][j] = a[0][j] * b[i][0] + a[1][j] * b[i][1] + a[2][j] * b[i][2] + a[3][j] * b[i][3];
    }
  }
  for (uint32_t i = 0; i < 4u; ++i) {
    for (uint32_t j = 0; j < 4u; ++j) {
      StoreGuestF32(base, dst_ea + i * 16u + j * 4u, d[i][j]);
    }
  }
#endif
}

[[gnu::always_inline]] inline void Transpose4x4Raw(uint8_t* __restrict base, uint32_t dst_ea,
                                                 uint32_t src_ea) {
#if defined(__aarch64__)
  // Transpose 32-bit big-endian words directly without byte swapping!
  const uint32x4_t m0 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea));
  const uint32x4_t m1 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 16u));
  const uint32x4_t m2 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 32u));
  const uint32x4_t m3 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 48u));
  const uint32x4_t t0 = vtrn1q_u32(m0, m1);
  const uint32x4_t t1 = vtrn2q_u32(m0, m1);
  const uint32x4_t t2 = vtrn1q_u32(m2, m3);
  const uint32x4_t t3 = vtrn2q_u32(m2, m3);
  const uint32x4_t o0 = vreinterpretq_u32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2)));
  const uint32x4_t o1 = vreinterpretq_u32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3)));
  const uint32x4_t o2 = vreinterpretq_u32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2)));
  const uint32x4_t o3 = vreinterpretq_u32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3)));
  vst1q_u32(reinterpret_cast<uint32_t*>(base + dst_ea), o0);
  vst1q_u32(reinterpret_cast<uint32_t*>(base + dst_ea + 16u), o1);
  vst1q_u32(reinterpret_cast<uint32_t*>(base + dst_ea + 32u), o2);
  vst1q_u32(reinterpret_cast<uint32_t*>(base + dst_ea + 48u), o3);
#else
  uint32_t w[4][4];
  for (uint32_t i = 0; i < 4u; ++i) {
    for (uint32_t j = 0; j < 4u; ++j) {
      w[i][j] = LoadGuestU32Raw(base, src_ea + i * 16u + j * 4u);
    }
  }
  for (uint32_t i = 0; i < 4u; ++i) {
    for (uint32_t j = 0; j < 4u; ++j) {
      StoreGuestU32Raw(base, dst_ea + i * 16u + j * 4u, w[j][i]);
    }
  }
#endif
}

[[gnu::always_inline]] inline void StoreSplat4Raw(uint8_t* __restrict base, uint32_t dst_ea,
                                                uint32_t raw_be_u32) {
#if defined(__aarch64__)
  vst1q_u32(reinterpret_cast<uint32_t*>(base + dst_ea), vdupq_n_u32(raw_be_u32));
#else
  const uint64_t raw64 = static_cast<uint64_t>(raw_be_u32) |
                         (static_cast<uint64_t>(raw_be_u32) << 32);
  StoreGuestU64Raw(base, dst_ea, raw64);
  StoreGuestU64Raw(base, dst_ea + 8u, raw64);
#endif
}

[[gnu::always_inline]] inline void MarkStateMask64(uint8_t* __restrict base, uint32_t mask_ea,
                                                   uint32_t start, uint32_t cnt) {
  const uint32_t shift = (start >> 2) & 0x3Fu;
  const uint32_t end_blk = ((start + cnt - 1u) >> 2) & 0x3FFFFFFFu;
  const uint32_t diff = end_blk - shift;
  uint32_t sh = diff & 0x7Fu;
  if (sh > 63u || (diff & 0x40u) != 0u)
    sh = 63u;
  const uint64_t smear = static_cast<uint64_t>(INT64_MIN >> sh);
  const uint64_t bits = smear >> shift;
  StoreGuestU64(base, mask_ea, LoadGuestU64(base, mask_ea) | bits);
  banjo::hot::Card(base, mask_ea, 8u);
}

[[gnu::always_inline]] inline uint32_t ResolveMatFromA2(const uint8_t* __restrict base, uint32_t a2,
                                                        uint32_t m_info) {
  const uint32_t mat_base = LoadGuestU32(base, a2 + 8u);
  const uint32_t hi = (m_info >> 16) & 0xFFFFu;
  const uint32_t lo = m_info & 0xFFFFu;
  return (mat_base + ((lo + hi * 12u) << 6)) & ~0xFu;
}

[[gnu::always_inline]] inline void WriteTransposedMatCount(uint8_t* __restrict base,
                                                           uint32_t dst_ea,
                                                           const uint8_t* transposed64,
                                                           uint32_t cnt) {
  const uint32_t bytes = cnt << 4;
  std::memcpy(base + dst_ea, transposed64, bytes);
  banjo::hot::Card(base, dst_ea, bytes);
}

REX_EXTERN(__imp__sub_822A2AA0);
REX_EXTERN(__imp__sub_8265C720);
[[gnu::hot]] bool NativeSub8266E6E0Direct(PPCContext& ctx, uint8_t* __restrict base, uint32_t a0,
                                          uint32_t val_ea, uint32_t meta_ea, uint32_t slot_ea,
                                          uint32_t a2) {
  if (!PlainGuestRange(meta_ea, 4u) || !PlainGuestRange(slot_ea, 8u)) [[unlikely]]
    return false;
  const uint32_t kind = LoadGuestU32(base, meta_ea);
  if (kind == 0u || kind == 7u || kind > 14u)
    return true;
  if (kind == 1u) {
    if (!PlainGuestRange(val_ea, 1u)) [[unlikely]]
      return false;
    const uint32_t slot_id = LoadGuestU32(base, slot_ea);
    ctx.r3.u64 = a0 + 36u;
    ctx.r4.u64 = slot_id;
    ctx.r5.u64 = base[val_ea];
    __imp__sub_822A2AA0(ctx, base);
    return true;
  }
  if (kind == 6u) {
    if (!PlainGuestRange(val_ea, 12u)) [[unlikely]]
      return false;
    const uint32_t slot_id = LoadGuestU32(base, slot_ea);
    ctx.r3.u64 = a0 + 36u;
    ctx.r4.u64 = slot_id;
    ctx.r5.u64 = LoadGuestU32(base, val_ea);
    ctx.r6.u64 = LoadGuestU32(base, val_ea + 8u);
    __imp__sub_8265C720(ctx, base);
    return true;
  }
  if (kind == 5u)
    return false;

  if (!PlainGuestRange(a0 + 76u, 4u) || !PlainGuestRange(a0 + 500u, 4u)) [[unlikely]]
    return false;
  const uint32_t slot_id = LoadGuestU32(base, slot_ea);
  const uint8_t is_vs = base[slot_ea + 7u];
  const uint32_t cb_ptr = LoadGuestU32(base, a0 + 76u);
  const uint32_t state_buf = LoadGuestU32(base, a0 + 500u);
  if (!PlainGuestRange(cb_ptr, 4u) || !PlainGuestRange(state_buf, 16u)) [[unlikely]]
    return false;
  const uint32_t cb_arr = LoadGuestU32(base, cb_ptr);
  const uint32_t info_ea = cb_arr + slot_id * 12u + 4u;
  if (!PlainGuestRange(info_ea, 4u)) [[unlikely]]
    return false;
  const uint32_t info = LoadGuestU32(base, info_ea);

  const bool do_vs = (is_vs != 0u);
  const bool do_ps = (is_vs != 1u);
  const uint32_t vs_start = (info >> 24) & 0xFFu;
  const uint32_t vs_cnt = (info >> 16) & 0xFFu;
  const uint32_t ps_start = (info >> 8) & 0xFFu;
  const uint32_t ps_cnt = info & 0xFFu;
  const uint32_t dst_vs = (state_buf + ((vs_start + 120u) << 4)) & ~0xFu;
  const uint32_t dst_ps = (state_buf + ((ps_start + 376u) << 4)) & ~0xFu;

  auto mark_masks = [&]() {
    if (do_vs)
      MarkStateMask64(base, state_buf, vs_start, vs_cnt);
    if (do_ps)
      MarkStateMask64(base, state_buf + 8u, ps_start, ps_cnt);
  };

  switch (kind) {
    case 2u: {
      if (!PlainGuestRange(val_ea, 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t raw = LoadGuestU32Raw(base, val_ea);
      if (do_vs) {
        StoreSplat4Raw(base, dst_vs, raw);
        banjo::hot::Card(base, dst_vs, 16u);
      }
      if (do_ps) {
        StoreSplat4Raw(base, dst_ps, raw);
        banjo::hot::Card(base, dst_ps, 16u);
      }
      return true;
    }
    case 3u: {
      const uint32_t src_ea = val_ea & ~0xFu;
      if (!PlainGuestRange(src_ea, 16u)) [[unlikely]]
        return false;
      mark_masks();
      const uint64_t w0 = LoadGuestU64Raw(base, src_ea);
      const uint64_t w1 = LoadGuestU64Raw(base, src_ea + 8u);
      if (do_vs) {
        StoreGuestU64Raw(base, dst_vs, w0);
        StoreGuestU64Raw(base, dst_vs + 8u, w1);
        banjo::hot::Card(base, dst_vs, 16u);
      }
      if (do_ps) {
        StoreGuestU64Raw(base, dst_ps, w0);
        StoreGuestU64Raw(base, dst_ps + 8u, w1);
        banjo::hot::Card(base, dst_ps, 16u);
      }
      return true;
    }
    case 4u: {
      if (!PlainGuestRange(val_ea, 8u) || !PlainGuestRange(a2 + 8u, 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t vec_ptr = LoadGuestU32(base, val_ea + 4u);
      if (vec_ptr == 0u)
        return true;
      const uint32_t src_ea = vec_ptr & ~0xFu;
      const uint32_t mat_ea = ResolveMatFromA2(base, a2, LoadGuestU32(base, val_ea));
      if (!PlainGuestRange(src_ea, 16u) || !PlainGuestRange(mat_ea, 64u)) [[unlikely]]
        return false;
#if defined(__aarch64__)
      const float32x4_t m0 = LoadBeF32x4(base + mat_ea);
      const float32x4_t m1 = LoadBeF32x4(base + mat_ea + 16u);
      const float32x4_t m2 = LoadBeF32x4(base + mat_ea + 32u);
      const float32x4_t m3 = LoadBeF32x4(base + mat_ea + 48u);
      const float32x4_t out = MulVecMatNEON(LoadBeF32x4(base + src_ea), m0, m1, m2, m3);
      if (do_vs) {
        StoreBeF32x4(base + dst_vs, out);
        banjo::hot::Card(base, dst_vs, 16u);
      }
      if (do_ps) {
        StoreBeF32x4(base + dst_ps, out);
        banjo::hot::Card(base, dst_ps, 16u);
      }
#else
      float res[4]{};
      const float vx = LoadGuestF32(base, src_ea + 0u), vy = LoadGuestF32(base, src_ea + 4u),
                  vz = LoadGuestF32(base, src_ea + 8u), vw = LoadGuestF32(base, src_ea + 12u);
      for (uint32_t j = 0; j < 4u; ++j) {
        res[j] = vx * LoadGuestF32(base, mat_ea + j * 4u) +
                 vy * LoadGuestF32(base, mat_ea + 16u + j * 4u) +
                 vz * LoadGuestF32(base, mat_ea + 32u + j * 4u) +
                 vw * LoadGuestF32(base, mat_ea + 48u + j * 4u);
      }
      if (do_vs) {
        for (uint32_t j = 0; j < 4u; ++j) StoreGuestF32(base, dst_vs + j * 4u, res[j]);
        banjo::hot::Card(base, dst_vs, 16u);
      }
      if (do_ps) {
        for (uint32_t j = 0; j < 4u; ++j) StoreGuestF32(base, dst_ps + j * 4u, res[j]);
        banjo::hot::Card(base, dst_ps, 16u);
      }
#endif
      return true;
    }
    case 8u: {
      if (!PlainGuestRange(val_ea, 4u)) [[unlikely]]
        return false;
      if ((do_vs && vs_cnt > 4u) || (do_ps && ps_cnt > 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ea = LoadGuestU32(base, val_ea) & ~0xFu;
      if (src_ea == 0u)
        return true;
      if (!PlainGuestRange(src_ea, 64u)) [[unlikely]]
        return false;
      if (do_vs && vs_cnt == 4u) {
        Transpose4x4Raw(base, dst_vs, src_ea);
        banjo::hot::Card(base, dst_vs, 64u);
        if (do_ps && ps_cnt == 4u) {
          std::memcpy(base + dst_ps, base + dst_vs, 64u);
          banjo::hot::Card(base, dst_ps, 64u);
          return true;
        }
        if (do_ps && ps_cnt != 0u)
          WriteTransposedMatCount(base, dst_ps, base + dst_vs, ps_cnt);
        return true;
      }
      if (do_ps && ps_cnt == 4u && !do_vs) {
        Transpose4x4Raw(base, dst_ps, src_ea);
        banjo::hot::Card(base, dst_ps, 64u);
        return true;
      }
      alignas(16) uint8_t tbuf[64];
      {
#if defined(__aarch64__)
        const uint32x4_t m0 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea));
        const uint32x4_t m1 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 16u));
        const uint32x4_t m2 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 32u));
        const uint32x4_t m3 = vld1q_u32(reinterpret_cast<const uint32_t*>(base + src_ea + 48u));
        const uint32x4_t t0 = vtrn1q_u32(m0, m1), t1 = vtrn2q_u32(m0, m1);
        const uint32x4_t t2 = vtrn1q_u32(m2, m3), t3 = vtrn2q_u32(m2, m3);
        vst1q_u32(reinterpret_cast<uint32_t*>(tbuf),
                  vreinterpretq_u32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2))));
        vst1q_u32(reinterpret_cast<uint32_t*>(tbuf + 16u),
                  vreinterpretq_u32_u64(vtrn1q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3))));
        vst1q_u32(reinterpret_cast<uint32_t*>(tbuf + 32u),
                  vreinterpretq_u32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t0), vreinterpretq_u64_u32(t2))));
        vst1q_u32(reinterpret_cast<uint32_t*>(tbuf + 48u),
                  vreinterpretq_u32_u64(vtrn2q_u64(vreinterpretq_u64_u32(t1), vreinterpretq_u64_u32(t3))));
#else
        for (uint32_t r = 0; r < 4u; ++r)
          for (uint32_t c = 0; c < 4u; ++c)
            std::memcpy(tbuf + r * 16u + c * 4u, base + src_ea + c * 16u + r * 4u, 4u);
#endif
      }
      if (do_vs && vs_cnt != 0u)
        WriteTransposedMatCount(base, dst_vs, tbuf, vs_cnt);
      if (do_ps && ps_cnt != 0u)
        WriteTransposedMatCount(base, dst_ps, tbuf, ps_cnt);
      return true;
    }
    case 9u: {
      if (!PlainGuestRange(val_ea, 8u) || !PlainGuestRange(a2 + 8u, 4u)) [[unlikely]]
        return false;
      if ((do_vs && vs_cnt > 4u) || (do_ps && ps_cnt > 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ptr = LoadGuestU32(base, val_ea + 4u);
      if (src_ptr == 0u)
        return true;
      const uint32_t src_ea = src_ptr & ~0xFu;
      const uint32_t mat_ea = ResolveMatFromA2(base, a2, LoadGuestU32(base, val_ea));
      if (!PlainGuestRange(src_ea, 64u) || !PlainGuestRange(mat_ea, 64u)) [[unlikely]]
        return false;
      alignas(16) uint8_t tbuf[64];
#if defined(__aarch64__)
      const float32x4_t a0 = LoadBeF32x4(base + mat_ea);
      const float32x4_t a1 = LoadBeF32x4(base + mat_ea + 16u);
      const float32x4_t a2m = LoadBeF32x4(base + mat_ea + 32u);
      const float32x4_t a3 = LoadBeF32x4(base + mat_ea + 48u);
      const float32x4_t b0 = LoadBeF32x4(base + src_ea);
      const float32x4_t b1 = LoadBeF32x4(base + src_ea + 16u);
      const float32x4_t b2 = LoadBeF32x4(base + src_ea + 32u);
      const float32x4_t b3 = LoadBeF32x4(base + src_ea + 48u);
      float32x4_t o0, o1, o2, o3;
      Transpose4x4NEON(MulVecMatNEON(b0, a0, a1, a2m, a3), MulVecMatNEON(b1, a0, a1, a2m, a3),
                       MulVecMatNEON(b2, a0, a1, a2m, a3), MulVecMatNEON(b3, a0, a1, a2m, a3),
                       o0, o1, o2, o3);
      StoreBeF32x4(tbuf, o0);
      StoreBeF32x4(tbuf + 16u, o1);
      StoreBeF32x4(tbuf + 32u, o2);
      StoreBeF32x4(tbuf + 48u, o3);
#else
      float a[4][4], b[4][4], d[4][4];
      for (uint32_t i = 0; i < 4u; ++i)
        for (uint32_t j = 0; j < 4u; ++j) {
          a[i][j] = LoadGuestF32(base, mat_ea + i * 16u + j * 4u);
          b[i][j] = LoadGuestF32(base, src_ea + i * 16u + j * 4u);
        }
      for (uint32_t i = 0; i < 4u; ++i)
        for (uint32_t j = 0; j < 4u; ++j)
          d[j][i] = a[0][j] * b[i][0] + a[1][j] * b[i][1] + a[2][j] * b[i][2] + a[3][j] * b[i][3];
      for (uint32_t i = 0; i < 4u; ++i)
        for (uint32_t j = 0; j < 4u; ++j) {
          uint32_t bits;
          std::memcpy(&bits, &d[i][j], 4);
          bits = __builtin_bswap32(bits);
          std::memcpy(tbuf + i * 16u + j * 4u, &bits, 4);
        }
#endif
      if (do_vs && vs_cnt != 0u)
        WriteTransposedMatCount(base, dst_vs, tbuf, vs_cnt);
      if (do_ps && ps_cnt != 0u)
        WriteTransposedMatCount(base, dst_ps, tbuf, ps_cnt);
      return true;
    }
    case 10u: {
      if (!PlainGuestRange(val_ea, 8u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ptr = LoadGuestU32(base, val_ea);
      const uint32_t count = LoadGuestU32(base, val_ea + 4u);
      if (src_ptr == 0u || count == 0u)
        return true;
      const uint32_t src_ea = src_ptr & ~0xFu;
      const uint32_t total = count << 6;
      if (count > 256u || !PlainGuestRange(src_ea, total)) [[unlikely]]
        return false;
      if (do_vs) {
        for (uint32_t i = 0; i < count; ++i) {
          const uint32_t off = i << 6;
          Transpose4x4Raw(base, dst_vs + off, src_ea + off);
        }
        banjo::hot::Card(base, dst_vs, total);
        if (do_ps) {
          std::memcpy(base + dst_ps, base + dst_vs, total);
          banjo::hot::Card(base, dst_ps, total);
        }
      } else if (do_ps) {
        for (uint32_t i = 0; i < count; ++i) {
          const uint32_t off = i << 6;
          Transpose4x4Raw(base, dst_ps + off, src_ea + off);
        }
        banjo::hot::Card(base, dst_ps, total);
      }
      return true;
    }
    case 11u: {
      if (!PlainGuestRange(val_ea, 12u) || !PlainGuestRange(a2 + 8u, 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ptr = LoadGuestU32(base, val_ea + 4u);
      const uint32_t count = LoadGuestU32(base, val_ea + 8u);
      if (src_ptr == 0u || count == 0u)
        return true;
      const uint32_t src_ea = src_ptr & ~0xFu;
      const uint32_t mat_ea = ResolveMatFromA2(base, a2, LoadGuestU32(base, val_ea));
      const uint32_t total = count << 6;
      if (count > 256u || !PlainGuestRange(src_ea, total) || !PlainGuestRange(mat_ea, 64u)) [[unlikely]]
        return false;
      const uint32_t primary_dst = do_vs ? dst_vs : dst_ps;
#if defined(__aarch64__)
      const float32x4_t a0 = LoadBeF32x4(base + mat_ea);
      const float32x4_t a1 = LoadBeF32x4(base + mat_ea + 16u);
      const float32x4_t a2m = LoadBeF32x4(base + mat_ea + 32u);
      const float32x4_t a3 = LoadBeF32x4(base + mat_ea + 48u);
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t off = i << 6;
        const float32x4_t b0 = LoadBeF32x4(base + src_ea + off);
        const float32x4_t b1 = LoadBeF32x4(base + src_ea + off + 16u);
        const float32x4_t b2 = LoadBeF32x4(base + src_ea + off + 32u);
        const float32x4_t b3 = LoadBeF32x4(base + src_ea + off + 48u);
        float32x4_t o0, o1, o2, o3;
        Transpose4x4NEON(MulVecMatNEON(b0, a0, a1, a2m, a3), MulVecMatNEON(b1, a0, a1, a2m, a3),
                         MulVecMatNEON(b2, a0, a1, a2m, a3), MulVecMatNEON(b3, a0, a1, a2m, a3),
                         o0, o1, o2, o3);
        StoreBeF32x4(base + primary_dst + off, o0);
        StoreBeF32x4(base + primary_dst + off + 16u, o1);
        StoreBeF32x4(base + primary_dst + off + 32u, o2);
        StoreBeF32x4(base + primary_dst + off + 48u, o3);
      }
#else
      alignas(16) uint8_t tmp[64];
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t off = i << 6;
        Mat4MulRaw(base, primary_dst + off, mat_ea, src_ea + off);
        std::memcpy(tmp, base + primary_dst + off, 64u);
        for (uint32_t r = 0; r < 4u; ++r)
          for (uint32_t c = 0; c < 4u; ++c)
            std::memcpy(base + primary_dst + off + r * 16u + c * 4u, tmp + c * 16u + r * 4u, 4u);
      }
#endif
      banjo::hot::Card(base, primary_dst, total);
      if (do_vs && do_ps) {
        std::memcpy(base + dst_ps, base + dst_vs, total);
        banjo::hot::Card(base, dst_ps, total);
      }
      return true;
    }
    case 12u: {
      if (!PlainGuestRange(val_ea, 8u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ea = LoadGuestU32(base, val_ea);
      const uint32_t count = LoadGuestU32(base, val_ea + 4u);
      if (src_ea == 0u || count == 0u)
        return true;
      if (count > 512u || !PlainGuestRange(src_ea, count << 2)) [[unlikely]]
        return false;
      const uint32_t total = count << 4;
      const uint32_t primary_dst = do_vs ? dst_vs : dst_ps;
      for (uint32_t i = 0; i < count; ++i) {
        StoreSplat4Raw(base, primary_dst + (i << 4), LoadGuestU32Raw(base, src_ea + (i << 2)));
      }
      banjo::hot::Card(base, primary_dst, total);
      if (do_vs && do_ps) {
        std::memcpy(base + dst_ps, base + dst_vs, total);
        banjo::hot::Card(base, dst_ps, total);
      }
      return true;
    }
    case 13u: {
      if (!PlainGuestRange(val_ea, 8u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ptr = LoadGuestU32(base, val_ea);
      const uint32_t count = LoadGuestU32(base, val_ea + 4u);
      if (src_ptr == 0u || count == 0u)
        return true;
      const uint32_t src_ea = src_ptr & ~0xFu;
      const uint32_t total = count << 4;
      if (count > 512u || !PlainGuestRange(src_ea, total)) [[unlikely]]
        return false;
      const uint32_t primary_dst = do_vs ? dst_vs : dst_ps;
      std::memcpy(base + primary_dst, base + src_ea, total);
      banjo::hot::Card(base, primary_dst, total);
      if (do_vs && do_ps) {
        std::memcpy(base + dst_ps, base + dst_vs, total);
        banjo::hot::Card(base, dst_ps, total);
      }
      return true;
    }
    case 14u: {
      if (!PlainGuestRange(val_ea, 12u) || !PlainGuestRange(a2 + 8u, 4u)) [[unlikely]]
        return false;
      mark_masks();
      const uint32_t src_ptr = LoadGuestU32(base, val_ea + 4u);
      const uint32_t count = LoadGuestU32(base, val_ea + 8u);
      if (src_ptr == 0u || count == 0u)
        return true;
      const uint32_t src_ea = src_ptr & ~0xFu;
      const uint32_t mat_ea = ResolveMatFromA2(base, a2, LoadGuestU32(base, val_ea));
      const uint32_t total = count << 4;
      if (count > 512u || !PlainGuestRange(src_ea, total) || !PlainGuestRange(mat_ea, 64u)) [[unlikely]]
        return false;
      const uint32_t primary_dst = do_vs ? dst_vs : dst_ps;
#if defined(__aarch64__)
      const float32x4_t m0 = LoadBeF32x4(base + mat_ea);
      const float32x4_t m1 = LoadBeF32x4(base + mat_ea + 16u);
      const float32x4_t m2 = LoadBeF32x4(base + mat_ea + 32u);
      const float32x4_t m3 = LoadBeF32x4(base + mat_ea + 48u);
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t off = i << 4;
        StoreBeF32x4(base + primary_dst + off,
                     MulVecMatNEON(LoadBeF32x4(base + src_ea + off), m0, m1, m2, m3));
      }
#else
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t off = i << 4;
        const float vx = LoadGuestF32(base, src_ea + off + 0u);
        const float vy = LoadGuestF32(base, src_ea + off + 4u);
        const float vz = LoadGuestF32(base, src_ea + off + 8u);
        const float vw = LoadGuestF32(base, src_ea + off + 12u);
        for (uint32_t j = 0; j < 4u; ++j) {
          const float r = vx * LoadGuestF32(base, mat_ea + j * 4u) +
                          vy * LoadGuestF32(base, mat_ea + 16u + j * 4u) +
                          vz * LoadGuestF32(base, mat_ea + 32u + j * 4u) +
                          vw * LoadGuestF32(base, mat_ea + 48u + j * 4u);
          StoreGuestF32(base, primary_dst + off + j * 4u, r);
        }
      }
#endif
      banjo::hot::Card(base, primary_dst, total);
      if (do_vs && do_ps) {
        std::memcpy(base + dst_ps, base + dst_vs, total);
        banjo::hot::Card(base, dst_ps, total);
      }
      return true;
    }
    default:
      return false;
  }
}

}  // namespace

REX_EXTERN(__imp__sub_82175678);
DSF_HOT_DECL(sub_82175678);
REX_HOOK_RAW(sub_82175678) {
  const uint32_t dst_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t a_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t b_ea = ctx.r5.u32 & ~0xFu;
  if (!PlainGuestRange(dst_ea, 64u) || !PlainGuestRange(a_ea, 64u) || !PlainGuestRange(b_ea, 64u))
      [[unlikely]] {
    __imp__sub_82175678(ctx, base);
    return;
  }
  Mat4MulRaw(base, dst_ea, a_ea, b_ea);
  banjo::hot::Card(base, dst_ea, 64u);
}

REX_EXTERN(__imp__sub_82175930);
DSF_HOT_DECL(sub_82175930);
REX_HOOK_RAW(sub_82175930) {
  const uint32_t dst_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t mat_ea = ctx.r4.u32 & ~0xFu;
  if (!PlainGuestRange(dst_ea, 16u) || !PlainGuestRange(mat_ea, 64u)) [[unlikely]] {
    __imp__sub_82175930(ctx, base);
    return;
  }
#if defined(__aarch64__)
  const float32x4_t m0 = LoadBeF32x4(base + mat_ea);
  const float32x4_t m1 = LoadBeF32x4(base + mat_ea + 16u);
  const float32x4_t m2 = LoadBeF32x4(base + mat_ea + 32u);
  const float32x4_t m3 = LoadBeF32x4(base + mat_ea + 48u);
  const float x = ctx.v1.f32[3];
  const float y = ctx.v1.f32[2];
  const float z = ctx.v1.f32[1];
  const float w = ctx.v1.f32[0];
  float32x4_t acc = vmulq_n_f32(m0, x);
  acc = vfmaq_n_f32(acc, m1, y);
  acc = vfmaq_n_f32(acc, m2, z);
  acc = vfmaq_n_f32(acc, m3, w);
  StoreBeF32x4(base + dst_ea, acc);
#else
  const float vx = ctx.v1.f32[3], vy = ctx.v1.f32[2], vz = ctx.v1.f32[1], vw = ctx.v1.f32[0];
  for (uint32_t j = 0; j < 4u; ++j) {
    const float r = vx * LoadGuestF32(base, mat_ea + j * 4u) +
                    vy * LoadGuestF32(base, mat_ea + 16u + j * 4u) +
                    vz * LoadGuestF32(base, mat_ea + 32u + j * 4u) +
                    vw * LoadGuestF32(base, mat_ea + 48u + j * 4u);
    StoreGuestF32(base, dst_ea + j * 4u, r);
  }
#endif
  banjo::hot::Card(base, dst_ea, 16u);
}

REX_EXTERN(__imp__sub_821AA7E0);
DSF_HOT_DECL(sub_821AA7E0);
REX_HOOK_RAW(sub_821AA7E0) {
  const uint32_t dst_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t src_ea = ctx.r4.u32 & ~0xFu;
  if (!PlainGuestRange(dst_ea, 64u) || !PlainGuestRange(src_ea, 64u)) [[unlikely]] {
    __imp__sub_821AA7E0(ctx, base);
    return;
  }
  Transpose4x4Raw(base, dst_ea, src_ea);
  banjo::hot::Card(base, dst_ea, 64u);
}

REX_EXTERN(__imp__sub_825C18A8);
DSF_HOT_DECL(sub_825C18A8);
REX_HOOK_RAW(sub_825C18A8) {
  const uint32_t dst = ctx.r3.u32;
  const uint32_t src = ctx.r4.u32;
  const uint32_t len = ctx.r5.u32;
  if (len == 0u || dst == src)
    return;
  if (!PlainGuestRange(dst, len) || !PlainGuestRange(src, len) ||
      !(src + len <= dst || dst + len <= src)) [[unlikely]] {
    __imp__sub_825C18A8(ctx, base);
    return;
  }
  std::memcpy(base + dst, base + src, len);
  banjo::hot::Card(base, dst, len);
}

DSF_HOT_DECL(sub_8266E6E0);
REX_HOOK_RAW(sub_8266E6E0) {
  if (!NativeSub8266E6E0Direct(ctx, base, ctx.r3.u32, ctx.r4.u32, ctx.r5.u32, ctx.r6.u32,
                               ctx.r7.u32)) [[unlikely]] {
    __imp__sub_8266E6E0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_8265E498);
DSF_HOT_DECL(sub_8265E498);
REX_HOOK_RAW(sub_8265E498) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t desc = ctx.r4.u32;
  if (PlainGuestRange(obj + 2016u, 32u) && PlainGuestRange(desc, 32u)) [[likely]] {
    if (LoadGuestU32(base, desc + 28u) == LoadGuestU32(base, obj + 2016u)) {
      bool all_match = true;
      for (uint32_t i = 0; i < 2u; ++i) {
        const uint32_t s = LoadGuestU32(base, desc + 12u + (i << 2));
        if (s == 0u)
          continue;
        if (!PlainGuestRange(s + 64u, 4u)) [[unlikely]] {
          all_match = false;
          break;
        }
        const uint32_t r29 = LoadGuestU32(base, desc + (i << 2)) * LoadGuestU32(base, s + 64u);
        if (s != LoadGuestU32(base, obj + 2028u + (i << 2)) ||
            r29 != LoadGuestU32(base, obj + 2036u + (i << 2))) {
          all_match = false;
          break;
        }
      }
      if (all_match)
        return;
    }
  }
  __imp__sub_8265E498(ctx, base);
}

REX_EXTERN(__imp__sub_8265DDA8);
DSF_HOT_DECL(sub_8265DDA8);
REX_HOOK_RAW(sub_8265DDA8) {
  const uint32_t obj = ctx.r3.u32;
  if (PlainGuestRange(obj + 2020u, 4u) && LoadGuestU32(base, obj + 2020u) == ctx.r4.u32)
    return;
  __imp__sub_8265DDA8(ctx, base);
}

REX_EXTERN(__imp__sub_82670670);
DSF_HOT_DECL(sub_82670670);
REX_HOOK_RAW(sub_82670670) {
  if (PlainGuestRange(ctx.r4.u32, 4u) && LoadGuestU32(base, ctx.r4.u32) == 0u)
    return;
  __imp__sub_82670670(ctx, base);
}

// ---------------------------------------------------------------------------
// 22. Audio DSP leaf hooks:
//     - sub_824BA3C0 (29 samples): Wwise dual-channel delay/FIR ring filter
//     - sub_824A5F60 (12 samples): Wwise Vorbis IMDCT window/overlap + PCM16 out
// ---------------------------------------------------------------------------
namespace {

[[gnu::always_inline]] inline int16_t ClampFloatToPcm16(float x) {
  float t = (x - 32767.0f >= 0.0f) ? 32767.0f : x;
  t = (t - (-32768.0f) >= 0.0f) ? t : -32768.0f;
  return static_cast<int16_t>(static_cast<int32_t>(t));
}

[[gnu::hot]] bool NativeSub824BA3C0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t obj = ctx.r3.u32;
  const uint32_t in_init = ctx.r4.u32;
  const uint32_t out0_init = ctx.r5.u32;
  const uint32_t out1_init = ctx.r6.u32;
  uint32_t remaining = ctx.r7.u32;

  if (remaining == 0u)
    return true;

  if (!PlainGuestRange(obj, 788u)) [[unlikely]]
    return false;

  const uint32_t ring_len = LoadGuestU32(base, obj + 0u);
  const uint32_t delay_buf = LoadGuestU32(base, obj + 4u);
  const uint32_t write_init = LoadGuestU32(base, obj + 8u);
  const uint16_t cnt0 = LoadGuestU16(base, obj + 784u);
  const uint16_t cnt1 = LoadGuestU16(base, obj + 786u);
  const uint16_t head0_init = LoadGuestU16(base, obj + 780u);
  const uint16_t head1_init = LoadGuestU16(base, obj + 782u);

  if (cnt0 == 0u || cnt1 == 0u || cnt0 > 64u || cnt1 > 64u || head0_init >= cnt0 ||
      head1_init >= cnt1 || ring_len < 4u || ring_len > 0x100000u || write_init > ring_len) {
    return false;
  }

  for (uint32_t i = 0u; i < cnt0; ++i) {
    if (LoadGuestU16(base, obj + 524u + (i << 1)) > ring_len)
      return false;
  }
  for (uint32_t i = 0u; i < cnt1; ++i) {
    if (LoadGuestU16(base, obj + 652u + (i << 1)) > ring_len)
      return false;
  }

  const uint32_t io_bytes = ((remaining + 3u) & ~3u) * 4u + 16u;
  if (!PlainGuestRange(delay_buf & ~0xFu, (ring_len + 4u) * 4u) ||
      !PlainGuestRange(in_init & ~0xFu, io_bytes) ||
      !PlainGuestRange(out0_init & ~0xFu, io_bytes) ||
      !PlainGuestRange(out1_init & ~0xFu, io_bytes)) [[unlikely]] {
    return false;
  }

  float gains0[64];
  float gains1[64];
  uint16_t taps0[64];
  uint16_t taps1[64];
  for (uint32_t i = 0u; i < cnt0; ++i) {
    gains0[i] = LoadGuestF32(base, obj + 12u + (i << 2));
    taps0[i] = LoadGuestU16(base, obj + 524u + (i << 1));
  }
  for (uint32_t i = 0u; i < cnt1; ++i) {
    gains1[i] = LoadGuestF32(base, obj + 268u + (i << 2));
    taps1[i] = LoadGuestU16(base, obj + 652u + (i << 1));
  }

  uint16_t head0 = head0_init;
  uint16_t head1 = head1_init;
  uint32_t write_pos = write_init;
  uint32_t in_ptr = in_init;
  uint32_t out0_ptr = out0_init;
  uint32_t out1_ptr = out1_init;

  bool flush_enabled = false;

  while (remaining != 0u) {
    const uint32_t rem_t0 = ring_len - uint32_t(taps0[head0]);
    const uint32_t rem_t1 = ring_len - uint32_t(taps1[head1]);
    const uint32_t rem_w = ring_len - write_pos;
    uint32_t block = remaining;
    if (rem_t0 < block)
      block = rem_t0;
    if (rem_t1 < block)
      block = rem_t1;
    if (rem_w < block)
      block = rem_w;

    const uint32_t vec_iters = (block >= 4u) ? (block >> 2) : 0u;
    if (vec_iters > 0u) {
      if (!flush_enabled) {
        ctx.fpscr.enableFlushMode();
        flush_enabled = true;
      }
      const uint32_t wpos_start = write_pos;
      for (uint32_t v = 0u; v < vec_iters; ++v) {
        const uint32_t w_ea = (delay_buf + (write_pos << 2)) & ~0xFu;
        const uint32_t in_ea = in_ptr & ~0xFu;
        in_ptr += 16u;
        write_pos += 4u;

#if defined(__aarch64__)
        const float32x4_t in_v = LoadBeF32x4(base + in_ea);
        StoreBeF32x4(base + w_ea, in_v);

        float32x4_t acc0 = vdupq_n_f32(0.0f);
        float32x4_t acc1 = vdupq_n_f32(0.0f);
        for (uint32_t i = 0u; i < cnt0; ++i) {
          const uint16_t idx = taps0[i];
          taps0[i] = static_cast<uint16_t>(idx + 4u);
          const float32x4_t tap_v = LoadBeF32x4(base + ((delay_buf + (uint32_t(idx) << 2)) & ~0xFu));
          acc0 = vfmaq_n_f32(acc0, tap_v, gains0[i]);
        }
        for (uint32_t i = 0u; i < cnt1; ++i) {
          const uint16_t idx = taps1[i];
          taps1[i] = static_cast<uint16_t>(idx + 4u);
          const float32x4_t tap_v = LoadBeF32x4(base + ((delay_buf + (uint32_t(idx) << 2)) & ~0xFu));
          acc1 = vfmaq_n_f32(acc1, tap_v, gains1[i]);
        }
        StoreBeF32x4(base + (out0_ptr & ~0xFu), acc0);
        StoreBeF32x4(base + (out1_ptr & ~0xFu), acc1);
#else
        float acc0[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        float acc1[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (uint32_t k = 0u; k < 4u; ++k)
          StoreGuestF32(base, w_ea + (k << 2), LoadGuestF32(base, in_ea + (k << 2)));
        for (uint32_t i = 0u; i < cnt0; ++i) {
          const uint16_t idx = taps0[i];
          taps0[i] = static_cast<uint16_t>(idx + 4u);
          const uint32_t t_ea = (delay_buf + (uint32_t(idx) << 2)) & ~0xFu;
          const float g = gains0[i];
          for (uint32_t k = 0u; k < 4u; ++k)
            acc0[k] += LoadGuestF32(base, t_ea + (k << 2)) * g;
        }
        for (uint32_t i = 0u; i < cnt1; ++i) {
          const uint16_t idx = taps1[i];
          taps1[i] = static_cast<uint16_t>(idx + 4u);
          const uint32_t t_ea = (delay_buf + (uint32_t(idx) << 2)) & ~0xFu;
          const float g = gains1[i];
          for (uint32_t k = 0u; k < 4u; ++k)
            acc1[k] += LoadGuestF32(base, t_ea + (k << 2)) * g;
        }
        for (uint32_t k = 0u; k < 4u; ++k) {
          StoreGuestF32(base, (out0_ptr & ~0xFu) + (k << 2), acc0[k]);
          StoreGuestF32(base, (out1_ptr & ~0xFu) + (k << 2), acc1[k]);
        }
#endif
        out0_ptr += 16u;
        out1_ptr += 16u;
      }
      const uint32_t c_start = (delay_buf + (wpos_start << 2)) & ~0xFu;
      const uint32_t c_end = ((delay_buf + ((wpos_start + (vec_iters - 1u) * 4u) << 2)) & ~0xFu) + 16u;
      banjo::hot::Card(base, c_start, c_end - c_start);
    }

    if (uint32_t(taps0[head0]) == ring_len) {
      taps0[head0] = 0u;
      head0 = static_cast<uint16_t>((uint32_t(head0) + 1u) % uint32_t(cnt0));
    }
    if (uint32_t(taps1[head1]) == ring_len) {
      taps1[head1] = 0u;
      head1 = static_cast<uint16_t>((uint32_t(head1) + 1u) % uint32_t(cnt1));
    }
    if (write_pos == ring_len)
      write_pos = 0u;

    remaining -= block;
  }

  for (uint32_t i = 0u; i < cnt0; ++i)
    StoreGuestU16(base, obj + 524u + (i << 1), taps0[i]);
  for (uint32_t i = 0u; i < cnt1; ++i)
    StoreGuestU16(base, obj + 652u + (i << 1), taps1[i]);
  StoreGuestU16(base, obj + 780u, head0);
  StoreGuestU16(base, obj + 782u, head1);
  StoreGuestU32(base, obj + 8u, write_pos);
  banjo::hot::Card(base, obj, 788u);

  if (out0_ptr > out0_init)
    banjo::hot::Card(base, out0_init & ~0xFu, (out0_ptr & ~0xFu) - (out0_init & ~0xFu));
  if (out1_ptr > out1_init)
    banjo::hot::Card(base, out1_init & ~0xFu, (out1_ptr & ~0xFu) - (out1_init & ~0xFu));
  return true;
}

[[gnu::hot]] bool NativeSub824A5F60Body(PPCContext& ctx, uint8_t* __restrict base) {
  const int32_t r3 = ctx.r3.s32;
  const int32_t r4 = ctx.r4.s32;
  const int32_t r5 = ctx.r5.s32;
  const int32_t r6 = ctx.r6.s32;
  const uint32_t r7 = ctx.r7.u32;
  const uint32_t r8 = ctx.r8.u32;
  const uint32_t r9 = ctx.r9.u32;
  const uint32_t r10 = ctx.r10.u32;

  if (!PlainGuestRange(ctx.r1.u32 + 84u, 28u)) [[unlikely]]
    return false;

  const uint32_t out_pcm_init = LoadGuestU32(base, ctx.r1.u32 + 84u);
  const uint32_t stride_samp = LoadGuestU32(base, ctx.r1.u32 + 92u);
  int32_t n_left = static_cast<int32_t>(LoadGuestU32(base, ctx.r1.u32 + 100u));
  int32_t n_right = static_cast<int32_t>(LoadGuestU32(base, ctx.r1.u32 + 108u));

  if (r3 <= 0 || r4 <= 0 || r3 > 16384 || r4 > 16384 || n_left < 0 || n_right < 0 ||
      n_left > 16384 || n_right > 16384 || stride_samp > 16u) [[unlikely]] {
    return false;
  }

  const uint32_t byte_stride = stride_samp << 1;
  const uint32_t max_in = uint32_t(r3 > r4 ? r3 : r4);
  if (!PlainGuestRange(r7, max_in * 4u) || !PlainGuestRange(r8, max_in * 4u) ||
      !PlainGuestRange(r9, max_in * 4u) || !PlainGuestRange(r10, max_in * 4u)) [[unlikely]] {
    return false;
  }

  const int32_t out_samples = n_right - n_left;
  if (out_samples > 0) {
    const uint32_t out_span = uint32_t(out_samples) * (byte_stride > 0u ? byte_stride : 2u) + 2u;
    if (!PlainGuestRange(out_pcm_init, out_span)) [[unlikely]]
      return false;
  }

  const int32_t n0 = (r6 != 0 && r5 != 0) ? r4 : r3;
  const uint32_t r26 = r7 + (uint32_t(n0 >> 1) << 2);
  const int32_t t0 = (r5 != 0) ? r4 : r3;
  uint32_t r30_lap = r8 + (uint32_t(t0 >> 2) << 2);
  const uint32_t r27_w1 = (r6 != 0 && r5 != 0) ? (r10 + (uint32_t(r4 >> 1) << 2))
                                               : (r9 + (uint32_t(r3 >> 1) << 2));
  const uint32_t r28_w2 = (r6 != 0 && r5 != 0) ? r10 : r9;
  const int32_t r10_lead = (r5 != 0 && r6 == 0) ? ((r4 >> 2) - (r3 >> 2)) : 0;
  const int32_t r8_ovl = (r5 != 0 && r6 != 0) ? (r4 >> 2) : (r3 >> 2);
  const int32_t r24_tail = (r5 == 0 && r6 != 0) ? ((r4 >> 2) - (r3 >> 2)) : 0;

  constexpr float kScalePos = 0.001953125f;
  constexpr float kScaleNeg = -0.001953125f;

  uint32_t out_ea = out_pcm_init;

  // Phase 1: leading previous-window tail when long block transitions to short block
  if (r10_lead != 0) {
    const int32_t lim_r = (n_right < r10_lead) ? n_right : r10_lead;
    const int32_t lim_l = (n_left < r10_lead) ? n_left : r10_lead;
    const uint32_t p_end = r30_lap - (uint32_t(lim_r) << 2);
    uint32_t p_cur = r30_lap - (uint32_t(lim_l) << 2);
    n_left -= lim_l;
    n_right -= lim_r;
    r30_lap = p_end;
    while (p_cur > p_end) {
      p_cur -= 4u;
      const float val = LoadGuestF32(base, p_cur) * kScalePos;
      StoreGuestU16(base, out_ea, static_cast<uint16_t>(ClampFloatToPcm16(val)));
      out_ea += byte_stride;
    }
  }

  // Phase 2: overlap-add first half
  const int32_t c_r1 = (n_right < r8_ovl) ? n_right : r8_ovl;
  const int32_t c_l1 = (n_left < r8_ovl) ? n_left : r8_ovl;
  uint32_t p_lap1 = r30_lap - (uint32_t(c_l1) << 2);
  const uint32_t p_lap1_end = r30_lap - (uint32_t(c_r1) << 2);
  n_left -= c_l1;
  n_right -= c_r1;
  uint32_t p_in1 = r26 - (uint32_t(c_l1) << 3);
  uint32_t p_w1 = r27_w1 - (uint32_t(c_l1) << 2);
  uint32_t p_w2 = r28_w2 + (uint32_t(c_l1) << 2);

  while (p_lap1 > p_lap1_end) {
    p_w1 -= 4u;
    p_lap1 -= 4u;
    p_in1 -= 8u;
    const float prod = LoadGuestF32(base, p_w1) * LoadGuestF32(base, p_lap1);
    const float w2v = LoadGuestF32(base, p_w2);
    p_w2 += 4u;
    const float res = std::fmaf(LoadGuestF32(base, p_in1), w2v, prod) * kScalePos;
    StoreGuestU16(base, out_ea, static_cast<uint16_t>(ClampFloatToPcm16(res)));
    out_ea += byte_stride;
  }

  // Phase 3: overlap-add second half
  const int32_t c_r2 = (n_right < r8_ovl) ? n_right : r8_ovl;
  const int32_t c_l2 = (n_left < r8_ovl) ? n_left : r8_ovl;
  uint32_t p_lap2 = p_lap1 + (uint32_t(c_l2) << 2);
  const uint32_t p_lap2_end = p_lap1 + (uint32_t(c_r2) << 2);
  uint32_t p_in2 = p_in1 + (uint32_t(c_l2) << 3);
  uint32_t p_w1b = p_w1 - (uint32_t(c_l2) << 2);
  uint32_t p_w2b = p_w2 + (uint32_t(c_l2) << 2);
  n_left -= c_l2;
  n_right -= c_r2;

  while (p_lap2 < p_lap2_end) {
    const float x = LoadGuestF32(base, p_in2);
    const float w2v = LoadGuestF32(base, p_w2b);
    const float w_lo = LoadGuestF32(base, p_lap2);
    p_w1b -= 4u;
    const float w1v = LoadGuestF32(base, p_w1b);
    p_in2 += 8u;
    p_w2b += 4u;
    p_lap2 += 4u;
    const float res = std::fmaf(w1v, w_lo, -(x * w2v)) * kScalePos;
    StoreGuestU16(base, out_ea, static_cast<uint16_t>(ClampFloatToPcm16(res)));
    out_ea += byte_stride;
  }

  // Phase 4: trailing direct block output when short block grows to long block
  if (r24_tail != 0) {
    const int32_t lim_r4 = (n_right < r24_tail) ? n_right : r24_tail;
    const int32_t lim_l4 = (n_left < r24_tail) ? n_left : r24_tail;
    uint32_t p_cur4 = p_in2 + (uint32_t(lim_l4) << 3);
    const uint32_t p_end4 = p_in2 + (uint32_t(lim_r4) << 3);
    while (p_cur4 < p_end4) {
      const float val = LoadGuestF32(base, p_cur4) * kScaleNeg;
      p_cur4 += 8u;
      StoreGuestU16(base, out_ea, static_cast<uint16_t>(ClampFloatToPcm16(val)));
      out_ea += byte_stride;
    }
  }

  if (out_ea != out_pcm_init && byte_stride > 0u) {
    banjo::hot::Card(base, out_pcm_init, (out_ea - out_pcm_init) + 2u);
  } else if (out_samples > 0 && byte_stride == 0u) {
    banjo::hot::Card(base, out_pcm_init, 2u);
  }
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_824BA3C0);
DSF_HOT_DECL(sub_824BA3C0);
REX_HOOK_RAW(sub_824BA3C0) {
  if (!NativeSub824BA3C0Body(ctx, base)) [[unlikely]] {
    __imp__sub_824BA3C0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_824A5F60);
DSF_HOT_DECL(sub_824A5F60);
REX_HOOK_RAW(sub_824A5F60) {
  if (!NativeSub824A5F60Body(ctx, base)) [[unlikely]] {
    __imp__sub_824A5F60(ctx, base);
  }
}

// ---------------------------------------------------------------------------
// 23. sub_826540F0 (Single-pass frustum AABB culling, 45 samples across Workers+Main)
//     + sub_824C0630 (Wwise 4-band resonant filter, 3.2% of Audio thread)
// ---------------------------------------------------------------------------
REX_EXTERN(sub_824C0EE8);

namespace {

[[gnu::hot]] bool NativeSub826540F0Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t frustum_ea = ctx.r3.u32 & ~0xFu;
  const uint32_t boxes_ea = ctx.r4.u32 & ~0xFu;
  const uint32_t count = ctx.r5.u32;
  const uint32_t flags_ea = ctx.r6.u32;
  const uint32_t skip_init = ctx.r7.u32 & 0xFFu;  // sub_826538F0: r7==0 fills flags[]=1; r7!=0 preserves existing flags[]

  if (!PlainGuestRange(frustum_ea, 132u)) [[unlikely]] {
    return false;
  }
  const uint32_t num_planes = LoadGuestU32(base, frustum_ea + 128u);
  if (num_planes == 0u || num_planes > 8u) [[unlikely]]
    return false;
  if (count == 0u)
    return true;
  if (count > 0x01000000u ||
      !PlainGuestRange(boxes_ea, count << 5) ||
      !PlainGuestRange(flags_ea, count)) [[unlikely]] {
    return false;
  }

  float px[8], py[8], pz[8], pw[8];
  for (uint32_t p = 0u; p < num_planes; ++p) {
    LoadGuestF32x2(base + frustum_ea + (p << 4), px[p], py[p]);
    LoadGuestF32x2(base + frustum_ea + (p << 4) + 8u, pz[p], pw[p]);
  }

  auto fbits = [](float f) -> uint32_t {
    uint32_t u;
    std::memcpy(&u, &f, 4);
    return u;
  };

  uint8_t* __restrict flags = base + flags_ea;
  const uint8_t* __restrict box_ptr = base + boxes_ea;

  for (uint32_t i = 0u; i < count; ++i, box_ptr += 32u) {
    if ((i & 3u) == 0u && i + 4u < count) {
      __builtin_prefetch(box_ptr + 128u, 0, 3);
    }
    uint8_t vis = (skip_init != 0u) ? (flags[i] & 1u) : 1u;
    if (vis == 0u) {
      flags[i] = 0u;
      continue;
    }

    float ax, ay, az, aw, bx, by, bz, bw;
    LoadGuestF32x2(box_ptr + 0u, ax, ay);
    LoadGuestF32x2(box_ptr + 8u, az, aw);
    LoadGuestF32x2(box_ptr + 16u, bx, by);
    LoadGuestF32x2(box_ptr + 24u, bz, bw);

    const float dx = bx - ax;
    const float dy = by - ay;
    const float dz = bz - az;

    if (bw == aw) [[likely]] {
      for (uint32_t p = 0u; p < num_planes; ++p) {
        const float x0 = px[p] * ax;
        const float y0 = py[p] * ay;
        const float z0 = pz[p] * az;
        const float w0 = pw[p] * aw;
        const float x1 = x0 + px[p] * dx;
        const float y1 = y0 + py[p] * dy;
        const float z1 = z0 + pz[p] * dz;
        const uint32_t res =
            fbits(((x0 + y0) + z0) + w0) &
            fbits(((x0 + y1) + z0) + w0) &
            fbits(((x1 + y0) + z0) + w0) &
            fbits(((x1 + y1) + z0) + w0) &
            fbits(((x0 + y0) + z1) + w0) &
            fbits(((x0 + y1) + z1) + w0) &
            fbits(((x1 + y0) + z1) + w0) &
            fbits(((x1 + y1) + z1) + w0);
        if ((res >> 31) != 0u) {
          vis = 0u;
          break;
        }
      }
    } else {
      for (uint32_t p = 0u; p < num_planes; ++p) {
        const float x0 = px[p] * ax;
        const float y0 = py[p] * ay;
        const float z0 = pz[p] * az;
        const float w0 = pw[p] * aw;
        const float x1 = px[p] * bx;
        const float y1 = py[p] * by;
        const float z1 = pz[p] * bz;
        const float w1 = pw[p] * bw;
        const uint32_t res =
            fbits(((x0 + y0) + z0) + w0) &
            fbits(((x0 + y1) + z0) + w0) &
            fbits(((x1 + y0) + z0) + w0) &
            fbits(((x1 + y1) + z0) + w0) &
            fbits(((x0 + y0) + z1) + w1) &
            fbits(((x0 + y1) + z1) + w1) &
            fbits(((x1 + y0) + z1) + w1) &
            fbits(((x1 + y1) + z1) + w1);
        if ((res >> 31) != 0u) {
          vis = 0u;
          break;
        }
      }
    }
    flags[i] = vis;
  }

  banjo::hot::Card(base, flags_ea, count);
  return true;
}

[[gnu::hot]] bool NativeSub824C0630Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t obj_ea = ctx.r3.u32;
  const uint32_t audio_buf = ctx.r4.u32;
  const uint32_t scratch_ea = ctx.r5.u32;

  if (!PlainGuestRange(obj_ea, 180u) || !PlainGuestRange(audio_buf, 16u) ||
      !PlainGuestRange(scratch_ea, 20480u)) [[unlikely]] {
    return false;
  }

  const uint32_t total_frames = LoadGuestU16(base, audio_buf + 14u);
  if (total_frames == 0u)
    return true;
  const uint32_t out_base = LoadGuestU32(base, audio_buf + 0u);
  const uint32_t n_groups = (LoadGuestU32(base, obj_ea + 176u) + 3u) >> 2;
  const uint32_t groups_ea = LoadGuestU32(base, obj_ea + 16u);

  if (total_frames > 65536u || n_groups > 256u ||
      !PlainGuestRange(out_base, total_frames << 2) ||
      (n_groups != 0u && ((groups_ea & 15u) != 0u || !PlainGuestRange(groups_ea, n_groups * 112u))))
      [[unlikely]] {
    return false;
  }

  constexpr uint32_t kWeightsEa = 0x8204E980u;
  const uint32_t orig_r1 = ctx.r1.u32;
  const uint64_t orig_lr = ctx.lr;
  const uint32_t new_r1 = orig_r1 - 336u;
  StoreGuestU32(base, new_r1, orig_r1);

#if defined(__aarch64__)
  alignas(16) float32x4_t acc[1024];
  const float32x4_t w_vec = LoadBeF32x4(base + kWeightsEa);
#else
  alignas(16) float acc[1024][4];
  float w_f[4];
  for (uint32_t j = 0u; j < 4u; ++j)
    w_f[j] = LoadGuestF32(base, kWeightsEa + (j << 2));
#endif

  uint32_t rem = total_frames;
  uint32_t out_off = 0u;
  while (rem != 0u) {
    const uint32_t chunk = (rem < 1024u) ? rem : 1024u;

    ctx.r1.u32 = new_r1;
    ctx.r3.u64 = obj_ea + 84u;
    ctx.r4.u64 = scratch_ea;
    ctx.r5.u64 = chunk;
    ctx.lr = 0x824C06A0u;
    sub_824C0EE8(ctx, base);

    std::memset(acc, 0, chunk * 16u);

    const uint32_t cur_groups_ea = LoadGuestU32(base, obj_ea + 16u);
    for (uint32_t g = 0u; g < n_groups; ++g) {
      const uint32_t gp = cur_groups_ea + g * 112u;
#if defined(__aarch64__)
      float32x4_t v0 = LoadBeF32x4(base + gp + 0u);
      const float32x4_t v63 = LoadBeF32x4(base + gp + 16u);
      const float32x4_t v7 = LoadBeF32x4(base + gp + 48u);
      const float32x4_t v8 = LoadBeF32x4(base + gp + 64u);
      float32x4_t v12 = LoadBeF32x4(base + gp + 80u);
      float32x4_t v13 = LoadBeF32x4(base + gp + 96u);
      const uint8_t* __restrict in_p = base + scratch_ea;
      for (uint32_t s = 0u; s < chunk; ++s) {
        const float32x4_t old13 = v13;
        v0 = vaddq_f32(v0, v63);
        const float32x4_t in_s = vdupq_n_f32(LoadGuestF32(in_p, s << 2));
        float32x4_t y = vfmaq_f32(in_s, v7, v12);
        y = vfmaq_f32(y, v8, v13);
        v13 = v12;
        const float32x4_t diff = vsubq_f32(y, old13);
        v12 = y;
        acc[s] = vfmaq_f32(acc[s], diff, v0);
      }
      StoreBeF32x4(base + gp + 80u, v12);
      StoreBeF32x4(base + gp + 96u, v13);
      StoreBeF32x4(base + gp + 0u, v0);
#else
      float v0[4], v63[4], v7[4], v8[4], v12[4], v13[4];
      for (uint32_t j = 0u; j < 4u; ++j) {
        v0[j] = LoadGuestF32(base, gp + 0u + (j << 2));
        v63[j] = LoadGuestF32(base, gp + 16u + (j << 2));
        v7[j] = LoadGuestF32(base, gp + 48u + (j << 2));
        v8[j] = LoadGuestF32(base, gp + 64u + (j << 2));
        v12[j] = LoadGuestF32(base, gp + 80u + (j << 2));
        v13[j] = LoadGuestF32(base, gp + 96u + (j << 2));
      }
      for (uint32_t s = 0u; s < chunk; ++s) {
        const float in_s = LoadGuestF32(base, scratch_ea + (s << 2));
        for (uint32_t j = 0u; j < 4u; ++j) {
          const float old13 = v13[j];
          v0[j] += v63[j];
          const float y = std::fmaf(v8[j], v13[j], std::fmaf(v7[j], v12[j], in_s));
          v13[j] = v12[j];
          const float diff = y - old13;
          v12[j] = y;
          acc[s][j] = std::fmaf(diff, v0[j], acc[s][j]);
        }
      }
      for (uint32_t j = 0u; j < 4u; ++j) {
        StoreGuestF32(base, gp + 80u + (j << 2), v12[j]);
        StoreGuestF32(base, gp + 96u + (j << 2), v13[j]);
        StoreGuestF32(base, gp + 0u + (j << 2), v0[j]);
      }
#endif
    }

    const uint32_t cur_out_base = LoadGuestU32(base, audio_buf + 0u);
    const uint32_t dst_ea = cur_out_base + (out_off << 2);
#if defined(__aarch64__)
    for (uint32_t s = 0u; s < chunk; ++s) {
      const float32x4_t prod = vmulq_f32(acc[s], w_vec);
      const float sum = vaddvq_f32(prod);
      StoreGuestF32(base, dst_ea + (s << 2), sum);
    }
#else
    for (uint32_t s = 0u; s < chunk; ++s) {
      const float sum = acc[s][0] * w_f[0] + acc[s][1] * w_f[1] + acc[s][2] * w_f[2] +
                        acc[s][3] * w_f[3];
      StoreGuestF32(base, dst_ea + (s << 2), sum);
    }
#endif

    rem -= chunk;
    out_off += chunk;
  }

  ctx.r1.u32 = orig_r1;
  ctx.lr = orig_lr;
  if (n_groups != 0u)
    banjo::hot::Card(base, LoadGuestU32(base, obj_ea + 16u), n_groups * 112u);
  banjo::hot::Card(base, LoadGuestU32(base, audio_buf + 0u), total_frames << 2);
  return true;
}

}  // namespace

REX_EXTERN(__imp__sub_826540F0);
DSF_HOT_DECL(sub_826540F0);
REX_HOOK_RAW(sub_826540F0) {
  if (!NativeSub826540F0Body(ctx, base)) [[unlikely]] {
    __imp__sub_826540F0(ctx, base);
  }
}

REX_EXTERN(__imp__sub_824C0630);
DSF_HOT_DECL(sub_824C0630);
REX_HOOK_RAW(sub_824C0630) {
  if (!NativeSub824C0630Body(ctx, base)) [[unlikely]] {
    __imp__sub_824C0630(ctx, base);
  }
}

namespace {
// 24. sub_82433558 (Wwise RTPC curve evaluator, hot leaf called from sub_82437E80)
[[gnu::hot]] bool NativeSub82433558Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t curve_ea = ctx.r3.u32;
  if (!PlainGuestRange(curve_ea, 12u)) [[unlikely]]
    return false;
  const uint32_t out_scale = LoadGuestU32(base, curve_ea + 8u);
  if (out_scale != 0u) [[unlikely]]
    return false;
  const uint32_t pts_ea = LoadGuestU32(base, curve_ea + 0u);
  const uint32_t n = LoadGuestU32(base, curve_ea + 4u);
  if (pts_ea == 0u || n == 0u) {
    ctx.f1.f64 = 0.0;
    return true;
  }
  if (n > 1024u || !PlainGuestRange(pts_ea, n * 12u)) [[unlikely]]
    return false;
  if (n == 1u) {
    ctx.f1.f64 = static_cast<double>(LoadGuestF32(base, pts_ea + 4u));
    return true;
  }
  const float x = static_cast<float>(ctx.f1.f64);
  const uint8_t* __restrict p = base + pts_ea;
  for (uint32_t i = 0u; i < n; ++i, p += 12u) {
    const float x0 = LoadGuestF32(p, 0u);
    if (x <= x0) {
      ctx.f1.f64 = static_cast<double>(LoadGuestF32(p, 4u));
      return true;
    }
    if (i + 1u < n) {
      const float x1 = LoadGuestF32(p, 12u);
      if (x < x1) {
        const uint32_t interp = LoadGuestU32(p, 8u);
        if (interp == 4u) [[likely]] {
          const float y0 = LoadGuestF32(p, 4u);
          const float y1 = LoadGuestF32(p, 16u);
          const float t = (x - x0) / (x1 - x0);
          ctx.f1.f64 = static_cast<double>(y0 + t * (y1 - y0));
          return true;
        }
        if (interp == 9u) {
          ctx.f1.f64 = static_cast<double>(LoadGuestF32(p, 4u));
          return true;
        }
        return false;
      }
    } else {
      ctx.f1.f64 = static_cast<double>(LoadGuestF32(p, 4u));
      return true;
    }
  }
  return false;
}
}  // namespace

REX_EXTERN(__imp__sub_82433558);
DSF_HOT_DECL(sub_82433558);
REX_HOOK_RAW(sub_82433558) {
  if (!NativeSub82433558Body(ctx, base)) [[unlikely]] {
    __imp__sub_82433558(ctx, base);
  }
}

// 25. sub_824487C8 (Wwise CAkSinkXBox360::Init, discovered via D:\CODE\SDNX sdretail_audio_stereo):
//     Switches Wwise's internal speaker mask/channel count from 5.1 (0x3F / 6 ch) to 2.0 stereo
//     (0x3 / 2 ch), which Wwise natively supports in sub_82448940 and matches Switch's stereo
//     audout output — cutting Wwise mixing/panning/reverb/filter work up to ~3x!
REX_EXTERN(__imp__sub_824487C8);
REX_HOOK_RAW(sub_824487C8) {
  const uint32_t self = ctx.r3.u32;
  __imp__sub_824487C8(ctx, base);
  if (ctx.r3.u32 == 1u && self != 0u && PlainGuestRange(self + 32u, 12u)) {
    const uint32_t mask = LoadGuestU32(base, self + 32u);
    const uint32_t channels = LoadGuestU32(base, self + 40u);
    if (mask == 0x3Fu && channels == 6u) {
      StoreGuestU32(base, self + 32u, 0x3u);
      StoreGuestU32(base, self + 40u, 2u);
      banjo::hot::Card(base, self + 32u, 12u);
      REXLOG_INFO("[dsf_audio] Wwise CAkSinkXBox360::Init: speaker mask {:#x} / {} ch -> 0x3 / 2 ch (stereo)",
                  mask, channels);
    }
  }
}

namespace {
// 26. sub_824BAC08 (Wwise 4-delay-line FDN reverb / Hadamard diffuser, #1 Wwise hotspot: 14.7%!)
[[gnu::hot]] bool NativeSub824BAC08Body(PPCContext& ctx, uint8_t* __restrict base) {
  const uint32_t st_ea = ctx.r3.u32;
  const uint32_t in_ea = ctx.r4.u32;
  const uint32_t out_ea = ctx.r5.u32;
  const uint32_t n = ctx.r6.u32;

  if (!PlainGuestRange(st_ea, 96u)) [[unlikely]]
    return false;
  if (n == 0u)
    return true;
  if (n > 0x00100000u || !PlainGuestRange(in_ea, n << 2) || !PlainGuestRange(out_ea, n << 2))
      [[unlikely]] {
    return false;
  }

  const uint32_t max0 = LoadGuestU32(base, st_ea + 0u);
  const uint32_t buf0_ea = LoadGuestU32(base, st_ea + 4u);
  uint32_t pos0 = LoadGuestU32(base, st_ea + 8u);
  const uint32_t max1 = LoadGuestU32(base, st_ea + 12u);
  const uint32_t buf1_ea = LoadGuestU32(base, st_ea + 16u);
  uint32_t pos1 = LoadGuestU32(base, st_ea + 20u);
  const uint32_t max2 = LoadGuestU32(base, st_ea + 24u);
  const uint32_t buf2_ea = LoadGuestU32(base, st_ea + 28u);
  uint32_t pos2 = LoadGuestU32(base, st_ea + 32u);
  const uint32_t max3 = LoadGuestU32(base, st_ea + 36u);
  const uint32_t buf3_ea = LoadGuestU32(base, st_ea + 40u);
  uint32_t pos3 = LoadGuestU32(base, st_ea + 44u);

  if (max0 == 0u || max1 == 0u || max2 == 0u || max3 == 0u ||
      pos0 >= max0 || pos1 >= max1 || pos2 >= max2 || pos3 >= max3 ||
      max0 > 0x00100000u || max1 > 0x00100000u || max2 > 0x00100000u || max3 > 0x00100000u ||
      !PlainGuestRange(buf0_ea, max0 << 2) || !PlainGuestRange(buf1_ea, max1 << 2) ||
      !PlainGuestRange(buf2_ea, max2 << 2) || !PlainGuestRange(buf3_ea, max3 << 2)) [[unlikely]] {
    return false;
  }

  float z0 = LoadGuestF32(base, st_ea + 48u);
  const float b0 = LoadGuestF32(base, st_ea + 52u);
  const float a0 = LoadGuestF32(base, st_ea + 56u);
  float z1 = LoadGuestF32(base, st_ea + 60u);
  const float b1 = LoadGuestF32(base, st_ea + 64u);
  const float a1 = LoadGuestF32(base, st_ea + 68u);
  float z2 = LoadGuestF32(base, st_ea + 72u);
  const float b2 = LoadGuestF32(base, st_ea + 76u);
  const float a2 = LoadGuestF32(base, st_ea + 80u);
  float z3 = LoadGuestF32(base, st_ea + 84u);
  const float b3 = LoadGuestF32(base, st_ea + 88u);
  const float a3 = LoadGuestF32(base, st_ea + 92u);

  uint32_t* __restrict d0 = reinterpret_cast<uint32_t*>(base + buf0_ea);
  uint32_t* __restrict d1 = reinterpret_cast<uint32_t*>(base + buf1_ea);
  uint32_t* __restrict d2 = reinterpret_cast<uint32_t*>(base + buf2_ea);
  uint32_t* __restrict d3 = reinterpret_cast<uint32_t*>(base + buf3_ea);
  const uint32_t* __restrict in_p = reinterpret_cast<const uint32_t*>(base + in_ea);
  uint32_t* __restrict out_p = reinterpret_cast<uint32_t*>(base + out_ea);

  auto raw_to_f = [](uint32_t raw) -> float {
    const uint32_t h = __builtin_bswap32(raw);
    float f;
    std::memcpy(&f, &h, 4);
    return f;
  };
  auto f_to_raw = [](float f) -> uint32_t {
    uint32_t h;
    std::memcpy(&h, &f, 4);
    return __builtin_bswap32(h);
  };

  for (uint32_t i = 0u; i < n; ++i) {
    const float y0 = raw_to_f(d0[pos0]);
    const float y1 = raw_to_f(d1[pos1]);
    const float y2 = raw_to_f(d2[pos2]);
    const float y3 = raw_to_f(d3[pos3]);
    const float x = raw_to_f(in_p[i]);
    const float out_prev = raw_to_f(out_p[i]);

    z2 = b2 * y2 - a2 * z2;
    z3 = b3 * y3 - a3 * z3;
    z1 = b1 * y1 - a1 * z1;
    z0 = b0 * y0 - a0 * z0;

    const float t8 = z3 + z2;
    const float t7 = z0 - z1;
    const float t6 = t8 + z1;
    const float t5 = t7 + z2;
    const float t4 = t6 + z0;
    const float t3 = t5 - z3;
    const float fb = t4 * -0.5f;

    out_p[i] = f_to_raw(t3 + out_prev);
    d0[pos0] = f_to_raw((z1 + fb) + x);
    d1[pos1] = f_to_raw((z2 + fb) + x);
    d2[pos2] = f_to_raw((z3 + fb) + x);
    d3[pos3] = f_to_raw((z0 + fb) + x);

    if (++pos0 == max0) pos0 = 0u;
    if (++pos1 == max1) pos1 = 0u;
    if (++pos2 == max2) pos2 = 0u;
    if (++pos3 == max3) pos3 = 0u;
  }

  float k_anti;
  const uint32_t k_bits = 0x219392EFu;
  std::memcpy(&k_anti, &k_bits, 4);
  z1 = (z1 + k_anti) - k_anti;
  z2 = (z2 + k_anti) - k_anti;
  z3 = (z3 + k_anti) - k_anti;
  z0 = (z0 + k_anti) - k_anti;

  StoreGuestU32(base, st_ea + 8u, pos0);
  StoreGuestU32(base, st_ea + 20u, pos1);
  StoreGuestU32(base, st_ea + 32u, pos2);
  StoreGuestU32(base, st_ea + 44u, pos3);
  StoreGuestF32(base, st_ea + 48u, z0);
  StoreGuestF32(base, st_ea + 60u, z1);
  StoreGuestF32(base, st_ea + 72u, z2);
  StoreGuestF32(base, st_ea + 84u, z3);

  banjo::hot::Card(base, st_ea, 96u);
  banjo::hot::Card(base, out_ea, n << 2);
  banjo::hot::Card(base, buf0_ea, max0 << 2);
  banjo::hot::Card(base, buf1_ea, max1 << 2);
  banjo::hot::Card(base, buf2_ea, max2 << 2);
  banjo::hot::Card(base, buf3_ea, max3 << 2);
  return true;
}
}  // namespace

REX_EXTERN(__imp__sub_824BAC08);
DSF_HOT_DECL(sub_824BAC08);
REX_HOOK_RAW(sub_824BAC08) {
  if (!NativeSub824BAC08Body(ctx, base)) [[unlikely]] {
    __imp__sub_824BAC08(ctx, base);
  }
}
