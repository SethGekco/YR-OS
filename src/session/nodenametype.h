#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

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

	// The players of the multiplayer game being set up or played (YRpp
	// NodeNameType::Array).
	static DynamicVectorClass<NodeNameType *> Array;  // 0xA8DA74

	// (?) The placeholder node of an open observer slot: the netshare code
	// (0x5E87A0, not converted) makes it, named by the GUI:OpenObserver
	// text, after six others (open, closed, the three AI levels and
	// waiting) at 0xAC119C..0xAC11B0. The dialog support code treats a row
	// holding it as an observer's. Null until it is made. Named by behavior.
	static NodeNameType * OpenObserverSlot; // 0xAC11B4

	// Getters: Random when the pair says so, else the stored value.
	int GetCountry() const;
	int GetColor() const;
	int GetStartPoint() const;
	int GetTeam() const;

	// (?) The colour as the session's colour checks see it: Random only
	// while the pair is marked random and holds the -1 placeholder (as
	// GetTeam does), else Color. Named by behavior.
	int GetPickedColor() const;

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
	unsigned SpectatorFlag;   // +0x6B  0xFFFFFFFF for an observer (YRpp)
	int HouseIndex;           // +0x6F
	int Time;                 // +0x73
	unsigned unknown_int_77;  // +0x77
	int Clan;                 // +0x7B
	unsigned unknown_int_7F;  // +0x7F
	unsigned char unknown_byte_83;  // +0x83
	unsigned char unknown_byte_84;  // +0x84
};
#pragma pack(pop)
static_assert(sizeof(NodeNameType) == 0x85);
static_assert(offsetof(NodeNameType, Country) == 0x4B);
static_assert(offsetof(NodeNameType, InitialTeam) == 0x67);
static_assert(offsetof(NodeNameType, SpectatorFlag) == 0x6B);
