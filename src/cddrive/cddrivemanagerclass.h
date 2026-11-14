#pragma once

// The list of the computer's CD drives (YRpp GetCDClass, 0x70 bytes; the
// ledger names its constructor CDDriveManagerClass). Drives are numbers,
// 0 for A:.
class CDDriveManagerClass
{
public:
	// The one list, made at start-up (initializer 0x4E80F0).
	static CDDriveManagerClass Instance; // 0xA8E8E8

	// Count and the word after it cleared; the first 26 BYTES of Drives
	// filled with 0xFF (rep stosd six times and a stosw: quirk kept, the
	// drives 0 to 5 read -1, drive 6 0xFFFF in its low half and the rest
	// keep what they held); then every drive C: to Z: whose root
	// GetDriveTypeA calls a CD-ROM (5) is listed in order. Without one, A:
	// and B: are tried the same way. The debug prints are dropped.
	CDDriveManagerClass();

	int Drives[26] = {};   // +0x00
	int Count = 0;         // +0x68
	int unknown_6C = 0;    // +0x6C
};
