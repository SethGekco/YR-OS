// The CD tray code of CDDriveList (CDControlClass in the executable's
// debug strings, 0x479740 to 0x47A6CF): opening, locking and ejecting a
// drive's tray, the Windows NT way (volume handles and DeviceIoControl
// file system controls) and the Windows 9x way (INT 21h IOCTLs through
// the VWIN32 device). Dead code: nothing outside it calls into it. The
// debug prints to the compiled-out log (0x4068E0) and the GetLastError
// calls feeding them are dropped (each noted).
#include "cddrive/cd.h"

#include "cddrive/cdtrayshim.h"
#include "cddrive/cdvolumelock.h"
#include "platform/deviceio.h"
#include "platform/osversion.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"

#include <cstdio>

namespace {

// The root ("%c:\\", 0x81C4B4) and the volume name ("\\\\.\\%c:",
// 0x81C46C) of drive `drive` (0 for A:; sprintf 0x7C8EF4 with drive +
// 'A', the drive sign extended).
void Root_Of(char * out, std::size_t room, char drive)
{
	std::snprintf(out, room, "%c:\\", static_cast<int>(drive) + 'A');
}

void Volume_Of(char * out, std::size_t room, char drive)
{
	std::snprintf(out, room, "\\\\.\\%c:", static_cast<int>(drive) + 'A');
}

// The access the volume of `drive` is opened with: read and write for a
// removable drive (DRIVE_REMOVABLE 2), read for a CD-ROM (5), 0 for any
// other (the caller gives up then; "Attempt to open non-removable volume
// for locking or ejection" to the log).
unsigned Volume_Access(char drive)
{
	char root[8];
	Root_Of(root, sizeof root, drive);
	switch (Platform::Get_Drive_Type(root)) { // GetDriveTypeA, 0x7E125C
	case 2:
		return 0xC0000000; // GENERIC_READ | GENERIC_WRITE
	case 5:
		return 0x80000000; // GENERIC_READ
	default:
		return 0;
	}
}

// The volume opened with `access` (sharing read and write, OPEN_EXISTING,
// no flags); INVALID_HANDLE_VALUE when it does not open ("Unable to open
// drive %c: for ejection" to the log).
void * Open_With(char drive, unsigned access)
{
	char name[8];
	Volume_Of(name, sizeof name, drive);
	return Platform::Device_Open(name, access, 3, 3, 0); // CreateFileA, 0x7E11BC
}

// DeviceIoControl `code` to `volume` with no buffers but `in` (`inSize`
// bytes); the count goes to a stack slot nothing reads after.
bool Control(void * volume, unsigned code, void * in = nullptr, unsigned inSize = 0)
{
	unsigned returned = 0;
	return Platform::Device_Io_Control(volume, code, in, inSize, nullptr, 0, &returned, nullptr) != 0; // 0x7E11B8
}

// FSCTL_LOCK_VOLUME or _UNLOCK_VOLUME until it works: at most 20 tries,
// 500 ms after each failure (each to the log with GetLastError).
bool Retry(void * volume, unsigned code)
{
	for (int i = 0; i < 20; ++i) {
		if (Control(volume, code)) {
			return true;
		}
		Platform::Sleep_For(500); // Sleep, 0x7E11F0
	}
	return false;
}

// The 9x eject, lock and unlock's VWIN32 device ("\\\\.\\vwin32", 0x81C5AC;
// no access or sharing, creation 0, FILE_FLAG_DELETE_ON_CLOSE), opened in
// line by each and not checked.
void * Open_Device()
{
	return Platform::Device_Open("\\\\.\\vwin32", 0, 0, 0, 0x4000000); // 0x7E11BC
}

// INT 21h 440Dh minor 48h (category 8) for logical drive `drive` with
// the block `parameters` (its address in EDX there; Modelling: the low
// half of the host's address here, the block itself through
// Platform::DiocParameterBlock for the call). True when the call worked;
// the registers come back in `registers`.
bool Media_Call(void * vwin32, Platform::DiocRegisters & registers, MediaLockParameters & parameters, int drive)
{
	registers.EDX = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(&parameters));
	registers.EAX = 0x440D;
	registers.EBX = static_cast<unsigned>(drive);
	registers.ECX = 0x848;
	unsigned returned = 0; // the executable's count goes over an argument's slot
	Platform::DiocParameterBlock = &parameters;
	int const done = Platform::Device_Io_Control(vwin32, 1, &registers, 0x1C, &registers, 0x1C, &returned, nullptr); // 0x7E11B8
	Platform::DiocParameterBlock = nullptr;
	return done != 0;
}

