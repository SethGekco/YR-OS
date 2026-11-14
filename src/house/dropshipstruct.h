#pragma once

#include "runtime/timer.h"

class TechnoTypeClass;

// One of the three drop ships of the (unused) dropship loadout screen
// (YRpp HouseClass.h, struct DropshipStruct), 0x2C bytes.
struct DropshipStruct
{
	// The timer is started on the current frame for the longest possible
	// time; the count and cost are zero. The types are left as they were.
	DropshipStruct();

	// Does nothing (a lone ret in the executable).
	~DropshipStruct();

	// (?) The loader's step for a drop ship (HouseClass::Load runs it on
	// each of the three): the first Count types are handed to the swizzle
	// manager. Named by behavior.
	void Swizzle_Types();

	CDTimerClass Timer;          // +0x00
	unsigned char unknown_C = 0; // +0x0C  YRpp: unknown_C
	int Count = 0;               // +0x10
	TechnoTypeClass * Types[5];  // +0x14  not written by the constructor
	int TotalCost = 0;           // +0x28
};
