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

// Whether the launcher runs: making the mutex named
// "48BC11BD-C4D7-466b-8A31-C6ABBAD47B3E" finds it there already
// (ERROR_ALREADY_EXISTS, 0xB7). The handle made is closed again.
bool IsLauncherRunning();

// Tells the launcher the game is up and waits for its answer. The
// thread's message queue is made first (a peek for message 0x400). For up
// to 60 seconds the event "D6E7FC97-64F9-4d28-B52C-754EDF721C6F" is
// opened, yielding (Sleep(0)) between tries; once open it is set and
// closed. Then for up to 10 seconds the queue is searched for message
// 0xBEEF (taken off), yielding between searches; its lParam names the
// section that is mapped into ProtectedData. True once mapped; false when
// a wait runs out or the mapping fails.
bool NotifyLauncher();

// Whether the launcher's data checks out: with ProtectedData mapped, its
// text is "UIDATA,3DDATA,MAPS"; without, the DWORD value "ID" of the key
// HKEY_CLASSES_ROOT\WChat\SysID is the game's version number
// (VersionClass::Version_Number). A key or value that is missing or not
// a DWORD fails.
bool CheckProtectedData();

// The launcher's data let go: the view unmapped (ProtectedData null) and
// the value "ID" under HKEY_CLASSES_ROOT\WChat\SysID deleted.
void ShutDown();

// The registry half of CheckProtectedData alone: whether the "ID" value
// is the game's version number.
bool CheckVersion();

} // namespace CopyProtection
