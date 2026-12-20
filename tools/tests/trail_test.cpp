// Port 779 (2026-12-14): rex::trail::Follower (sdk/include/rex/trail.h), which keeps the place in a game thread's last round and says
// what comes next. A thread that visits objects in rounds is played here, and each visit is looked up among the lines asked for
// before it. Part 1: the same round again. 2: a tenth gone and a tenth new each round. 3: blocks in another order. 4: 60 rounds (the
// ring wraps nine times) and the count of entries over 2^32. 5: the helper stands still, for a fifth of a round each round, and for two
// and a half rings once. 6: a ring nobody writes. 7: it never writes the ring.
// Port 787, fans: 8: an object's entry brings all the lines of its fan, at each of the four places an object can have in its line, and no other line.
// 9: no more lines than `lines` are on their way. 10: FanRows: places in one line count once, too many lines or too far away are refused; an entry
// of a fan nobody gave is passed over.
// Port 790: 11: without fans a shorter loop asks (its table fetched early): the same lines in the same order as the general one, over rounds that change.
// Port 792: 12: the judge's phases (each pair has one of each, the order turns), its median, and its verdicts; and the follower without asks keeps
// the same place as with them.
//
//   clang++ -std=c++23 -O2 -Isdk/include tools/tests/trail_test.cpp -o trail_test && ./trail_test
#include <rex/trail.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <random>
#include <unordered_map>
#include <vector>

using namespace rex::trail;

int failures = 0;

struct Game {
  std::vector<uint32_t> ring = std::vector<uint32_t>(kSize);
  std::unique_ptr<Follower> f = std::make_unique<Follower>();
  uint32_t w;
  std::unordered_map<uint32_t, uint32_t> asked;  // line -> the visit at which it was asked for
  uint32_t visits = 0, hit = 0, lines = 0;
  explicit Game(uint32_t first = kSize) : w(first) { f->Start(ring.data(), first); }
  void Help(uint32_t most = 64) {
    bool left = true;
    while (left) {
      f->Step(w & kMask, most, 48, [&](uint32_t line) { asked[line] = visits; ++lines; }, &left);
    }
  }
  void Visit(uint32_t line) {
    ++visits;
    const auto i = asked.find(line);
    hit += i != asked.end() && visits - i->second < 8192;  // (as long as the follower takes a line to be there)
    ring[w++ & kMask] = line;
  }
  double Round(const std::vector<uint32_t>& lines, uint32_t every = 5) {
    const uint32_t v = visits, h = hit;
    for (size_t k = 0; k < lines.size(); ++k) {
      Visit(lines[k]);
      if (every && k % every == 0) Help();
    }
    return 100.0 * (hit - h) / (visits - v);
  }
};

void Want(const char* what, double got, double least) {
  std::printf("  %-46s %6.1f %% (at least %.0f)\n", what, got, least);
  if (got < least) ++failures;
}

