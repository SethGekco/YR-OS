#pragma once

namespace Platform {
struct Message;
}

// The launcher hand-shake of the copy protection (YRpp CopyProtection.h).
namespace CopyProtection {

// The launcher's shared memory once it is mapped (YRpp: _mProtectedData,
// 0x89F75C).
extern char * ProtectedData;

// What the message pump does with a window message: for the launcher's
// message 0xBEEF the file mapping whose handle is the message's lParam is
// mapped (MapViewOfFileEx, all access, the whole section) and remembered
// in ProtectedData, null when the mapping failed. Any other message is
// left alone. (The three debug prints are the compiled-out no-op 0x4068E0.)
void DispatchLauncherMessage(Platform::Message const * message);

} // namespace CopyProtection
