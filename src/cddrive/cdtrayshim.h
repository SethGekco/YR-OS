#pragma once

#include <cstdint>

// Platform shim, not a conversion (kept with the CD code that alone uses
// it; its place is src/platform): CreateFileA (the import at 0x7E11BC) as
// the CD tray code (cdtray.cpp) calls it, for a volume ("\\.\X:") or the
// VWIN32 device ("\\.\vwin32"), and the parameter block of the DOS IOCTLs
// it sends through Platform::Device_Io_Control. The host has no such
// devices: the open goes to the handler a test installs; without one it
// fails as Windows does for a name that is no device
// (INVALID_HANDLE_VALUE, -1).
// Wave 28d: on Windows (_WIN32), without a handler, the open is the real
// CreateFileA with the caller's arguments (no security attributes, no
// template). DiocParameterBlock is then only read by a test's handler:
// the real device finds the block through EDX.
namespace Platform {

// INVALID_HANDLE_VALUE (-1) as a handle.
inline void * Device_Invalid()
{
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(-1));
}

// CreateFileA(name, access, share, no security, creation, flags, no
// template): a handle, Device_Invalid() for none.
void * Device_Open(char const * name, unsigned access, unsigned share, unsigned creation, unsigned flags);
extern void * (*DeviceOpenHandler)(char const * name, unsigned access, unsigned share, unsigned creation,
	unsigned flags);

// The block INT 21h function 440Dh minor 48h reads and writes through
// DS:EDX (the media lock's operation and lock count). The executable puts
// its address in the register block's EDX; a 32-bit register cannot hold
// a host pointer, so the CD tray code also points this at the block for
// the length of each such call (null otherwise), and a device handler
// reads and writes the block through it.
extern void * DiocParameterBlock;

} // namespace Platform
