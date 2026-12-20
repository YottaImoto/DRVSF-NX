// Ports 570-572: app/src/renut_engine/gpu/render/render_thread_rules.h, three of pgr4-nx's render-thread rules.
//  - ContainedOffsetOf (port 570): a range inside a queued copy only with the same end, a start at or after its start and
//    16-byte steps from it; its offset in the chunk; PGR4's case (five draws from their own offsets to one buffer's end);
//    no offset past 4 GB;
//  - ConstCompareSkip / ConstCompareNote (port 571): skipping starts only after 1,024 compares with under 1 in 10 the same,
//    still compares 1 group in 32 while skipping, and stops when the rate comes back;
//  - MeshFillOther (port 572): a free first entry is filled, else a free or longer-unproven other.
//
// Build: clang++ -std=c++20 -O2 -static -I app/src tools/tests/render_thread_rules_test.cpp -o rtr && ./rtr
#include "renut_engine/gpu/render/render_thread_rules.h"

#include <cstdio>

using namespace renut::gpu;

namespace {

int failures = 0;

void Check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

}  // namespace

int main() {
  // Port 570.
  const uintptr_t base = 0x10000000u;
  const uint32_t whole = 2520000;  // PGR4's buffer, from the first draw's offset to its end
  Check(ContainedOffsetOf(base, base + whole, 4096, base, whole) == 4096, "the copy itself: its own offset");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 84, whole - 84) == UINT32_MAX,
        "84 bytes on (not a multiple of 16): its own copy");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 112, whole - 112) == 4096 + 112,
        "112 bytes on: inside, at the copy's offset + 112");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 112, whole - 116) == UINT32_MAX, "another end: not inside");
  Check(ContainedOffsetOf(base + 16, base + whole, 0, base, whole) == UINT32_MAX, "a start before the copy's: not inside");
  Check(ContainedOffsetOf(base, base + whole, 0, 0, whole) == UINT32_MAX, "no source: not inside");
  Check(ContainedOffsetOf(0, whole, 0, 16, whole - 16) == UINT32_MAX, "no copy: not inside");
  Check(ContainedOffsetOf(base, base + 0x100000000ull + 64, 0xFFFFFF00u, base + 0x100000000ull, 64) == UINT32_MAX,
        "an offset past 4 GB: not inside");
  // Port 696 (street12_fetch_suffix_align): a word's phase (mask 3), a double word's (7); any other mask is 16 bytes'.
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 84, whole - 84, 3u) == 4096 + 84,
        "mask 3: 84 bytes on is inside (the crowd's 12-byte records)");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 82, whole - 82, 3u) == UINT32_MAX,
        "mask 3: 82 bytes on (not a word) is its own copy");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 84, whole - 84, 7u) == UINT32_MAX,
        "mask 7: 84 bytes on (not a multiple of 8) is its own copy");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 88, whole - 88, 7u) == 4096 + 88, "mask 7: 88 bytes on");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 84, whole - 84, 5u) == UINT32_MAX,
        "mask 5 (not a phase): taken as 15, 84 bytes on is its own copy");
  Check(ContainedOffsetOf(base, base + whole, 4096, base + 112, whole - 112, 0u) == 4096 + 112,
        "mask 0 (not a phase): taken as 15, 112 bytes on is inside");

  // Port 571.
  ConstCompareRate r;
  Check(!ConstCompareSkip(r), "no skipping before a rate is known");
  for (int i = 0; i < 1023; ++i)
    ConstCompareNote(r, i % 25 == 0);  // 4 % the same
  Check(!r.skip, "still compared before 1,024");
  ConstCompareNote(r, false);
  Check(r.skip && r.seen == 0, "under 1 in 10 the same over 1,024: skipping");
  int compared = 0;
  for (int i = 0; i < 3200; ++i)
    compared += ConstCompareSkip(r) ? 0 : 1;
  Check(compared == 100, "while skipping, 1 group in 32 is still compared");
  for (int i = 0; i < 1024; ++i)
    ConstCompareNote(r, i % 5 == 0);  // 20 % the same
  Check(!r.skip, "1 in 5 the same: compared again");
  ConstCompareRate at_ten;
  for (int i = 0; i < 1024; ++i)
    ConstCompareNote(at_ten, i % 10 == 0);  // 103 of 1,024: just over 1 in 10
  Check(!at_ten.skip, "1 in 10 the same: compared (skips only under it)");

  // Port 572.
  Check(!MeshFillOther(true, false, 5, 9), "a free first entry is filled");
  Check(!MeshFillOther(true, true, 5, 9), "both free: the first");
  Check(MeshFillOther(false, true, 5, 9), "first in use, other free: the other");
  Check(MeshFillOther(false, false, 9, 5), "both in use: the one proven longer ago (the other)");
  Check(!MeshFillOther(false, false, 5, 9), "both in use: the one proven longer ago (the first)");
  Check(!MeshFillOther(false, false, 7, 7), "proven at the same flush: the first");

  std::printf("render_thread_rules_test: %s\n", failures ? "FAILED" : "all pass");
  return failures ? 1 : 0;
}
