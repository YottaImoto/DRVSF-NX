// Port 552 (vivapinata-nx's input_single_player): rex/input/device_assignment.h MakeDeviceAssignment.
//  - single player (SharedAssignment): every device, physical or synthetic, whatever its ordinal, feeds guest user 0;
//    users 1-3 and any index past them get none (the guest sees no controller there).
//  - otherwise (SlotAssignment, as before): ordinal N feeds user N, a synthetic device user 0, an ordinal past the
//    guest users none.
//
// Build: clang++ -std=c++20 -O2 -static -I sdk/include tools/tests/device_assignment_test.cpp \
//          sdk/src/input/device_assignment.cpp -o da && ./da
#include "rex/input/device_assignment.h"

#include <cstdio>
#include <vector>

using rex::input::DeviceId;
using rex::input::DeviceInfo;
using rex::input::kMaxGuestUsers;
using rex::input::MakeDeviceAssignment;

namespace {

int failures = 0;

void Check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}

DeviceInfo Dev(uint64_t id, uint32_t ordinal, bool synthetic = false) {
  DeviceInfo d;
  d.id = DeviceId(id);
  d.ordinal = ordinal;
  d.synthetic = synthetic;
  return d;
}

std::vector<DeviceId> For(const rex::input::DeviceAssignment &a, uint32_t user) {
  std::vector<DeviceId> out = {DeviceId(999)};  // DevicesForUser must clear what was there
  a.DevicesForUser(user, out);
  return out;
}

}  // namespace

int main() {
  // The handheld (ordinal 0), a Pro Controller (1), a second pad (2), the keyboard's synthetic pad (UINT32_MAX) and an
  // ordinal past the guest users (5).
  const std::vector<DeviceInfo> devices = {Dev(1, 0), Dev(2, 1), Dev(3, 2), Dev(4, UINT32_MAX, true), Dev(5, 5)};

  auto shared = MakeDeviceAssignment(true);
  shared->OnDevicesChanged(devices);
  const std::vector<DeviceId> all = {DeviceId(1), DeviceId(2), DeviceId(3), DeviceId(4), DeviceId(5)};
  Check(For(*shared, 0) == all, "single player: every device feeds user 0, in order");
  for (uint32_t u = 1; u < kMaxGuestUsers + 2; ++u)
    Check(For(*shared, u).empty(), "single player: users 1-3 and past them have no controller");
  shared->OnDevicesChanged({Dev(2, 1)});
  Check(For(*shared, 0) == std::vector<DeviceId>{DeviceId(2)}, "single player: a change replaces the list");
  shared->OnDevicesChanged({});
  Check(For(*shared, 0).empty(), "single player: no devices, no controller");

  auto slot = MakeDeviceAssignment(false);
  slot->OnDevicesChanged(devices);
  Check(For(*slot, 0) == (std::vector<DeviceId>{DeviceId(1), DeviceId(4)}), "slots: user 0 has ordinal 0 and the synthetic pad");
  Check(For(*slot, 1) == std::vector<DeviceId>{DeviceId(2)}, "slots: user 1 has ordinal 1");
  Check(For(*slot, 2) == std::vector<DeviceId>{DeviceId(3)}, "slots: user 2 has ordinal 2");
  Check(For(*slot, 3).empty() && For(*slot, kMaxGuestUsers).empty(), "slots: user 3 none, past the users none");

  std::printf("device_assignment_test: %s\n", failures ? "FAILED" : "all pass");
  return failures ? 1 : 0;
}
