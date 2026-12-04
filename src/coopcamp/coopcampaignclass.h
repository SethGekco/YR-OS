#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// (?) One player's tally of a cooperative map, 0x70 bytes: what
// CoopCampaignClass::GetPlayerScore reads from a house and the score
// screen is handed (GetScores). Named by behavior; YRpp has no
// declaration.
struct CoopPlayerScore
{
	WideChar Name[0x14] = {}; // +0x00  the house's UIName
	int ColorScheme = 0;      // +0x28
	int Winner = 0;           // +0x2C  1 for a house not defeated (GetScores puts the map number here)
	int Lost = 0;             // +0x30
	int unknown_34[3] = {};
	int Kills = 0;            // +0x40
	int unknown_44[3] = {};
	int Built = 0;            // +0x50
	int unknown_54[3] = {};
	int Score = 0;            // +0x60
	int unknown_64[3] = {};
};
static_assert(sizeof(CoopPlayerScore) == 0x70);

// (?) The two players' tallies AddScores takes by value (0xE0 bytes).
struct CoopScoresStruct
{
	CoopPlayerScore Players[2];
};

// One cooperative campaign as the co-op game mode keeps it (RTTI:
// CoopCampaignClass; the executable's source file was coopcamp.cpp). 0x70
// bytes, no vtable; the mode keeps them in a
// DynamicVectorClass<CoopCampaignClass *> (vtable 0x7EE350) and builds one
// per campaign of COOPCAMPMD.INI. YRpp has no declaration: every name here
// is chosen by behavior (?).
//
// The saved progress lives in coopsave.ini, in a section named by the two
// players' names (EncodeName each, the first then the second).
class CoopCampaignClass
{
public:
	// No players, both sides and colours -2 (random), no campaign (-1), no
	// map list, no scores, not set.
	CoopCampaignClass();

	// (?) The same, the two players' names narrowed from `player1` and
	// `player2` (null leaves a name empty). Named by behavior.
	CoopCampaignClass(WideChar const * player1, WideChar const * player2);

	// The map names and their list freed (the fields keep their old
	// values: the object is not used again).
	~CoopCampaignClass();

	CoopCampaignClass(CoopCampaignClass const &) = delete;
	CoopCampaignClass & operator=(CoopCampaignClass const &) = delete;

	// (?) The two players' names narrowed (WideToCharRing) into the name
	// fields; null leaves a name empty. Named by behavior.
	void SetPlayerNames(WideChar const * player1, WideChar const * player2);

	// (?) Campaign `index` of CoopCampMD.ini (CoopCampaignINIClass::
	// Instance, loaded first when it is not): false when there is no such
	// campaign. Else set (IsSet), MapIndex -1, the scores and +0x68
	// cleared; for a campaign other than the one set, the old map list
	// freed and a new one made: for each of the campaign's maps one of its
	// three names, picked by the scenario's generator (RandomRanged(0, 2)),
	// copied (0x103 characters at most), MapCount the campaign's and
	// MapIndex 0. Then CampaignIndex is `index`; true. Quirk kept: the
	// campaign that is already set keeps its maps and is left at map -1.
	// Named by behavior.
	bool SetCampaign(int index);

	// (?) Getters of a set campaign: false (and `result` untouched) until
	// one is set (IsSet). Named by behavior.
	bool GetCampaignIndex(int & result) const; // CampaignIndex
	bool GetMapCount(int & result) const;      // MapCount
	bool GetMapIndex(int & result) const;      // MapIndex

	// (?) The name of map `index` of the campaign (-1: the current map,
	// MapIndex), or null for an index outside the list; true when a set
	// campaign gave a name. Named by behavior.
	bool GetMapName(char *& result, int index) const;

	// (?) The index of the house type named `name` (its Name, then its
	// ID, case-insensitively, in HouseTypeClass::Array order); -2 for
	// "<random>", -1 for none; a null name is a fault
	// (FIX CoopFindHouseNullName: -1). Named by behavior.
	static int FindHouseIndex(char const * name);

	// (?) The hexadecimal digit of `value` (0 .. 15, upper case), '\0'
	// for anything else. A __fastcall (value in ECX); the save code writes
	// bytes as two of them. Named by behavior.
	static char HexDigit(int value);

	// (?) The value of the hexadecimal digit `digit` (0 .. 9, a .. f, A ..
	// F), 0 for anything else. A __fastcall (the digit in CL); nothing
	// calls it (SetCampaignInfo and DecodeName decode in line). Named by
	// behavior.
	static int HexValue(char digit);

	// (?) EncodeName undone into DecodedName (0x400 bytes): '=' and its two
	// hexadecimal digits (either case; one that is none counts 0, the high
	// digit shifted all the same) is that byte; '=' and one digit before
	// the end is that digit; '=' at the end ends the name; every other byte
	// as it is. Answers DecodedName. A __fastcall (the name in ECX); a null
	// name is read (a fault). Unbounded in the executable (FIX
	// CoopDecodeBufferBound in the body stops at 0x3FF bytes). Nothing
	// calls it: SetCampaignInfo has the same loop in line. Named by
	// behavior.
	static char * DecodeName(char const * name);

