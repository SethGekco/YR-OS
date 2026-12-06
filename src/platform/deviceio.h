#pragma once

// Platform shim, not a conversion: DeviceIoControl (0x7E11B8), which the
// CD code sends its DOS IOCTLs through (wave 25a): the VWIN32 device's
// function 1 (VWIN32_DIOC_DOS_IOCTL) runs INT 21h with the registers of a
// DiocRegisters block and writes them back. There is no such device on the
// host: the call goes to the handler a test installs; without one it fails
// as Windows does for a handle that is no device (0), writing nothing.
// Wave 28d: on Windows (_WIN32), without a handler, the call is the real
// DeviceIoControl with the caller's arguments (a register block's EDX
// then holds the parameter block's real address: pointers are 32 bits
// there). The VWIN32 device exists only on Windows 95, 98 and ME; on NT
// (and Wine) its open fails, as it does for the executable.
namespace Platform {

// The executable's DIOC_REGISTERS: the seven registers INT 21h takes and
// gives back, the carry flag (failure) bit 0 of Flags. 0x1C bytes.
struct DiocRegisters
{
	unsigned EBX;   // +0x00
	unsigned EDX;   // +0x04
	unsigned ECX;   // +0x08
	unsigned EAX;   // +0x0C
	unsigned EDI;   // +0x10
	unsigned ESI;   // +0x14
	unsigned Flags; // +0x18
};
static_assert(sizeof(DiocRegisters) == 0x1C, "DiocRegisters is DIOC_REGISTERS' 0x1C bytes");

// DeviceIoControl: control code `code` to `device` with `inSize` bytes
// from `in`, up to `outSize` bytes of answer into `out` and their count
// in `*returned`; `overlapped` null for a call that waits. Nonzero when
// the device did it.
int Device_Io_Control(void * device, unsigned code, void * in, unsigned inSize, void * out, unsigned outSize,
	unsigned * returned, void * overlapped);
extern int (*DeviceIoControlHandler)(void * device, unsigned code, void * in, unsigned inSize, void * out,
	unsigned outSize, unsigned * returned, void * overlapped);

} // namespace Platform
