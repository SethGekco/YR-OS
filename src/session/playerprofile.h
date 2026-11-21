#pragma once

#include "runtime/refcountptr.h"

class Wstring;

// (?) The player's online profile as the game keeps it in wolinfoMD.ini
// (RTTI name PlayerProfile, vtable 0x7F74F4, 0x44 bytes; the constructor
// 0x779690 fills it from the file's keys Locale, LocaleVerified, Country,
// Color, Rank, Points, Wins, Losses, Disconnects and MatchByRes). Only the
// fields the converted functions touch are declared; the name (a Wstring
// at +0xC) and two wide strings (+0x3C, +0x40) are not. Named by its RTTI
// name; the members by behavior (wave 19b, for
// Game::SendStatisticsPacket).
class PlayerProfile : public RefCounted
{
public:
	// (?) The profile kept under `name`, read from wolinfoMD.ini (made
	// there when missing), into `profile` (0x778A20, 1,292 bytes, not
	// converted: the INI and string code it calls is not either). A
	// __fastcall in the executable with the result's slot in ECX and `name`
	// in EDX; handler signature void(RefCountPtr *, Wstring const *).
	// Named by behavior.
	static void Load(RefCountPtr & profile, Wstring const & name);

	// (?) The profile written back to wolinfoMD.ini under `name`, when
	// Changed (0x77A080, 1,048 bytes, not converted; thiscall; handler
	// signature void(PlayerProfile *, Wstring const *)). Named by
	// behavior.
	void Save(Wstring const & name);

	// (?) `count` games added to Wins, Losses or Disconnects and the
	// profile marked Changed, unless the count is -1 (none kept): nothing
	// then (0x77A870, 0x77A890, 0x77A8B0). Named by behavior.
	void Add_Wins(int count);
	void Add_Losses(int count);
	void Add_Disconnects(int count);

	bool Changed = false;  // +0x08  (?) something to write back
	int Wins = 0;          // +0x2C  (?) the "Wins" key
	int Losses = 0;        // +0x30  (?) the "Losses" key
	int Disconnects = 0;   // +0x34  (?) the "Disconnects" key
};
