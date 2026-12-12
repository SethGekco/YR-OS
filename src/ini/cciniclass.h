#pragma once

#include "ini/iniclass.h"
#include "runtime/structures.h"

// The game's INI file: an INIClass with readers for the game's own value
// kinds (YRpp CCINIClass.h). The ledger attributes these functions to
// INIClass; YRpp puts them here. Only the readers whose tables and
// callees exist are converted (MERGE: ReadTheme, ReadColorString, the
// digest fields). Each name lookup is case-insensitive over the
// executable's own table; the tables are in cciniclass.cpp with their
// addresses.
// The superweapons' Action= names (gamemd 0x7E4C50; ReadSWAction).
extern char const * const SWActionNames[73];

class CCINIClass : public INIClass
{
public:
	// An empty INI (0x535B30, the out-of-line copy; the start-up
	// initializers of the five static INIs below and the other callers
	// inline the same steps): INIClass's constructor, CCINIClass's vtable
	// (0x7E1AF4), Digested cleared. Digest is left as the memory was.
	CCINIClass();

	// "r,g,b" bytes; a missing key gives the defaults, which are also the
	// text the parse falls back on.
	void Read3Bytes(unsigned char * result, char const * section, char const * key, unsigned char const * defaultValue);
	void ReadColor(ColorStruct * result, char const * section, char const * key, ColorStruct const & defaultValue);
	void Write3Bytes(char const * section, char const * key, unsigned char const * value);
	void WriteColor(char const * section, char const * key, ColorStruct const & value);

	// A theater by ID (Theater::FindIndex), the default when the key is
	// missing or empty.
	int ReadTheater(char const * section, char const * key, int defaultValue);

	// Pip names (the table at 0x81B958: "green" .. "personpurple" with their
	// values). The default is the table *index* whose name is the default
	// text; an unknown name gives 1.
	int ReadPip(char const * section, char const * key, int defaultIndex);
	// Pip scale names (0x81B9B0: Ammo, Tiberium, Passengers, Power,
	// MindControl -> 1..5); missing or empty gives the default, an unknown
	// name 0.
	int ReadPipScale(char const * section, char const * key, int defaultValue);
	// Foundation names (0x81B9D8: "1x1" .. "0x0" -> 0..21); the default is
	// the table index whose name is the default text; unknown gives 0.
	int ReadFoundation(char const * section, char const * key, int defaultIndex);
	// Movement zone names (0x81BA88: Normal .. CrusherAll -> 0..12); the
	// default indexes the table for the default text; unknown gives -1.
	int ReadMovementZone(char const * section, char const * key, int defaultValue);
	// VHPScan: the first comma-separated token of the value against None,
	// Normal, Strong (0, 1, 2); the default indexes the table (0x81BABC) for
	// the default text and is the answer for anything else.
	int ReadVHPScan(char const * section, char const * key, int defaultValue);
	// Super weapon action names (0x7E4C50: None .. PsychicReveal -> 0..72);
	// the default indexes the table for the default text; unknown gives 0.
	int ReadSWAction(char const * section, char const * key, int defaultValue);

	// Reads the value under section/key as a string-table label (the
	// empty label when the section or key is absent) and copies the
	// label's text (StringTable::LoadString) into `buffer`, at most
	// `size` units with the last one forced to NUL; returns the length
	// copied. The value is cut to 1,023 characters and trimmed first.
	// Converted from gamemd 0x529160 (cciniclass_stringtable.cpp).
	int ReadStringtableEntry(char const * section, char const * key, WideChar * buffer, std::size_t size);

	// The art INI (YRpp CCINIClass::INI_Art; the object at 0x887180, made
	// by the start-up initializer 0x40DFB0): the image sections the object
	// types read their art keys from. Empty until the game loads it.
	static CCINIClass INI_Art;

	// The settings INI (YRpp CCINIClass::INI_RA2MD; the object at
	// 0x8870C0, made by the start-up initializer 0x40E270): RA2MD.INI, the
	// player's options, which the session writes back. Empty until the
	// game loads it.
	static CCINIClass INI_RA2MD;

