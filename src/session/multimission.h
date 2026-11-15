#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

// One multiplayer map the session offers (YRpp's class MultiMission, the
// items of SessionClass's MultiMission vector at +0x690; nothing of it is
// laid out in YRpp). Only the fields the converted methods read are
// declared, with the executable's offsets; the names are by behavior.
class MultiMission
{
public:
	// (?) Whether the map's file is the random map's, "RandMap.Sed"
	// (0x82BC30, compared without regard to case). Named by behavior.
	bool Is_Random_Map() const;

	// (?) For -2: whether the map's file exists (a RawFileClass of it, its
	// Exists, slot 5). Otherwise whether the player counts (Players) hold
	// -1 (any count) or `count`. Named by behavior.
	bool Allows_Players(int count) const;

	// (?) The first of the player counts (read unchecked). Named by
	// behavior.
	int First_Players() const;

	// (?) The map's description: the first 43 characters of `text`
	// (wcsncpy of 0x2C, the last one cleared), or for null the string
	// table's MSG:NoDescription (wcscpy; a deliberate guard cuts a longer
	// text at the field's end). Named by behavior.
	void Set_Description(WideChar const * text);

	// (?) The map's digest text: the first 31 characters of `digest`
	// (strncpy of 32, the last byte cleared), or "No Digest" (0x83F3E4) for
	// null. Named by behavior.
	void Set_Digest(char const * digest);

	// (?) Whether the map is played in game mode `mode`: with no modes
	// listed (Modes empty) only in "standard" (0x83F668); otherwise in any
	// it lists (Wstring::operator==, case kept). Named by behavior.
	bool Allows_Mode(Wstring const & mode) const;

	WideChar Description[0x2C] = {};    // +0x00   the map's description
	char FileName[0x104] = {};          // +0x58   the map's file name
	char Digest[0x20] = {};             // +0x15C
	bool TournamentMap = false;         // +0x17C  (?) may be played in a WOL tournament game (MPGameModeClass::Is_Valid_Map); the random map has it (the constructor 0x69A980's fourth argument)
	DynamicVectorClass<int> Players;    // +0x188  (?) the player counts it takes; -1 any (vtable 0x7F1274)
	DynamicVectorClass<Wstring> Modes;  // +0x1A4  (?) the game modes it is played in (vtable 0x7F1294)
};
