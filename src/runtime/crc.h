#pragma once

// The game's streaming CRC-32. Archive member ids and INI section and key ids
// are this engine run over a name. Converted from gamemd 0x4A1DE0 / 0x4A1FB0.
//
// The stored value is the finished form of a standard CRC-32 (table at
// 0x81F7B4, polynomial 0xEDB88320), updated one 4-byte word at a time. Bytes
// that do not fill a word wait in a staging buffer. Asking for the value while
// bytes are staged returns the CRC of the word padded the game's way: the
// count byte, then the first staged byte repeated; the stored state is left
// as it was.
class CRCEngine
{
public:
	CRCEngine() = default;

	// gamemd 0x52AEC0 CRCEngine::CRCEngine(unsigned) (?)
	// The engine started from `initial` (the stored, finished form) with
	// nothing staged: the staging dword cleared. INIClass's readers build
	// one with 0 on the stack before running a name through it.
	explicit CRCEngine(unsigned initial) : CRC(initial), Index(0) {}

	// Feeds `length` bytes and returns the value so far (see above).
	unsigned operator()(void const * buffer, int length);

	// The value so far, the same as operator()(nullptr, 0).
	unsigned operator()() { return (*this)(nullptr, 0); }

	// One value at a time (YRpp CRC.h). The byte-sized ones stage the byte
	// and fold a word in once four are staged; the others feed the value's
	// bytes through operator()(void const *, int). None returns anything.
	void operator()(char datum);
	void operator()(bool datum);
	void operator()(short datum);
	void operator()(int datum);
	void operator()(float datum);
	void operator()(double datum);

	// A C string's characters without the terminator; nothing for null.
	void operator()(char const * string);

private:
	// Stages one byte; shared by the char and bool operators.
	void Stage(unsigned char datum);

	unsigned CRC = 0;
	unsigned Index = 0;
	unsigned char Staging[4] = {0, 0, 0, 0};
};

// Runs `count` bytes through the CRC-32 table, taking and returning the
// finished form (inverted) of the running value.
unsigned Crc32_Words(unsigned crc, unsigned char const * bytes, int count);

// (?) A C string's bytes (without the terminator) run one at a time
// through the CRC-32 table, taking and returning the finished form of the
// running value. A __fastcall (the string in ECX, the value in EDX). No
// caller in the executable. Named by behavior.
unsigned Crc32_String(char const * string, unsigned crc);
