#pragma once

#include <cstdint>

// Platform shim, not a conversion (wave 19b): PostMessageA (0x7E14AC), which
// the network wait (NetQueue::Wait_For_Players) imports to have its abort
// box repainted. There are no Windows windows on the host: the call goes
// to the handler a test installs; without one it answers what Windows
// answers for a window that does not exist (0), and records nothing.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// Queues `message` with `wParam` and `lParam` for `window`; nonzero when
// it was queued.
int Post_Message(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);
extern int (*PostMessageHandler)(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

} // namespace Platform
