// Port 457 (2026-11-30): host test of sdk/include/rex/audio/conversion.h's NEON stereo folds (fold_neon, the
// AArch64 branch of sequential_6_BE_to_interleaved_2_LE and front_2_of_6_BE_to_interleaved_2_LE) against the scalar
// forms beside them (port 399's NaN-safe folds), bit for bit: the outputs and the non-finite counts. The header's
// AArch64 branch cannot be compiled on the PC (REX_ARCH_AMD64 takes the SSE one), so both forms are copied here as
// they are there (keep them in step), the NEON one through simde's NEON. Random guest words (any bit pattern: NaNs,
// infinities, denormals, -0, huge values whose sums overflow), random fold weights, every sample count 0-37 and 256.
//
//   export PATH=/c/devkitPro/msys2/clang64/bin:$PATH
//   clang++ -std=c++20 -O2 -ffp-contract=off -I sdk/thirdparty/simde tools/tests/stereo_fold_neon_test.cpp \
//     -o out/stereo_fold_neon_test.exe && out/stereo_fold_neon_test.exe [rounds=2000]
//
// -ffp-contract=off as the SDK builds (sdk/CMakeLists.txt): the scalar form unfused, as on the console.
#define SIMDE_ARM_NEON_A32V7_ENABLE_NATIVE_ALIASES
#define SIMDE_ARM_NEON_A64V8_ENABLE_NATIVE_ALIASES
#include <simde/arm/neon.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <vector>

