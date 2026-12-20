#pragma once
#include <cstdint>
namespace renut::gpu {
struct HostTexture;
// Both passes run on the render thread with the video lock held.
inline uint32_t dsf_rt0 = 0;
inline bool DsfReferenceGeometry(uint64_t frame) {
  return frame >= 600 && frame < 1200;
}
HostTexture *S4ResolveTargetByPageLocked(uint32_t base_page);

// Swap and Resolve use different headers for the same physical framebuffer.
// Look up the live GPU texture, including frames that only repeat a swap.
template<class T>
inline bool DsfScanoutMatches(const T &t, uint32_t page, uint32_t size, uint32_t format) {
  return t.gpu_written && t.texture && t.base_page == page &&
         t.width == (size & 0x1FFF) + 1 && t.height == ((size >> 13) & 0x1FFF) + 1 &&
         uint32_t(t.guest_format) == format;
}
}