	// The rules INI (YRpp CCINIClass::INI_Rules): a pointer, null until
	// the start-up code points it at the rules file it read (MERGE: that
	// code is not converted).
	static CCINIClass * INI_Rules; // 0x887048

	// The interface INI (YRpp CCINIClass::INI_UIMD; the object at
	// 0x887208, made by the start-up initializer 0x40E060): UIMD.INI,
	// read again with each side's archives (Game::Prepare_Side_Mixfiles).
	// Empty until then.
	static CCINIClass INI_UIMD;

	// The AI INI (YRpp CCINIClass::INI_AI; the object at 0x887128, made by
	// the start-up initializer 0x40E110). Empty until the game loads it
	// (not converted).
	static CCINIClass INI_AI; // 0x887128

	// (?) An INI object nothing loads or reads: only its start-up
	// initializer (0x40E1C0), its exit destructor and Game::FreeGameData
	// (two INIClass::Clear calls) name it. Named by behavior.
	static CCINIClass INI_Unused; // 0x887058

	// Writes the INI to `file` through a FilePipe (INIClass::Save). With
	// `digest` the [Digest] section is dropped first, everything left is
	// hashed (Save through a SHAPipe; that answer dropped), the SHA-1
	// digest kept in Digest with Digested set and written as the [Digest]
	// section (WriteUUBlock, 20 bytes) before the file is written; the
	// section is dropped again after. Answers what the file's Save
	// answered.
	int WriteCCFile(FileClass * file, bool digest);

	// Reads the INI from `file` through a FileStraw (INIClass::Load, with
	// comments when `loadComments`); Digested is cleared. With `digest`
	// and a loaded file: the stored [Digest] section (ReadUUBlock, 20
	// bytes) is read; none (0 bytes) gives 2; otherwise (a positive
	// length) the section is dropped, everything left hashed into Digest
	// (Save through a SHAPipe) with Digested set, and 2 is the answer when
	// the 20 bytes differ from the stored ones. Otherwise 1 for a loaded
	// file, 0 when Load failed.
	int ReadCCFile(FileClass * file, bool digest, bool loadComments);

	// (?) ReadCCFile's reading from any straw: the same Load, the same
	// digest check and answers. Named by behavior (YRpp does not declare
	// it); ReadCCFile's body is this one, inlined over a FileStraw.
	int ReadCCData(Straw & straw, bool digest, bool loadComments);

	// The CRC-32 (runtime/crc.h) of the 20-byte digest. Without Digested
	// the digest is made first: everything in the INI hashed (Save through
	// a SHAPipe, that answer dropped) into Digest, and Digested set.
	unsigned GetCRC();

	// (?) Digested cleared, so that the next GetCRC makes the digest again.
	// Nothing calls it (0x476EA0, right after GetCRC's code). Named by
	// behavior.
	void ForgetDigest();

	// (?) WriteCCFile's body for any pipe: the same steps over `pipe`
	// (without `digest` its Save alone). No caller in the executable.
	// Named by behavior.
	int WriteCCData(Pipe & pipe, bool digest);

	// (?) GetCRC's digest step out of line: everything in the INI hashed
	// (Save through a SHAPipe, that answer dropped) into Digest, and
	// Digested set. No caller in the executable. Named by behavior.
	void CalculateDigest();

	// (?) Writers of the name tables above, no caller in the executable.
	// Each indexes its table by `value` unchecked (the tables lie end to
	// end from 0x81B958, so a value past one table's end takes the next
	// one's name) and answers WriteString's answer. Named by behavior.
	// Pip: false for 0; quirk kept: the value indexes the table, so pip 1
	// ("green") writes "yellow".
	bool WritePip(char const * section, char const * key, int value);
	// Pip scale: false for 0; quirk kept as for WritePip (1 writes
	// "Tiberium", 5 the first foundation name "1x1").
	bool WritePipScale(char const * section, char const * key, int value);
	// Foundation: false for -1.
	bool WriteFoundation(char const * section, char const * key, int value);
	// Movement zone: false for -1.
	bool WriteMovementZone(char const * section, char const * key, int value);

	bool Digested;                  // +0x40  YRpp: a one-bit field
	unsigned char Digest[20];       // +0x41  not set by the constructor
};
