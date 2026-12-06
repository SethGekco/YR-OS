#pragma once

// Platform shim, not a conversion: SetCommBreak (the import at 0x7E1118)
// and ClearCommBreak (0x7E1114), the break state of a serial port, which
// the null-modem connection dialog (NullModemDialogs::Connection_Dialog,
// 0x5EF4E0) sets and clears beside the calls of platform/comm.h. There are
// no serial ports on the host: without a handler each answers failure
// (false). A test installs CommBreakHandler to record them (`on` true for
// SetCommBreak).
// Wave 28d: on Windows (_WIN32), without a handler, the two are the real
// calls on the port's handle; what is said above of no handler is the
// host's (a stand-in: the port's break state is real on Windows).
namespace Platform {

bool Set_Comm_Break(int handle);
bool Clear_Comm_Break(int handle);

extern bool (*CommBreakHandler)(int handle, bool on);

} // namespace Platform