// A register block with the six words after EBX cleared (rep stos).
Platform::DiocRegisters Cleared_Registers()
{
	Platform::DiocRegisters registers;
	registers.EBX = 0;
	registers.EDX = 0;
	registers.ECX = 0;
	registers.EAX = 0;
	registers.EDI = 0;
	registers.ESI = 0;
	registers.Flags = 0;
	return registers;
}

} // namespace

// gamemd 0x479740 CDDriveList::Force_CD_Eject(char) (?)
void CDDriveList::Force_CD_Eject(char drive)
{
	if (OSVersionClass::Instance.IsWin9x) { // 0x887624
		Eject_CD_95(drive); // 0x47A080, this passed on
		return;
	}
	unsigned const access = Volume_Access(drive);
	if (access == 0) {
		return;
	}
	void * const volume = Open_With(drive, access);
	if (volume == Platform::Device_Invalid()) {
		return;
	}
	// Lock_Volume, Dismount_Volume, Prevent_Removal_Of_Volume and
	// Auto_Eject_Volume in line, each failure to the log.
	if (!Retry(volume, 0x90018)) { // FSCTL_LOCK_VOLUME
		Platform::Close_Handle(volume); // 0x7E11E0
		return;
	}
	bool prevent = false;
	if (Control(volume, 0x90020)                    // FSCTL_DISMOUNT_VOLUME
		&& Control(volume, 0x2D4804, &prevent, 1)) { // IOCTL_STORAGE_MEDIA_REMOVAL
		Control(volume, 0x2D4808); // IOCTL_STORAGE_EJECT_MEDIA
	}
	Platform::Close_Handle(volume);
}

// gamemd 0x479900 CDDriveList::Open_Volume(char) (?)
void * CDDriveList::Open_Volume(char drive)
{
	unsigned const access = Volume_Access(drive);
	if (access == 0) {
		return Platform::Device_Invalid();
	}
	return Open_With(drive, access);
}

// gamemd 0x4799B0 CDDriveList::Close_Volume(void *) (?)
bool CDDriveList::Close_Volume(void * volume)
{
	Platform::Close_Handle(volume); // 0x7E11E0
	// Modelling: CloseHandle's answer; the host's stand-in gives none.
	return true;
}

// gamemd 0x4799D0 CDDriveList::Lock_Volume(void *) (?)
bool CDDriveList::Lock_Volume(void * volume)
{
	return Retry(volume, 0x90018); // FSCTL_LOCK_VOLUME
}

// gamemd 0x479A40 CDDriveList::Unlock_Volume(void *) (?)
bool CDDriveList::Unlock_Volume(void * volume)
{
	return Retry(volume, 0x9001C); // FSCTL_UNLOCK_VOLUME
}

// gamemd 0x479AB0 CDDriveList::Dismount_Volume(void *) (?)
bool CDDriveList::Dismount_Volume(void * volume)
{
	return Control(volume, 0x90020); // FSCTL_DISMOUNT_VOLUME
}

// gamemd 0x479B00 CDDriveList::Prevent_Removal_Of_Volume(void *, bool) (?)
bool CDDriveList::Prevent_Removal_Of_Volume(void * volume, bool prevent)
{
	return Control(volume, 0x2D4804, &prevent, 1); // IOCTL_STORAGE_MEDIA_REMOVAL, the argument's byte
}

// gamemd 0x479B50 CDDriveList::Auto_Eject_Volume(void *) (?)
bool CDDriveList::Auto_Eject_Volume(void * volume)
{
	return Control(volume, 0x2D4808); // IOCTL_STORAGE_EJECT_MEDIA
}