	// (?) `name` made fit for an INI section name, in EncodedName: letters
	// and digits (isalnum in the C locale) as they are, every other byte
	// '=' and its two hexadecimal digits (upper case). Quirk kept: the high
	// digit of a byte of 0x80 or more is '\0' (a signed shift), which ends
	// the string there. A byte is only begun while fewer than 0x3FD bytes
	// were written. Named by behavior.
	static char * EncodeName(char const * name);
	static char EncodedName[0x400]; // 0x89ED18
	// (?) Where SetCampaignInfo decodes the names it is given (0x89F118).
	static char DecodedName[0x400];

	// (?) The tally of a human player's house (in ECX the record; `second`
	// in DL): the first house of HouseClass::Array that is there, whose
	// country is not MultiplayPassive and which a human plays (the second
	// such house for `second`). Nothing is written without one. The record
	// gets the house's UIName (wcscpy, unbounded: a name of 20 runs its
	// terminator onto ColorScheme, written after; FIX CoopScoreNameBound in
	// the body cuts it to 19), its ColorSchemeIndex, a
	// Winner of 1 unless the house was Defeated, Lost the house's
	// TotalKilledUnits plus TotalKilledBuildings, Kills the 20 counts of
	// KilledUnitsOfHouses plus as many of KilledBuildingsOfHouses as there
	// are houses (past its 20 the executable reads on into the fields after
	// it; FIX CoopScoreKillsBound stops at 20), Built Lost plus the totals
	// of the four Active
	// counters, Score the house's PointTotal when it is above 0 (else 0);
	// the words between are not written. Logged. Named by behavior.
	static void GetPlayerScore(CoopPlayerScore * record, bool second);

	// (?) The map just played added in (nothing, false, until a campaign
	// is set): both players' tallies (GetPlayerScore) added to the scores,
	// the first house's to player 1's when its name (narrowed) is
	// Player1Name, else the other way round; the scenario's elapsed time
	// (its ElapsedTimer: the ticks gathered plus, while it runs, those
	// since its start) added to Unknown68; MapIndex one on. Logged. True.
	// Named by behavior.
	bool NextMap();

	// (?) The two players' tallies for the score screen (false, nothing
	// done, until a campaign is set): `list` emptied (each item deleted),
	// two new records filled by GetPlayerScore (player 1's first, as in
	// NextMap), each then given the campaign's Kills, Built, Lost and Score
	// of its player and the map number (MapIndex, in Winner) and added to
	// `list` (dropped, not freed, when the list cannot grow); `*time` is
	// Unknown68. True. The records are not cleared, as in the executable
	// (FIX CoopScoresUncleared in the body zeroes them). Named by behavior.
	bool GetScores(DynamicVectorClass<CoopPlayerScore *> * list, int * time);

	// (?) The progress saved for these two players (both names given):
	// coopsave.ini's section for them gives CurrentMap (MapIndex),
	// CampaignType (CampaignIndex, -1), House1 and House2 (house type
	// names, -2), Color1 and Color2 (-2), Kills1 .. Score2 and Time (0);
	// Score is read and dropped. For a campaign of CoopCampMD.ini (loaded
	// first when it is not) MapCount becomes the campaign's, a new map list
	// of that many names ("Map<n>" from 1, "undefined" when missing, 0x104
	// bytes each) is made, the campaign is set (IsSet): true. Without such
	// a campaign MapCount is 0 (the map list is kept); false, as for a file
	// that does not read. Quirk kept: an earlier map list is not freed.
	// The section name is built in the executable's 100 bytes, unbounded
	// (FIX CoopSectionNameBound gives it room for both encoded names).
	// Named by behavior.
	bool LoadProgress();

	// (?) Saves the progress of a set campaign (IsSet, both names given,
	// a campaign of CoopCampMD.ini): true at once when every map was
	// played (MapIndex is MapCount); otherwise coopsave.ini is read, the
	// players' section emptied and written: CurrentMap, CampaignType, the
	// campaign's maps ("Map<n>", as many as the campaign has, the map list
	// read unchecked; FIX CoopSaveMapsBound stops at its end), House1 and
	// Color1 from the lobby's
	// first player (NodeNameType::Array, when there is one), House2 and
	// Color2 from the first later player whose computer slot country
	// (SessionClass Config.AISlots.Countries) is -1, Time, Kills1 ..
	// Score2; the file written (CCINIClass::WriteCCFile), the campaign set:
	// true. False otherwise. Named by behavior.
	bool SaveProgress();

