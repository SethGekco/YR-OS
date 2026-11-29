#pragma once

// (?) The CD drive's DOS volume unlock (0x47A920), one routine of the CD
// tray code at 0x479710 .. 0x47A91F (CDDriveList's neighbours; none of
// it is in the ledger and nothing outside it calls into it). Named by
// behavior.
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

} // namespace CDVolumeLock