namespace {

float ByteSwap(float v) {
  uint32_t u;
  std::memcpy(&u, &v, 4);
  u = __builtin_bswap32(u);
  std::memcpy(&v, &u, 4);
  return v;
}

inline float sanitize_finite(float v, uint32_t* non_finite_out) {
  if (!std::isfinite(v)) {
    if (non_finite_out) ++(*non_finite_out);
    return 0.0f;
  }
  return v;
}

struct StereoFold {
  float center, lfe, surround, scale;
};

// ---- the scalar forms (conversion.h's #else branch, port 399)
void ScalarFold(float* output, const float* input, size_t n, const StereoFold& fold, float gain, uint32_t* bad) {
  const float scale = fold.scale * gain;
  for (size_t sample = 0; sample < n; sample++) {
    const float fl = sanitize_finite(ByteSwap(input[0 * n + sample]), bad);
    const float fr = sanitize_finite(ByteSwap(input[1 * n + sample]), bad);
    const float fc = sanitize_finite(ByteSwap(input[2 * n + sample]), bad);
    const float lf = sanitize_finite(ByteSwap(input[3 * n + sample]), bad);
    const float bl = sanitize_finite(ByteSwap(input[4 * n + sample]), bad);
    const float br = sanitize_finite(ByteSwap(input[5 * n + sample]), bad);
    const float mid = fc * fold.center + lf * fold.lfe;
    output[sample * 2] = std::clamp((fl + mid + bl * fold.surround) * scale, -1.0f, 1.0f);
    output[sample * 2 + 1] = std::clamp((fr + mid + br * fold.surround) * scale, -1.0f, 1.0f);
  }
}
void ScalarFront(float* output, const float* input, size_t n, float scale, uint32_t* bad) {
  for (size_t sample = 0; sample < n; sample++) {
    const float fl = sanitize_finite(ByteSwap(input[sample]), bad);
    const float fr = sanitize_finite(ByteSwap(input[n + sample]), bad);
    output[sample * 2] = std::clamp(fl * scale, -1.0f, 1.0f);
    output[sample * 2 + 1] = std::clamp(fr * scale, -1.0f, 1.0f);
  }
}

// ---- the NEON forms (conversion.h's fold_neon and the AArch64 blocks, port 457), the scalar tail as there
namespace fold_neon {
inline float32x4_t LoadSanitized(const float* p, uint32x4_t& bad) {
  const uint32x4_t b = vreinterpretq_u32_u8(vrev32q_u8(vld1q_u8(reinterpret_cast<const uint8_t*>(p))));
  const uint32x4_t finite = vcltq_u32(vshlq_n_u32(b, 1), vdupq_n_u32(0xFF000000u));
  bad = vsubq_u32(bad, vmvnq_u32(finite));
  return vreinterpretq_f32_u32(vandq_u32(b, finite));
}
inline float32x4_t Clamp(float32x4_t v, float32x4_t lo, float32x4_t hi) {
  v = vbslq_f32(vcltq_f32(v, lo), lo, v);
  return vbslq_f32(vcltq_f32(hi, v), hi, v);
}
}  // namespace fold_neon

void NeonFold(float* output, const float* input, size_t ch_sample_count, const StereoFold& fold, float gain,
              uint32_t* non_finite_out) {
  const float scale = fold.scale * gain;
  size_t sample = 0;
  {
    uint32x4_t bad = vdupq_n_u32(0);
    const float32x4_t center = vdupq_n_f32(fold.center), lfe = vdupq_n_f32(fold.lfe);
    const float32x4_t surround = vdupq_n_f32(fold.surround), k = vdupq_n_f32(scale);
    const float32x4_t lo = vdupq_n_f32(-1.0f), hi = vdupq_n_f32(1.0f);
    for (; sample + 4 <= ch_sample_count; sample += 4) {
      const float32x4_t fl = fold_neon::LoadSanitized(input + 0 * ch_sample_count + sample, bad);
      const float32x4_t fr = fold_neon::LoadSanitized(input + 1 * ch_sample_count + sample, bad);
      const float32x4_t fc = fold_neon::LoadSanitized(input + 2 * ch_sample_count + sample, bad);
      const float32x4_t lf = fold_neon::LoadSanitized(input + 3 * ch_sample_count + sample, bad);
      const float32x4_t bl = fold_neon::LoadSanitized(input + 4 * ch_sample_count + sample, bad);
      const float32x4_t br = fold_neon::LoadSanitized(input + 5 * ch_sample_count + sample, bad);
      const float32x4_t mid = vaddq_f32(vmulq_f32(fc, center), vmulq_f32(lf, lfe));
      float32x4x2_t out;
      out.val[0] = fold_neon::Clamp(vmulq_f32(vaddq_f32(vaddq_f32(fl, mid), vmulq_f32(bl, surround)), k), lo, hi);
      out.val[1] = fold_neon::Clamp(vmulq_f32(vaddq_f32(vaddq_f32(fr, mid), vmulq_f32(br, surround)), k), lo, hi);
      vst2q_f32(output + sample * 2, out);
    }
    if (non_finite_out) *non_finite_out += vaddvq_u32(bad);
  }
  for (; sample < ch_sample_count; sample++) {
    const float fl = sanitize_finite(ByteSwap(input[0 * ch_sample_count + sample]), non_finite_out);
    const float fr = sanitize_finite(ByteSwap(input[1 * ch_sample_count + sample]), non_finite_out);
    const float fc = sanitize_finite(ByteSwap(input[2 * ch_sample_count + sample]), non_finite_out);
    const float lf = sanitize_finite(ByteSwap(input[3 * ch_sample_count + sample]), non_finite_out);
    const float bl = sanitize_finite(ByteSwap(input[4 * ch_sample_count + sample]), non_finite_out);
    const float br = sanitize_finite(ByteSwap(input[5 * ch_sample_count + sample]), non_finite_out);
    const float mid = fc * fold.center + lf * fold.lfe;
    output[sample * 2] = std::clamp((fl + mid + bl * fold.surround) * scale, -1.0f, 1.0f);
    output[sample * 2 + 1] = std::clamp((fr + mid + br * fold.surround) * scale, -1.0f, 1.0f);
  }
}
void NeonFront(float* output, const float* input, size_t ch_sample_count, float scale, uint32_t* non_finite_out) {
  size_t sample = 0;
  {
    uint32x4_t bad = vdupq_n_u32(0);
    const float32x4_t k = vdupq_n_f32(scale), lo = vdupq_n_f32(-1.0f), hi = vdupq_n_f32(1.0f);
    for (; sample + 4 <= ch_sample_count; sample += 4) {
      float32x4x2_t out;
      out.val[0] = fold_neon::Clamp(vmulq_f32(fold_neon::LoadSanitized(input + sample, bad), k), lo, hi);
      out.val[1] = fold_neon::Clamp(vmulq_f32(fold_neon::LoadSanitized(input + ch_sample_count + sample, bad), k), lo, hi);
      vst2q_f32(output + sample * 2, out);
    }
    if (non_finite_out) *non_finite_out += vaddvq_u32(bad);
  }
  for (; sample < ch_sample_count; sample++) {
    const float fl = sanitize_finite(ByteSwap(input[sample]), non_finite_out);
    const float fr = sanitize_finite(ByteSwap(input[ch_sample_count + sample]), non_finite_out);
    output[sample * 2] = std::clamp(fl * scale, -1.0f, 1.0f);
    output[sample * 2 + 1] = std::clamp(fr * scale, -1.0f, 1.0f);
  }
}

uint32_t Bits(float v) {
  uint32_t u;
  std::memcpy(&u, &v, 4);
  return u;
}

}  // namespace