int main() {
  std::mt19937 rng(779);
  const auto Line = [&] { return 1 + rng() % (kLine - 1); };
  std::vector<uint32_t> round(20000);
  for (uint32_t& l : round) l = Line();
  for (size_t k = 100; k < round.size(); k += 7) round[k] = round[k - 1 - rng() % 90];  // lines that come twice

  {
    Game g;
    Want("1: the first round (nothing to know yet)", g.Round(round), 0);
    Want("1: the second", g.Round(round), 97);
    Want("1: the third", g.Round(round), 97);
  }
  {
    Game g;
    auto now = round;
    g.Round(now);
    double sum = 0;
    for (int r = 0; r < 10; ++r) {
      std::vector<uint32_t> next;
      for (const uint32_t l : now) {
        if (rng() % 10 == 0) continue;
        next.push_back(l);
        if (rng() % 10 == 0) next.push_back(Line());
      }
      now = next;
      sum += g.Round(now);
    }
    Want("2: a tenth gone, a tenth new, each round", sum / 10, 80);
  }
  {
    Game g;
    g.Round(round);
    double sum = 0;
    for (int r = 0; r < 10; ++r) {
      std::vector<std::vector<uint32_t>> blocks;
      for (size_t k = 0; k < round.size(); k += 1000) blocks.emplace_back(round.begin() + k, round.begin() + std::min(round.size(), k + 1000));
      std::shuffle(blocks.begin(), blocks.end(), rng);
      std::vector<uint32_t> next;
      for (const auto& b : blocks) next.insert(next.end(), b.begin(), b.end());
      sum += g.Round(next);
    }
    Want("3: blocks of 1,000 in another order each round", sum / 10, 85);
  }
  for (const uint32_t first : {kSize, 0xFFFF0000u}) {
    Game g(first);
    g.Round(round);
    double least = 100;
    for (int r = 0; r < 60; ++r) least = std::min(least, g.Round(round));
    Want(first == kSize ? "4: 60 rounds, the worst" : "4: 60 rounds over the count's end, the worst", least, 97);
  }
  {
    Game g;
    g.Round(round);
    double sum = 0;
    for (int r = 0; r < 10; ++r) {
      const uint32_t h = g.hit;
      const size_t away = rng() % 16000;
      for (size_t k = 0; k < round.size(); ++k) {
        g.Visit(round[k]);
        if (k % 5 == 0 && (k < away || k >= away + 4000)) g.Help();
      }
      sum += 100.0 * (g.hit - h) / round.size();
    }
    Want("5: away for a fifth of each round", sum / 10, 76);
    for (int r = 0; r < 16; ++r) g.Round(round, 0);  // 320,000 visits without the helper
    g.Help();
    Want("5: after two and a half rings without it", g.Round(round), 97);
  }
  {
    Game g;
    if (g.f->Step(g.w & kMask, 1000, 48, [](uint32_t) { ++failures; })) ++failures;
  }
  {
    Game g;
    uint32_t wrong = 0;
    std::vector<uint32_t> copy(kSize);
    for (int r = 0; r < 12; ++r)
      for (size_t k = 0; k < round.size(); ++k) {
        g.Visit(round[k]);
        copy[(g.w - 1) & kMask] = round[k];
        if (k % 3000 == 0) {
          for (uint32_t d = 1; d <= 2500; ++d) wrong += g.ring[(g.w - d) & kMask] != copy[(g.w - d) & kMask];
          g.Help();
        }
      }
    if (wrong) ++failures;
    std::printf("  7: entries changed: %u\n", wrong);
  }
  {
    const int offsets[] = {0, 12, 100, 304, 1500, 1508, -8};
    static Fan rows[8];
    if (!FanRows(offsets, 7, rows) || !FanRows(offsets + 4, 1, rows + 4)) ++failures;
    std::vector<uint32_t> objects(6000);
    for (uint32_t& o : objects) o = 0xA0010000u + 16 * (rng() % 0x3000000u);
    Game g;
    g.f->fans = rows, g.f->rows = 8;
    uint64_t wanted = 0, there = 0, stray = 0;
    for (int r = 0; r < 4; ++r) {
      for (size_t k = 0; k < objects.size(); ++k) {
        const uint32_t o = objects[k], fan = k % 3 == 0;
        if (r == 3) {
          for (int i = fan ? 4 : 0; i < (fan ? 5 : 7); ++i) {
            const auto at = g.asked.find((o + uint32_t(offsets[i])) >> 6);
            ++wanted, there += at != g.asked.end() && g.visits - at->second < 5000;  // in this round, not in the last
          }
        }
        ++g.visits;
        g.ring[g.w++ & kMask] = FanEntry(o, fan);
        if (k % 5 == 0) g.Help();
      }
      if (r == 2) {
        std::unordered_map<uint32_t, bool> own;
        for (size_t k = 0; k < objects.size(); ++k)
          for (int i = k % 3 == 0 ? 4 : 0; i < (k % 3 == 0 ? 5 : 7); ++i) own[(objects[k] + uint32_t(offsets[i])) >> 6] = true;
        for (const auto& [line, when] : g.asked) stray += !own.count(line);
      }
    }
    Want("8: an object's places, asked for before it came", 100.0 * there / wanted, 97);
    std::printf("  8: lines of no object's fan: %llu\n", (unsigned long long)stray);
    if (stray) ++failures;
  }
  {
    int offsets[12];
    for (int i = 0; i < 12; ++i) offsets[i] = 64 * i;
    static Fan rows[4];
    if (!FanRows(offsets, 12, rows)) ++failures;
    Game g;
    g.f->fans = rows, g.f->rows = 4, g.f->lines = 600;
    std::vector<uint32_t> objects(3000);
    for (uint32_t& o : objects) o = 0xA0010000u + 1024 * (rng() % 0xC0000u);
    uint32_t most = 0;
    for (int r = 0; r < 3; ++r)
      for (size_t k = 0; k < objects.size(); ++k) {
        g.ring[g.w++ & kMask] = FanEntry(objects[k], 0);
        if (k % 5) continue;
        g.Help();
        // asked for, and not come to: an entry brings twelve lines
        if (r == 2 && k > 100) {
          uint32_t open = 0;
          for (size_t d = k + 1; d < std::min(k + 400, objects.size()); ++d) open += g.asked.count(objects[d] >> 6) ? 12 : 0;
          most = std::max(most, open);
          g.asked.erase(objects[k] >> 6);
        }
        if (r == 1 && k + 5 >= objects.size()) g.asked.clear();
      }
    std::printf("  9: lines on their way at most: %u (allowed 600, and what one entry brings)\n", most);
    if (most > 660 || most < 500) ++failures;
  }
  {
    Fan rows[4];
    int many[16], far[] = {8200}, back[] = {-8300}, same[] = {4, 60, 8, 20};
    for (int i = 0; i < 16; ++i) many[i] = 64 * i;
    const bool refused = !FanRows(many, 16, rows) && !FanRows(far, 1, rows) && !FanRows(back, 1, rows);
    const bool once = FanRows(same, 4, rows) && rows[0].count == 1 && rows[1].count == 2;
    Game g;  // no fans given: the entries are nothing
    for (int r = 0; r < 3; ++r)
      for (uint32_t k = 0; k < 3000; ++k) {
        g.ring[g.w++ & kMask] = FanEntry(0xA0000000u + 4096 * k, 2);
        if (k % 5 == 0) g.Help();
      }
    if (!refused || !once || g.lines) ++failures;
    std::printf("  10: refused %d, one line once %d, lines asked for without a fan %u\n", refused, once, g.lines);
  }
  {
    auto ring = std::make_unique<uint32_t[]>(kSize);
    auto plain = std::make_unique<Follower>(), general = std::make_unique<Follower>();
    Fan rows[4];
    const int one[] = {0};
    FanRows(one, 1, rows);
    general->fans = rows, general->rows = 4, general->lines = 1u << 30;
    for (Follower* f : {plain.get(), general.get()}) f->Start(ring.get());
    std::vector<uint32_t> round(20000), a, b;
    for (uint32_t& l : round) l = rng() % 30000;  // (lines that come again within a round, too)
    uint32_t w = 0;
    size_t asked = 0;
    int differ = 0;
    for (int r = 0; r < 12; ++r) {
      for (size_t k = 0; k < round.size(); ++k) {
        ring[w++ & kMask] = rng() % 40 ? round[k] : rng() % 30000;
        if (rng() % 50) continue;
        bool left_a = false, left_b = false;
        do {
          a.clear(), b.clear();
          const uint32_t ta = plain->Step(w & kMask, 1024, 256, [&](uint32_t l) { a.push_back(l); }, &left_a);
          const uint32_t tb = general->Step(w & kMask, 1024, 256, [&](uint32_t l) { b.push_back(l); }, &left_b);
          asked += a.size();
          if (a != b || ta != tb || left_a != left_b) ++differ;
        } while (left_a && left_b);
      }
      for (int k = 0; k < 600; ++k) round[rng() % round.size()] = rng() % 30000;
    }
    std::printf("  11: %zu lines asked for, %d looks that differ from the general loop's\n", asked, differ);
    if (differ || asked < 50000) ++failures;
  }
  {  // 12: the judge (port 792)
    int bad = 0;
    for (uint32_t p = 0; p < 64; p += 2) bad += Judge::Asking(p) == Judge::Asking(p + 1);  // one of each in a pair
    bad += !(Judge::Asking(0) && !Judge::Asking(1) && !Judge::Asking(2) && Judge::Asking(3) && Judge::Asking(4));
    const float odd[] = {1.05f, 0.90f, 0.97f}, even[] = {0.80f, 1.20f, 0.95f, 0.99f}, one[] = {0.9f};
    bad += Judge::Median(odd, 3) != 0.97f;
    bad += std::abs(Judge::Median(even, 4) - 0.97f) > 1e-6f;
    bad += Judge::Median(one, 0) != 1.0f;
    bad += Judge::Keep(odd, 3, 2, 0.01) != 1;   // 0.97: 3 % less, 1 % wanted
    bad += Judge::Keep(odd, 3, 2, 0.05) != 0;   // 5 % wanted
    bad += Judge::Keep(odd, 3, 4, 0.01) != -1;  // too few pairs
    bad += Judge::Keep(odd, 0, 0, 0.01) != -1;  // none at all
    const float pgr3[] = {1.025f, 1.02f, 1.03f, 0.99f, 1.024f, 1.021f}, katamari[] = {0.92f, 0.91f, 0.95f, 1.01f, 0.90f, 0.93f};
    bad += Judge::Keep(pgr3, 6, 3, 0.01) != 0;
    bad += Judge::Keep(katamari, 6, 3, 0.01) != 1;
    float many[80];
    for (int i = 0; i < 80; ++i) many[i] = i < 64 ? 0.9f : 2.0f;  // only the first 64 count
    bad += Judge::Median(many, 80) != 0.9f;
    // without the asks the follower keeps the same place: the next asking look asks for the same lines as one that asked throughout
    std::vector<uint32_t> ring(kSize);
    auto a = std::make_unique<Follower>(), b = std::make_unique<Follower>();
    a->Start(ring.data()), b->Start(ring.data());
    std::mt19937 rng(12);
    std::vector<uint32_t> round(30000), la, lb;
    for (uint32_t& l : round) l = rng() % 50000;
    uint32_t w = 0;
    int differ = 0;
    for (int r = 0; r < 10; ++r) {
      for (size_t k = 0; k < round.size(); ++k) {
        ring[w++ & kMask] = round[k];
        if (k % 300) continue;
        const bool quiet = r >= 3 && r < 6;  // b: three rounds without asks
        bool left_a = false, left_b = false;
        do {
          la.clear(), lb.clear();
          a->Step(w & kMask, 1024, 256, [&](uint32_t l) { la.push_back(l); }, &left_a);
          if (quiet) b->Step(w & kMask, 1024, 256, [](uint32_t) {}, &left_b);
          else b->Step(w & kMask, 1024, 256, [&](uint32_t l) { lb.push_back(l); }, &left_b);
          if (!quiet && r >= 6 && la != lb) ++differ;
        } while (left_a || left_b);
      }
    }
    std::printf("  12: the judge's phases, medians and verdicts: %d wrong; after rounds without asks, %d looks that differ\n", bad, differ);
    if (bad || differ) ++failures;
  }
  std::printf("trail_test: %s (%d failures)\n", failures ? "FAIL" : "PASS", failures);
  return failures != 0;
}
