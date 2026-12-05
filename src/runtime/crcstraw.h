#pragma once

#include "runtime/crc.h"
#include "runtime/straw.h"

// (?) A straw that runs what it draws through a CRC-32 (a CRCEngine at
// +0x0C). Only two of its functions are in the executable (0x4A20B0,
// 0x4A20F0), with no caller and no vtable naming them, so the class and
// its names are chosen by behavior.
class CRCStraw : public Straw
{
public:
	// The bytes from the straw before it (Straw::Get, 0x6C98E0, not
	// through the vtable), run into the CRC (0x4A1DE0); their number. 0 at
	// once without a buffer or for a length under 1.
	int Get(void * buffer, int length) override;

	// The CRC so far, as CRCPipe::Result (the same instructions).
	unsigned Result();

	CRCEngine CRC; // +0x0C
};
