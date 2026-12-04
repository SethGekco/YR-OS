#include "cddrive/cdvolumelock.h"

#include "cddrive/cdtrayshim.h"
#include "platform/deviceio.h"
#include "platform/sleep.h"
#include "platform/window.h"

// gamemd 0x47A920 CDVolumeLock::Unlock_Logical_Volume(void *, void *, char) (?)
// (?) no caller in the executable outside the unlisted tray code.
bool CDVolumeLock::Unlock_Logical_Volume(void * self, void * vwin32, char drive)
{
	(void)self;
	int const driveNumber = static_cast<int>(drive); // movsx
	Platform::DiocRegisters registers;
	// The six words after EBX cleared (rep stos); EBX is set before each
	// call.
	registers.EDX = 0;
	registers.ECX = 0;
	registers.EAX = 0;
	registers.EDI = 0;
	registers.ESI = 0;
	registers.Flags = 0;
	unsigned char category = 0;
	do {
		// 0x48 first, then 0x08 (the byte of 0x48 + 0xC0).
		category = static_cast<unsigned char>((category != 0 ? 0xC0 : 0) + 0x48);
		registers.ECX = (static_cast<unsigned>(category) << 8) | 0x6A;
		registers.EAX = 0x440D;
		registers.EBX = static_cast<unsigned>(driveNumber);
		// Modelling: the executable hands DeviceIoControl the stack slot of
		// its `drive` argument for the count, which nothing reads after.
		unsigned returned = static_cast<unsigned>(driveNumber);
		if (Platform::Device_Io_Control(vwin32, 1, &registers, 0x1C, &registers, 0x1C, &returned, nullptr) == 0) { // 0x7E11B8
			// GetLastError (0x7E1200) for the compiled-out log's
			// "DeviceIoControl failed to perform DOS IO control function.
			// Error %d - %s\n" (0x81C51C).
		} else if ((registers.Flags & 1) == 0) {
			return true;
		}
	} while (category != 0x08);
	return false;
}

// gamemd 0x47A6F0 CDVolumeLock::Lock_Logical_Volume(void *, void *, char, char, short) (?)
// (?) no caller in the executable outside the unlisted tray code.
bool CDVolumeLock::Lock_Logical_Volume(void * self, void * vwin32, char drive, char level, short permissions)
{
	(void)self;
	unsigned const bx = (static_cast<unsigned>(static_cast<unsigned char>(level)) << 8)
		| static_cast<unsigned char>(drive);
	Platform::DiocRegisters registers;
	// The six words after EBX cleared (rep stos); EBX is set before each
	// call.
	registers.EBX = 0;
	registers.EDX = 0;
	registers.ECX = 0;
	registers.EAX = 0;
	registers.EDI = 0;
	registers.ESI = 0;
	registers.Flags = 0;
	int rounds = 5;
	do {
		unsigned char category = 0;
		do {
			// 0x48 first, then 0x08 (the byte of 0x48 + 0xC0).
			category = static_cast<unsigned char>((category != 0 ? 0xC0 : 0) + 0x48);
			registers.EDX = static_cast<unsigned>(static_cast<int>(permissions)); // movsx
			registers.ECX = (static_cast<unsigned>(category) << 8) | 0x4A;
			registers.EAX = 0x440D;
			registers.EBX = bx;
			// Modelling: the count goes to the stack slot of the `level`
			// argument in the executable (read before, not after).
			unsigned returned = static_cast<unsigned char>(level);
			if (Platform::Device_Io_Control(vwin32, 1, &registers, 0x1C, &registers, 0x1C, &returned, nullptr) == 0) { // 0x7E11B8
				// GetLastError (0x7E1200) for the compiled-out log's
				// "DeviceIoControl failed to perform DOS IO control
				// function. Error %d - %s\n" (0x81C51C).
			} else if ((registers.Flags & 1) == 0) {
				return true;
			}
		} while (category != 0x08);
		// The error (EAX) named in the compiled-out log (the switch on
		// EAX - 1, tables at 0x47A84C and 0x47A860: 0x81C8BC, 0x81C888,
		// 0x81C858, 0x81C828, else 0x81C80C with the number).
		--rounds;
		Platform::Sleep_For(1000); // Sleep, 0x7E11F0
	} while (rounds > 0);
	return false;
}

// 0x47A6B0 (not a ledger function: inside the gap row 0x47A6A3, after
// 13 bytes of padding), converted without a marker.
void * CDVolumeLock::Open_VWin32(void * self)
{
	(void)self;
	return Platform::Device_Open("\\\\.\\vwin32", 0, 0, 0, 0x4000000); // 0x81C5AC; 0x7E11BC; FILE_FLAG_DELETE_ON_CLOSE
}

// gamemd 0x47A6D0 CDVolumeLock::Close_VWin32(void *, void *) (?)
bool CDVolumeLock::Close_VWin32(void * self, void * vwin32)
{
	(void)self;
	Platform::Close_Handle(vwin32); // CloseHandle, 0x7E11E0
	// Modelling: CloseHandle's answer; the host's stand-in gives none, so
	// the close counts as done.
	return true;
}
