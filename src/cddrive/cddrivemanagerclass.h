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

	// Empty (0x4E6140 is a bare return); the exit routine 0x4E8110 calls
	// it for Instance.
	~CDDriveManagerClass();

	// Which disc is in `drive` (0 for A:): 2 (Yuri's Revenge) when the
	// volume is labelled "YR1" (any case) and "<drive>:\YR1.dsk" opens
	// (two tries); else -1. While the drive is not ready
	// (ERROR_NOT_READY, 0x15) the label is asked again until `timeout`
	// (in SystemTimer steps of 16 ms) has passed since the call; any other
	// failure, or a timeout of 0, answers -1 at once. YRpp declares it a
	// member without arguments; the executable takes the drive in ECX and
	// the timeout in EDX (fastcall) and reads nothing of the object.
	static int GetCDNumber(int drive, int timeout);

	// (?) Which disc is in the drive in use (CDFileClass::CurrentDrive,
	// 0x89E414): GetCDNumber for it with `timeout` (a thunk taking the
	// timeout in ECX). Named by behavior.
	static int GetCurrentCDNumber(int timeout);

	// (?) Chooses the disc the game wants (Game::RequiredCD): -2 when the
	// game runs without CDs (Seam::Media_NoCD), else `cd` when it is
	// negative and 2 (Yuri's Revenge) for any disc number (quirk kept: the
	// number asked for is not kept). The argument comes in ECX. Named by
	// behavior.
	static void SetRequiredCD(int cd);

	int Drives[26] = {};   // +0x00
	int Count = 0;         // +0x68
	int unknown_6C = 0;    // +0x6C
};
