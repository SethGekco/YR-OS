#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

// One multiplayer map the session offers (YRpp's class MultiMission, the
// items of SessionClass's MultiMission vector at +0x690; nothing of it is
// laid out in YRpp). Only the fields the converted methods read are
// declared, with the executable's offsets; the names are by behavior.
class CCINIClass;

class MultiMission
{
public:
	// Not in the executable (its two constructors follow): an empty map
	// record, for tests.
	MultiMission() = default;

	// (?) A map of a mission pack (an entry of [MultiMaps] in
	// MISSIONSMD.PKT or another .PKT): its file is `section` with ".MAP"
	// appended; the description the section's DescriptionText (narrow,
	// widened; when the key is there) or else the string table's text for
	// its Description label (CCINIClass::ReadStringtableEntry); MinPlayers
	// and MaxPlayers (2 and 4 when absent); the CD numbers of its CD key
	// (strtok over ",", each atoi'd); the game modes of its GameMode key
	// (tokens split at ",", spaces trimmed from both ends). Then, when the
	// map file exists and opens, its last 100 bytes: when they hold
	// "[Digest]" they are read as an INI and the digest is its [Digest]
	// "1" (Set_Digest's copy; "" when the key is missing). Without a
	// section only the defaults: an empty description, the digest "No
	// Digest", TournamentMap set, 2 and 4 players, no CDs. The CD list is
	// emptied (slot 3) before anything is added. Named by behavior.
	//
	// The strcpy and strcat of the file name are unbounded, as in the
	// executable (see FIX MultiMissionFileNameBound).
	MultiMission(CCINIClass & ini, char const * section);

	// (?) A map of its own (a .YRM found on disk, the random map): the
	// file name (strncpy of 0x104, the last byte cleared; "No File Name"
	// for null), Set_Description and Set_Digest's copies (inlined),
	// TournamentMap from `official`, the player range, the CD list -2
	// alone (Allows_Players(-2) asks for the file), and the game modes of
	// `modes` as the other constructor splits them (none for a null or
	// empty text). Named by behavior.
	MultiMission(char const * file, WideChar const * description, char const * digest, bool official,
		char const * modes, int minPlayers, int maxPlayers);

	// (?) What a map file of its own says about itself (a __fastcall
	// static in the executable: `file` in ECX, `name` in EDX). The file is
	// read in growing parts: the first 5%, 10% ... 100% until a part holds
	// "[Basic]" and, after it ("[Basic]" + 5 on), a "\n[" (the text is cut
	// after that newline); then the last 1%, 2% ... 100% until a part
	// holds "[Digest]". Each part is read as an INI: from the first
	// MinPlayers and MaxPlayers (the values given as defaults), GameMode
	// into `modes` (0x100 bytes, "" by default), Name (0x40 bytes, "No
	// Name" by default) widened into `name`, Official (false by default)
	// into `official`; from the second the [Digest] "1" into `digest`
	// (0x20 bytes, "No Digest" by default). Nothing is written when the
	// file is missing or does not open, when no part holds both of the
	// [Basic] marks (a map whose [Basic] is its last section has no
	// "\n[" after it), or when no part holds "[Digest]". Named by
	// behavior.
	//
	// A part's bytes past a short read are what the allocator gave (see
	// FIX MapHeaderPartZeroed); a file size large enough to make a part
	// negative counts as a failed allocation; the first part leaks when
	// the second cannot be had (see FIX MapHeaderLeak).
	static void Read_Map_Header(char const * file, WideChar * name, char * digest, char * modes,
		bool * official, int * minPlayers, int * maxPlayers);

	// (?) Whether the map's file is the random map's, "RandMap.Sed"
	// (0x82BC30, compared without regard to case). Named by behavior.
	bool Is_Random_Map() const;

	// (?) For -2: whether the map's file exists (a RawFileClass of it, its
	// Exists, slot 5). Otherwise whether the CD numbers (Players) hold -1
	// (any disc) or `count`. Named by behavior.
	bool Allows_Players(int count) const;

	// (?) The first of the CD numbers (read unchecked). Named by
	// behavior.
	int First_Players() const;

	// (?) The map's description: the first 43 characters of `text`
	// (wcsncpy of 0x2C, the last one cleared), or for null the string
	// table's MSG:NoDescription (wcscpy, unbounded: a longer text runs on
	// into FileName; see FIX MultiMissionDescriptionBound). Named by
	// behavior.
	void Set_Description(WideChar const * text);

	// (?) The map's digest text: the first 31 characters of `digest`
	// (strncpy of 32, the last byte cleared), or "No Digest" (0x83F3E4) for
	// null. Named by behavior.
	void Set_Digest(char const * digest);

	// (?) The map's file name: the first 259 characters of `name` (strncpy
	// of 0x104, the last byte cleared), or "No File Name" (0x83F658) for
	// null (0x69AD20). No caller in the executable. Named by behavior.
	void Set_Filename(char const * name);

	// (?) TournamentMap set to `tournament` (0x69ADE0). No caller in the
	// executable. Named by behavior.
	void Set_Tournament(bool tournament);

	// (?) Whether the map is played in game mode `mode`: with no modes
	// listed (Modes empty) only in "standard" (0x83F668); otherwise in any
	// it lists (Wstring::operator==, case kept). Named by behavior.
	bool Allows_Mode(Wstring const & mode) const;

	WideChar Description[0x2C] = {};    // +0x00   the map's description
	char FileName[0x104] = {};          // +0x58   the map's file name
	char Digest[0x20] = {};             // +0x15C
	bool TournamentMap = false;         // +0x17C  (?) may be played in a WOL tournament game (MPGameModeClass::Is_Valid_Map): set for the mission packs' maps, a map file's own [Basic] Official for the others (the constructor 0x69A980's fourth argument)
	int MinPlayers = 0;                 // +0x180  the map's MinPlayers key
	int MaxPlayers = 0;                 // +0x184  MaxPlayers
	// (?) The CD numbers the map is on (its CD key; -1 any, -2 a map file
	// of its own), not player counts as the name says: StartScenario asks
	// Allows_Players for the CD in the drive and else wants First_Players'
	// disc. MERGE: rename (CDs, Allows_CD, First_CD) once no other pass
	// edits the users (wave 20a; the free-descriptions code 0x69A1F0 is
	// being converted at the same time).
	DynamicVectorClass<int> Players;    // +0x188  (vtable 0x7F12D4; VectorClass<DiskID>'s 0x7F1274 while built)
	DynamicVectorClass<Wstring> Modes;  // +0x1A4  (?) the game modes it is played in (vtable 0x7F12B4; VectorClass<Wstring>'s 0x7F1294 while built)
};