int main(int argc, char** argv) {
  const int rounds = argc > 1 ? std::atoi(argv[1]) : 2000;
  std::mt19937 rng(20261130);
  std::uniform_int_distribution<uint32_t> any;
  std::uniform_real_distribution<float> weight(-2.0f, 2.0f);
  auto word = [&]() -> uint32_t {  // any pattern, with the special ones often
    switch (any(rng) % 10) {
      case 0: return 0x7F800000u | (any(rng) & 0x807FFFFFu);  // infinities and NaNs (either sign)
      case 1: return any(rng) & 0x807FFFFFu;                   // zeros and denormals
      case 2: return 0x7F000000u | (any(rng) & 0x80FFFFFFu);  // huge: sums overflow
      default: { float f = std::uniform_real_distribution<float>(-1.5f, 1.5f)(rng); return Bits(f); }
    }
  };
  std::vector<size_t> sizes;
  for (size_t n = 0; n <= 37; ++n) sizes.push_back(n);
  sizes.push_back(256);
  uint64_t samples = 0, differ = 0, count_differ = 0;
  for (int r = 0; r < rounds; ++r) {
    for (size_t n : sizes) {
      std::vector<float> in(6 * n);
      for (float& f : in) {
        const uint32_t w = __builtin_bswap32(word());  // guest big-endian words
        std::memcpy(&f, &w, 4);
      }
      const StereoFold fold{weight(rng), weight(rng), weight(rng), weight(rng)};
      const float gain = (r % 7 == 0) ? 1e30f : weight(rng);
      std::vector<float> a(2 * n + 8, 7.0f), b(2 * n + 8, 7.0f);
      uint32_t ca = 0, cb = 0;
      ScalarFold(a.data(), in.data(), n, fold, gain, &ca);
      NeonFold(b.data(), in.data(), n, fold, gain, &cb);
      for (size_t i = 0; i < a.size(); ++i) differ += Bits(a[i]) != Bits(b[i]);
      count_differ += ca != cb;
      ca = cb = 0;
      std::fill(a.begin(), a.end(), 7.0f);
      std::fill(b.begin(), b.end(), 7.0f);
      ScalarFront(a.data(), in.data(), n, fold.scale * gain, &ca);
      NeonFront(b.data(), in.data(), n, fold.scale * gain, &cb);
      for (size_t i = 0; i < a.size(); ++i) differ += Bits(a[i]) != Bits(b[i]);
      count_differ += ca != cb;
      samples += 2 * n;
    }
  }
  std::printf("stereo_fold_neon_test: %llu samples (both folds), %llu output words differ, %llu counts differ\n",
              (unsigned long long)samples, (unsigned long long)differ, (unsigned long long)count_differ);
  const bool ok = differ == 0 && count_differ == 0;
  std::printf("%s\n", ok ? "PASS" : "FAIL");
  return ok ? 0 : 1;
}
