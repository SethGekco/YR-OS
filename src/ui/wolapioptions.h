#pragma once

// (?) The Westwood Online options word the game reads from the registry at
// start (System::WinMain 0x6BB9A0 and the WOL code at 0x773D40-0x789B60 make
// one on the stack): HKEY_LOCAL_MACHINE\SOFTWARE\Westwood\WOLAPI, value
// "Options" (a DWORD). Wave 17b, middle range; the class and every name are
// by behavior (YRpp has none). 8 bytes.
struct WOLAPIOptions
{
	// (?) Reads the value: IsRead is cleared, then set, with Options the
	// value, when the key opens (with all access, 0xF003F) and the value is
	// there as a DWORD. Answers IsRead. A value of another type, or one
	// longer than four bytes, leaves both as they were after the clearing.
	bool Read();

	// (?) Writes `options` as the value: the key opened (with all access),
	// or made when that fails (RegCreateKeyExA; false when that fails too),
	// the DWORD set and the key closed; then IsRead cleared and the value
	// read back as Read does. Answers whether the set succeeded. Nothing in
	// the executable calls it. Named by behavior.
	bool Write(unsigned options);

	// (?) Whether bit 0 (1), bit 1 (2) or bit 2 (4) of Options is clear.
	// WinMain marks the start (its flag 8) when none of the three is.
	bool IsBit0Clear() const;
	bool IsBit1Clear() const;
	bool IsBit2Clear() const;

	unsigned Options = 0;  // +0x00
	bool IsRead = false;   // +0x04
};
