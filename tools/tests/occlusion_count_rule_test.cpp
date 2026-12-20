// Port 550 (fnxf_xiii-2): app/src/renut_engine/gpu/occlusion_count_rule.h, a real occlusion query's count less the
// renderer's own draws.
//  - END - BEGIN - own; never negative (a counter gone back, more own than counted).
//  - One exclusion: its END - BEGIN, 0 when the counter went back.
//
// Build: clang++ -std=c++20 -O2 -static -I app/src tools/tests/occlusion_count_rule_test.cpp -o ocr && ./ocr (exit 0: all pass)
#include "renut_engine/gpu/occlusion_count_rule.h"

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
  Check(OcclusionGameSamples(1000, 5000, 0) == 4000, "no own draws: END - BEGIN");
  Check(OcclusionGameSamples(1000, 5000, 1500) == 2500, "the renderer's own taken off");
  Check(OcclusionGameSamples(1000, 5000, 4000) == 0, "all own: 0");
  Check(OcclusionGameSamples(1000, 5000, 9000) == 0, "more own than counted: 0");
  Check(OcclusionGameSamples(5000, 1000, 0) == 0, "a counter gone back: 0");
  Check(OcclusionOwnSamples(200, 7573000) == 7572800, "an exclusion's samples");
  Check(OcclusionOwnSamples(7573000, 200) == 0, "an exclusion whose counter went back: 0");
  if (failures) {
    std::printf("occlusion_count_rule: %d failed\n", failures);
    return 1;
  }
  std::printf("occlusion_count_rule: all pass\n");
  return 0;
}
