#pragma once

#include "core/basicstructures.h"

#include <cstddef>

// One player slot of a multiplayer game as the lobby sends it around. Layout
// and field names from YRpp's SessionClass.h (packed, 0x85 bytes); the
// choice fields come in pairs: the value and an "initial" word that is -2
// when the player asked for a random pick and -1 once a definite value was
// set. The accessors are converted from gamemd 0x696F10-0x697020 and named
// by behavior (YRpp names only the fields).
#pragma pack(push, 1)
struct NodeNameType
{
	static int const Random = -2;

	// Getters: Random when the pair says so, else the stored value.
	int GetCountry() const;
	int GetColor() const;
	int GetStartPoint() const;
	int GetTeam() const;

	// Setters: Random stores a placeholder (0 for the country, -1 for the
	// rest) and marks the pair -2; any other value is stored and marked -1.
	void SetCountry(int country);
	void SetColor(int color);
	void SetStartPoint(int startPoint);
	void SetTeam(int team);

	WideChar Name[20];        // +0x00
	unsigned char Address[16];  // +0x28 sockaddr_in
	char Serial[19];          // +0x38
	int Country;              // +0x4B
	int InitialCountry;       // +0x4F
	int Color;                // +0x53
	int InitialColor;         // +0x57
	int StartPoint;           // +0x5B
	int InitialStartPoint;    // +0x5F
	int Team;                 // +0x63
	int InitialTeam;          // +0x67
};
#pragma pack(pop)
static_assert(offsetof(NodeNameType, Country) == 0x4B);
static_assert(offsetof(NodeNameType, InitialTeam) == 0x67);