// gamemd 0x479BA0 CDDriveList::Eject_Volume(char) (?)
bool CDDriveList::Eject_Volume(char drive)
{
	unsigned const access = Volume_Access(drive);
	if (access == 0) {
		return false;
	}
	void * const volume = Open_With(drive, access);
	if (volume == Platform::Device_Invalid()) {
		return false;
	}
	bool ejected = false;
	bool prevent = false;
	if (Retry(volume, 0x90018)                       // FSCTL_LOCK_VOLUME
		&& Control(volume, 0x90020)                   // FSCTL_DISMOUNT_VOLUME
		&& Control(volume, 0x2D4804, &prevent, 1)     // IOCTL_STORAGE_MEDIA_REMOVAL
		&& Control(volume, 0x2D4808)) {               // IOCTL_STORAGE_EJECT_MEDIA
		ejected = true;
	}
	Platform::Close_Handle(volume);
	return ejected;
}

namespace {

// Lock_CD_Drive_NT and Unlock_CD_Drive_NT (0x479D60, 0x479EF0): the same
// body with the removal byte 1 and 0.
bool Tray_NT(char drive, bool prevent)
{
	unsigned const access = Volume_Access(drive);
	if (access == 0) {
		return false;
	}
	void * const volume = Open_With(drive, access);
	if (volume == Platform::Device_Invalid()) {
		return false;
	}
	if (Retry(volume, 0x90018)) { // FSCTL_LOCK_VOLUME
		Control(volume, 0x2D4804, &prevent, 1); // IOCTL_STORAGE_MEDIA_REMOVAL; a failure to the log
	}
	Retry(volume, 0x9001C); // FSCTL_UNLOCK_VOLUME, whether or not it locked
	Platform::Close_Handle(volume);
	return true;
}

} // namespace

// gamemd 0x479D60 CDDriveList::Lock_CD_Drive_NT(char) (?)
// gamemd 0x479EA0 CDDriveList::Lock_CD_Drive_NT(char) (?) (no function starts there: the tail of the one above, the FSCTL_UNLOCK_VOLUME retries as in Tray_NT, the close and true)
bool CDDriveList::Lock_CD_Drive_NT(char drive)
{
	return Tray_NT(drive, true);
}

// gamemd 0x479EF0 CDDriveList::Unlock_CD_Drive_NT(char) (?)
bool CDDriveList::Unlock_CD_Drive_NT(char drive)
{
	return Tray_NT(drive, false);
}

// gamemd 0x47A080 CDDriveList::Eject_CD_95(char) (?)
void CDDriveList::Eject_CD_95(char drive)
{
	char const logical = static_cast<char>(drive + 1); // 1 for A:, kept in the argument's slot
	void * const vwin32 = Open_Device();
	if (!CDVolumeLock::Lock_Logical_Volume(this, vwin32, logical, 0, 0)) { // 0x47A6F0
		// "Unable to lock volume %c:" to the log; quirk kept: the device
		// stays open.
		return;
	}
	if (!Unlock_Media(vwin32, logical)) { // 0x47A3F0
		// "Could not unlock media from drive %c:" to the log; quirk kept:
		// the device stays open.
		CDVolumeLock::Unlock_Logical_Volume(this, vwin32, logical); // 0x47A920
		return;
	}
	Platform::DiocRegisters registers = Cleared_Registers();
	registers.EAX = 0x440D;
	registers.EBX = static_cast<unsigned>(static_cast<int>(logical)); // movsx
	registers.ECX = 0x849; // eject media, category 8
	unsigned returned = 0;
	if (Platform::Device_Io_Control(vwin32, 1, &registers, 0x1C, &registers, 0x1C, &returned, nullptr) == 0) {
		// "DeviceIoControl failed to perform DOS IO control function" to
		// the log, then "Could not eject media from drive %c:".
	} else if ((registers.Flags & 1) != 0) {
		// "Could not eject media from drive %c:" to the log.
	}
	CDVolumeLock::Unlock_Logical_Volume(this, vwin32, logical);
	Platform::Close_Handle(vwin32); // 0x7E11E0
}

