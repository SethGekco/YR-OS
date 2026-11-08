#include "game/versionclass.h"

// The table's bytes at 0x846140: {0x1000, 0}, {0x2000, 1}, {0x10000, 2}.
VersionProtocolEntry const VersionProtocolTable[3] = {
	{0x00001000u, VersionClass::SingleNoCompression},
	{0x00002000u, VersionClass::SingleEventCompression},
	{0x00010000u, VersionClass::MultiEventCompression},
};

// gamemd 0x74F730 VersionClass::VersionClass()
VersionClass::VersionClass()
{
	Version = 0;
	MajorVer = 0;
	MinorVer = 0;
	MinClipVer = 0;
	MaxClipVer = 0;
	// The original clears only the low four bits of the flag word and leaves
	// the rest as it was in memory.
	VersionInit = 0;
	MajorInit = 0;
	MinorInit = 0;
	TextInit = 0;
	VersionText[0] = 0;
	VersionName[0] = 0;
}

// gamemd 0x74FD20 VersionClass::Version_Protocol(unsigned version)
int VersionClass::Version_Protocol(unsigned version)
{
	// Walks the table from the last row to the first.
	for (int i = 2; i >= 0; --i) {
		if (VersionProtocolTable[i].Version <= version) {
			return VersionProtocolTable[i].Protocol;
		}
	}
	// Below every row: the last row's protocol.
	return VersionProtocolTable[2].Protocol;
}

// gamemd 0x74FD50 VersionClass::Init_Clipping()
void VersionClass::Init_Clipping()
{
	MinClipVer = 0x20000;
	MaxClipVer = 0x20000;
}

// gamemd 0x74FD60 VersionClass::Clip_Version(unsigned minver, unsigned maxver)
unsigned VersionClass::Clip_Version(unsigned minver, unsigned maxver)
{
	if (MaxClipVer < minver) {
		return 0xFFFFFFFFu;
	}
	if (maxver < MinClipVer) {
		return 0;
	}
	if (MinClipVer < minver) {
		MinClipVer = minver;
	}
	if (maxver < MaxClipVer) {
		MaxClipVer = maxver;
	}
	return MaxClipVer;
}

// gamemd 0x74FDA0 VersionClass::Min_Version()
unsigned VersionClass::Min_Version()
{
	return 0x20000;
}

// gamemd 0x74FDB0 VersionClass::Max_Version()
unsigned VersionClass::Max_Version()
{
	return 0x20000;
}
