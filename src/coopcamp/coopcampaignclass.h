#pragma once

#include "core/basicstructures.h"

// One cooperative campaign as the co-op game mode keeps it (RTTI:
// CoopCampaignClass; the executable's source file was coopcamp.cpp). 0x70
// bytes, no vtable; the mode keeps them in a
// DynamicVectorClass<CoopCampaignClass *> (vtable 0x7EE350) and builds one
// per campaign of COOPCAMPMD.INI. YRpp has no declaration: every name here
// is chosen by behavior (?).
//
// Not converted: choosing the campaign (0x49CAF0, which needs the loader
// of COOPCAMPMD.INI, 0x49DB00), the saved progress (coopsave.ini, 0x49C0D0
// and 0x49C5A0), the score bookkeeping (0x49B7E0, 0x49CC50).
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
	// "<random>", -1 for none. Named by behavior.
	static int FindHouseIndex(char const * name);

	// (?) The hexadecimal digit of `value` (0 .. 15, upper case), '\0'
	// for anything else. A __fastcall (value in ECX); the save code writes
	// bytes as two of them. Named by behavior.
	static char HexDigit(int value);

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
	int Scores[8] = {};           // +0x48  the two players' running scores
	int Unknown68 = 0;            // +0x68
	bool IsSet = false;           // +0x6C  a campaign has been chosen
};
