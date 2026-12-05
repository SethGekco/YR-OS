#pragma once

#include "runtime/crc.h"
#include "runtime/pipe.h"

// (?) A pipe that runs what passes through it into a CRC-32 (a CRCEngine
// at +0x0C) before handing it on. Only two of its functions are in the
// executable (0x4A2030, 0x4A2060), with no caller and no vtable naming
// them, so the class and its names are chosen by behavior.
class CRCPipe : public Pipe
{
public:
	// The bytes into the CRC (0x4A1DE0), then Pipe::Put's handing on
	// (0x631D10, not through the vtable) and its answer.
	int Put(void const * source, int length) override;

	// The CRC so far: CRCEngine's value in line (a short last word padded
	// the game's way; the executable writes the padding into the staging
	// bytes, which later bytes overwrite).
	unsigned Result();

	CRCEngine CRC; // +0x0C
};
