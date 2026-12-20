// Port 534 (wwe2k14-nx): rex/system/stale_stash_rule.h, when a dispatcher header's stashed handle is answered.
//  - Header types 0 and 1 name an event, 2 a mutant, 5 a semaphore; every other type is not checked.
//  - Key on: a checked kind is answered only with a live object of that kind (a dead handle, or an object of another
//    kind, is replaced); an unchecked kind is answered as before, a dead handle's null included.
//  - Key off: every stash is answered as before.
//
// Build: clang++ -std=c++20 -O2 -static -I sdk/include tools/tests/stale_stash_rule_test.cpp -o ssr && ./ssr (exit 0: all pass)
#include "rex/system/stale_stash_rule.h"

#include <cstdio>
#include <initializer_list>

using rex::system::StashAnswers;
using rex::system::StashKind;
using rex::system::StashKindOfHeader;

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
  Check(StashKindOfHeader(0) == StashKind::kEvent && StashKindOfHeader(1) == StashKind::kEvent, "0 and 1: an event");
  Check(StashKindOfHeader(2) == StashKind::kMutant, "2: a mutant");
  Check(StashKindOfHeader(5) == StashKind::kSemaphore, "5: a semaphore");
  bool others = true;
  for (int t : {-1, 3, 4, 6, 7, 8, 9, 18, 19, 20, 21, 22, 23, 24, 255})
    others = others && StashKindOfHeader(t) == StashKind::kUnchecked;
  Check(others, "threads, timers, queues and the rest: not checked");

  const StashKind kinds[] = {StashKind::kEvent, StashKind::kMutant, StashKind::kSemaphore};
  bool same = true, other = true, dead = true;
  for (StashKind want : kinds) {
    same = same && StashAnswers(true, want, true, want);
    dead = dead && !StashAnswers(true, want, false, StashKind::kUnchecked);
    for (StashKind have : kinds)
      if (have != want)
        other = other && !StashAnswers(true, want, true, have);
    other = other && !StashAnswers(true, want, true, StashKind::kUnchecked);  // a file, a thread...
  }
  Check(same, "on: a live object of the header's kind is answered");
  Check(other, "on: an object of another kind (an event's header naming a file, a mutant...) is replaced");
  Check(dead, "on: a handle that names nothing is replaced");
  Check(StashAnswers(true, StashKind::kUnchecked, false, StashKind::kUnchecked) &&
            StashAnswers(true, StashKind::kUnchecked, true, StashKind::kEvent),
        "on, an unchecked header: as before");
  bool off = true;
  for (StashKind want : kinds)
    off = off && StashAnswers(false, want, false, StashKind::kUnchecked) && StashAnswers(false, want, true, StashKind::kMutant);
  Check(off, "off: every stash as before");
  if (failures) {
    std::printf("stale_stash_rule: %d failed\n", failures);
    return 1;
  }
  std::printf("stale_stash_rule: all pass\n");
  return 0;
}
