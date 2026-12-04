#pragma once

// (?) The CD drive's DOS volume lock and unlock (0x47A6F0, 0x47A920)
// and the VWIN32 device's open and close (0x47A6B0, 0x47A6D0): the
// __stdcall members of the CD tray code at 0x479700 .. 0x47A91F
// (CDDriveList's; nothing outside it calls into it). Named by behavior.
namespace CDVolumeLock {

// INT 21h function 440Dh, "unlock logical volume" (CL 0x6A), sent through
// the VWIN32 device `vwin32` (DeviceIoControl function 1, the register
// block in and out, 0x1C bytes each way) for drive `drive` (sign
// extended into BX), as category 0x48 (FAT32) and then 0x08 (disk): true
// as soon as one call works and comes back without the carry flag, false
// after both. A failed call goes to the compiled-out log ("DeviceIoControl
// failed to perform DOS IO control function. Error %d - %s\n", with
// GetLastError) and the next category is tried. The block is cleared once
// (all but EBX); the second try starts from what the first wrote back,
// its EBX, ECX and EAX set again. `self` is the object the callers push
// as the first argument (a __stdcall member's `this`), not read. The
// callers are only the unlisted tray code: no caller in the executable
// is reached.
bool Unlock_Logical_Volume(void * self, void * vwin32, char drive);

// INT 21h function 440Dh, "lock logical volume" (CL 0x4A), through the
// VWIN32 device for logical drive `drive` (1 for A:) at lock level
// `level` (BH) with the permissions `permissions` (DX, sign extended): as
// category 0x48 (FAT32), then 0x08 (disk); true as soon as one call works
// without the carry flag. After both fail (each failure to the
// compiled-out log; the error in EAX named there: 1 "Function not
// supported", 0xB0 "Volume not locked in drive", 0xB2 "Volume not
// removable", 0xB4 "Lock count exceeded", else its number), a second's
// wait (Sleep 1000) and the pair again, five rounds in all: then false.
// The register block is cleared once (all but EBX); each call sets EBX,
// EDX, ECX and EAX again and keeps what the last call wrote back in the
// others. `self` as for Unlock_Logical_Volume (not read).
bool Lock_Logical_Volume(void * self, void * vwin32, char drive, char level, short permissions);

// The VWIN32 device ("\\.\vwin32", no access or sharing, creation 0,
// FILE_FLAG_DELETE_ON_CLOSE) opened: CreateFileA's handle (0x47A6B0, a
// __stdcall member like the two above; `self` not read; inside the
// ledger's gap row 0x47A6A3, so not a ledger function).
void * Open_VWin32(void * self);

// CloseHandle of `vwin32` (true here: the host's stand-in answers
// nothing). `self` not read.
bool Close_VWin32(void * self, void * vwin32);

} // namespace CDVolumeLock