	// (?) A finished map's scores added: for `mapIndex` within the map
	// list, MapIndex becomes it, Unknown68 `time`, and each player's
	// Kills, Built, Lost and Score of `scores` are added to the campaign's
	// (player 1 is scores.Players[0]); true. False, nothing changed, for
	// another index. The scores come by value in the executable (ret
	// 0xE8). Named by behavior.
	bool AddScores(int mapIndex, int time, CoopScoresStruct const & scores);

	// (?) The campaign `index` of CoopCampMD.ini (loaded first when it is
	// not) with the given map choices: MapIndex -1, the scores and
	// Unknown68 cleared; false when the campaign's map count is not
	// `choices`' Count. Else CampaignIndex is `index`, IsSet, the old map
	// list freed and a new one made, map i's name the choices[i]-th of the
	// campaign's three (copied, 0x103 characters at most), MapCount the
	// count, MapIndex 0; then the two names decoded (EncodeName undone:
	// '=' and two hexadecimal digits, either case, is that byte; a digit
	// that is none counts 0; one digit before the end is that digit; '='
	// at the end ends the name) into Player1Name (`player1`) and
	// Player2Name (`player2`), null leaving a name empty. Logged. The
	// answer is IsSet (unchanged for an index outside the campaigns).
	// The decoding and the copy into each field are unbounded, as in the
	// executable (its strcpy runs on over the next fields; FIX
	// CoopDecodeNameBound cuts a name to 19 characters and stops the
	// decoding at 0x3FF bytes); a choice leading out of the campaign's block
	// reads past it (FIX CoopMapChoiceBound: an empty name). `choices`
	// comes by value in the executable,
	// which frees its storage. Named by behavior.
	bool SetCampaignInfo(int index, DynamicVectorClass<int> const & choices, char const * player2, char const * player1);

	// (?) Whether coopsave.ini has a section for these two players (both
	// names given; false when the file does not read). Named by behavior.
	bool HasSavedProgress();

	// (?) The progress saved for these two players forgotten: true at once
	// unless both names are given; otherwise coopsave.ini is read (its
	// answer not looked at), the players' section (the two encoded names
	// in the executable's 100 bytes, as LoadProgress builds it) cleared
	// and the file written again. True. Nothing calls it. Named by
	// behavior.
	bool ClearSavedProgress();

	// (?) The players' chosen houses and colours: false (the arguments
	// untouched) until a campaign is set (IsSet); else player 1's
	// (Player1House, Player1Color) or player 2's (Player2House,
	// Player2Color) into `*house` and `*color`, true. Nothing calls them.
	// Named by behavior.
	bool GetPlayer1Choices(int * house, int * color) const;
	bool GetPlayer2Choices(int * house, int * color) const;

	// (?) The saved next map: `name` (0x104 bytes) gets "Map<n>" of the
	// players' section, n one more than its CurrentMap, "undefined" when
	// there is none; the answer is true only when it is "undefined" (the
	// saved campaign has no map left). False without both names or when
	// the file does not read. Named by behavior.
	bool IsSavedCampaignOver(char * name);

	// (?) The host's campaign line sent to the lobby (coopcamp/
	// coopcampaignsend.cpp): nothing, false, unless a campaign is set and
	// its index is one of COOPCAMPMD.INI's (the file loaded first when it
	// is not). The line is "C0," then CampaignIndex, MapIndex, Unknown68
	// and the eight scores (Kills1, Built1, ... then Kills2, ...: +0x48,
	// +0x50, +0x58, +0x60, +0x4C, +0x54, +0x5C, +0x64) as ",%d"; for each
	// of the campaign's maps ",<n>", n which of the entry's three names
	// for that map is the campaign's map file name (case folded; 0 when
	// none is); then ",-1," and the two players' names encoded
	// (EncodeName, in line) with a "," between. Sent as public game
	// options (NetShare::Send_Public_Game_Options): true. The logs are
	// dropped. The line is the executable's 400 bytes, its strcat
	// unbounded (past them for long names; FIX CoopSendLineBound in the
	// body cuts it there). Named by behavior.
	bool Send_Options();

	char Player1Name[0x14] = {};  // +0x00
	int Player1House = -2;        // +0x14  -2: random
	int Player1Color = -2;        // +0x18
	char Player2Name[0x14] = {};  // +0x1C
	int Player2House = -2;        // +0x30
	int Player2Color = -2;        // +0x34
	int MapIndex = -1;            // +0x38  the map played now
	char ** Maps = nullptr;       // +0x3C  the campaign's map file names (0x104 bytes each)
	int MapCount = 0;             // +0x40
	int CampaignIndex = -1;       // +0x44  in COOPCAMPMD.INI's [Campaigns]
	// +0x48  the two players' running scores: Kills1, Kills2, Built1,
	// Built2, Lost1, Lost2, Score1, Score2 (the keys of coopsave.ini)
	int Scores[8] = {};
	int Unknown68 = 0;            // +0x68  (?) the time played in system ticks (the saved Time)
	bool IsSet = false;           // +0x6C  a campaign has been chosen
};
