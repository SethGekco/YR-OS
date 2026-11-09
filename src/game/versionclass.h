#pragma once

// The game's version number and the "version clipping" that picks the
// network protocol two players can share. Names from YRpp's VersionClass.h
// (the RA1 VersionClass); the global instance is at 0xA8ECE0. Converted
// methods: gamemd 0x74F730 / 0x74FD20 / 0x74FD50 / 0x74FD60 / 0x74FDA0 /
// 0x74FDB0. Version_Number, Major_Version, Minor_Version and Version_Name
// read VERSION.TXT and the executable's resources and are not converted.
class VersionClass
{
public:
	// The comm protocols (RA1 CommProtocolType).
	enum : int
	{
		SingleNoCompression = 0,
		SingleEventCompression = 1,
		MultiEventCompression = 2,
	};

	// Zeroes the version fields, the clip range and the Init flags; the
	// text buffers get an empty string.
	VersionClass();
	virtual ~VersionClass() = default;  // 0x4E7DE0, not converted

	// The protocol a version number uses: the highest table entry whose
	// version is not above `version`, MultiEventCompression when none is.
	static int Version_Protocol(unsigned version);

	// Resets the clip range to this program's own version.
	void Init_Clipping();

	// Narrows the clip range to [minver, maxver]. Returns the new upper bound,
	// 0xFFFFFFFF when minver is above the range or 0 when maxver is below it
	// (the range is then left alone).
	unsigned Clip_Version(unsigned minver, unsigned maxver);

	// The lowest and highest version this program connects to: both 2.0.
	static unsigned Min_Version();
	static unsigned Max_Version();

	// Reads VERSION.TXT (a RawFileClass) into VersionText: at most 16
	// bytes, the last forced to NUL, trailing carriage returns cut; an
	// absent file leaves an empty text. TextInit is not touched here.
	void Read_Text_String();

	// The major and minor numbers: both 1, recorded (with their Init
	// bits) on first use; Read_Text_String runs first unless TextInit.
	unsigned short Major_Version();
	unsigned short Minor_Version();

	// Major in the high word, minor in the low, recorded in Version with
	// VersionInit on first use.
	unsigned Version_Number();

	unsigned Version;         // +0x04 major in the high word, minor in the low word
	unsigned short MajorVer;  // +0x08
	unsigned short MinorVer;  // +0x0A
	char VersionName[30];     // +0x0C "#.#"
	char VersionText[16];     // +0x2A label from VERSION.TXT
	unsigned MinClipVer;      // +0x3C
	unsigned MaxClipVer;      // +0x40
	unsigned VersionInit : 1; // +0x44 bit 0
	unsigned MajorInit : 1;   //       bit 1
	unsigned MinorInit : 1;   //       bit 2
	unsigned TextInit : 1;    //       bit 3
};

// One row of the protocol table at 0x846140: the first version that uses
// a protocol.
struct VersionProtocolEntry
{
	unsigned Version;
	int Protocol;
};

// (?) The three-row table Version_Protocol searches, named by behavior.
extern VersionProtocolEntry const VersionProtocolTable[3];  // 0x846140
