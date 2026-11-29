#include "cddrive/cdvolumelock.h"

#include "platform/deviceio.h"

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