// gamemd 0x47A1B0 CDDriveList::Lock_CD_Drive_95(char)
bool CDDriveList::Lock_CD_Drive_95(char drive)
{
	// "CDControlClass::Lock_CD_Drive_95" and "Preventing ejection on CD
	// drive %c" to the log.
	char const logical = static_cast<char>(drive + 1);
	void * const vwin32 = Open_Device();
	if (!CDVolumeLock::Lock_Logical_Volume(this, vwin32, logical, 0, 0)) {
		return false; // quirk kept: the device stays open
	}
	bool const locked = Lock_Media(vwin32, logical); // 0x47A560
	CDVolumeLock::Unlock_Logical_Volume(this, vwin32, logical);
	Platform::Close_Handle(vwin32);
	// "CDControlClass::Lock_CD_Drive_95 returning %s" ("true", "false").
	return locked;
}

// gamemd 0x47A2D0 CDDriveList::Unlock_CD_Drive_95(char)
bool CDDriveList::Unlock_CD_Drive_95(char drive)
{
	// "CDControlClass::Unlock_CD_Drive_95" and "Allowing ejection on CD
	// drive %c" to the log.
	char const logical = static_cast<char>(drive + 1);
	void * const vwin32 = Open_Device();
	if (!CDVolumeLock::Lock_Logical_Volume(this, vwin32, logical, 0, 0)) {
		return false; // quirk kept: the device stays open
	}
	bool const unlocked = Unlock_Media(vwin32, logical); // 0x47A3F0
	CDVolumeLock::Unlock_Logical_Volume(this, vwin32, logical);
	Platform::Close_Handle(vwin32);
	return unlocked;
}

// gamemd 0x47A3F0 CDDriveList::Unlock_Media(void *, char) (?)
bool CDDriveList::Unlock_Media(void * vwin32, char drive)
{
	int const number = static_cast<int>(drive); // movsx
	MediaLockParameters parameters;
	parameters.NumLocks = 0; // the operation byte is set before each call
	Platform::DiocRegisters registers = Cleared_Registers();
	parameters.Operation = 2; // the lock status
	if (!Media_Call(vwin32, registers, parameters, number)) {
		return false; // to the log
	}
	if ((registers.Flags & 1) != 0 && registers.EAX != 0xB0 && registers.EAX != 1) {
		return false; // an error but "not locked" or "not supported"
	}
	// "Apparent number of locks to undo = %d" to the log.
	if (parameters.NumLocks == 0) {
		parameters.NumLocks = 1;
	}
	// The count runs in the argument's slot; the lock count is read again
	// after each call (the device may have written it).
	for (int done = 0;;) {
		parameters.Operation = 1; // unlock
		if (!Media_Call(vwin32, registers, parameters, number)) {
			return false; // to the log
		}
		if ((registers.Flags & 1) != 0) {
			return false;
		}
		++done;
		if (done >= parameters.NumLocks) {
			return true;
		}
	}
}

// gamemd 0x47A560 CDDriveList::Lock_Media(void *, char) (?)
bool CDDriveList::Lock_Media(void * vwin32, char drive)
{
	Platform::DiocRegisters registers = Cleared_Registers(); // all seven words here
	MediaLockParameters parameters;
	Unlock_Media(vwin32, drive); // its answer unused
	parameters.Operation = 0; // lock
	if (!Media_Call(vwin32, registers, parameters, static_cast<int>(drive))) {
		return false; // to the log
	}
	return (registers.Flags & 1) == 0;
}

// gamemd 0x47A620 CDDriveList::Eject_Media(void *, char) (?)
bool CDDriveList::Eject_Media(void * vwin32, char drive)
{
	Platform::DiocRegisters registers = Cleared_Registers();
	registers.EBX = static_cast<unsigned>(static_cast<int>(drive)); // movsx
	registers.EAX = 0x440D;
	registers.ECX = 0x849; // eject media, category 8
	unsigned returned = 0; // the executable's goes over the drive's slot
	if (Platform::Device_Io_Control(vwin32, 1, &registers, 0x1C, &registers, 0x1C, &returned, nullptr) == 0) {
		return false; // to the log
	}
	return (registers.Flags & 1) == 0;
}
