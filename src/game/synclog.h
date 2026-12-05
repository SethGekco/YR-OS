#pragma once

// The multiplayer sync log (wave 17a): what Game::LogFrameCRC keeps of a
// frame while EnableMPSyncDebug is set, for the out-of-sync dump that
// writes it out (EventClass::Print_CRCs_All_Players, 0x6516F0, wave 18a). The record layouts are the executable's (named by behavior;
// YRpp declares none of them); the frame record holds pointers, so its
// offsets are the executable's 32-bit ones (documentation on the host).

// One techno of the frame: 0x68 bytes.
struct SyncLogTechno
{
	int Coords;                 // +0x00  X / 10 plus Y / 10 times 0x10000
	int TypeIndex;              // +0x04  the type's ArrayIndex (+0xDF8)
	char TypeID[0x17];          // +0x08  the type's ID, at most 23 characters
	char TypeIDEnd;             // +0x1F  0
	unsigned char House;        // +0x20  the owner's ArrayIndex
	int TargetID;               // +0x24  see Game::LogFrameCRC
	char TargetKind[0x17];      // +0x28  the target's RTTI name
	char TargetKindEnd;         // +0x3F  0
	int DestinationID;          // +0x40  as TargetID (0 for a building)
	char DestinationKind[0x17]; // +0x44
	char DestinationKindEnd;    // +0x5B  0
	int SpeedAccum;             // +0x5C  a vehicle's locomotor's Get_Speed_Accum
	short TrackNumber;          // +0x60  ... Get_Track_Number
	short TrackIndex;           // +0x62  ... Get_Track_Index
	unsigned char Facing;       // +0x64  the body's facing in 256 steps
	unsigned char TurretFacing; // +0x65  a vehicle's turret's
	unsigned char Mission;      // +0x66  the current mission
	unsigned char Speed;        // +0x67  a foot's SpeedPercentage times 256
};
static_assert(sizeof(SyncLogTechno) == 0x68);

// One object of a display layer or of the logic list: 0x28 bytes.
struct SyncLogObject
{
	int Coords;           // +0x00  as SyncLogTechno's
	int TypeIndex;        // +0x04  the type's slot 16 answer; -1 for a wave or building light
	char TypeID[0x17];    // +0x08
	char TypeIDEnd;       // +0x1F  0
	unsigned char House;  // +0x20  the owning house's ArrayIndex, 0xFF for none
	unsigned char Unused21[3]; // +0x21  not written
	short Kind;           // +0x24  WhatAmI
};
static_assert(sizeof(SyncLogObject) == 0x28);

// One player of the frame: 0x5C bytes.
struct SyncLogHouse
{
	char Name[0x14];        // +0x00  the lobby name, or Neutral's / Special's country ID
	char IsHuman;           // +0x14  HouseClass::IsHumanPlayer
	char ColorScheme[0x1F]; // +0x15  the colour scheme's ID
	char ColorSchemeEnd;    // +0x34  0
	int Index;              // +0x38  the house's index; -1 for no house
	char Country[0x1F];     // +0x3C  the country's ID
	char CountryEnd;        // +0x5B  0
};
static_assert(sizeof(SyncLogHouse) == 0x5C);

// One frame: 0x33C bytes in the executable. The initializer of SyncLog
// (0x646E10) builds each record in line: the counts and the record
// pointers 0 (TechnoCount, Technos, the five layers, LogicCount, Logic),
// no buffer, a buffer size of 128 KB; the rest as the memory held it (zero
// for the static records: the default member initializers below are those
// stores, the other words are left out of them).
struct SyncLogFrame
{
	// (?) The record built (0x646C90, a __thiscall; the initializer of
	// SyncLog has it in line): the stores of the default member
	// initializers below. Named by behavior.
	SyncLogFrame();

	// (?) The record's buffer freed when it has one (0x646CE0; operator
	// delete 0x7C8B3D, the pointer not cleared). The exit routine of
	// SyncLog (0x646E60) runs it in line on each record, the last first.
	~SyncLogFrame();

	unsigned CRC;                // +0x00  EventClass::CurrentFrameCRC
	int Random;                  // +0x04  a draw of the scenario's randomizer
	int Frame;                   // +0x08  Unsorted::CurrentFrame
	SyncLogHouse Houses[8];      // +0x0C
	int TechnoCount = 0;         // +0x2EC  the technos logged
	int InfantryCount;           // +0x2F0
	int UnitCount;               // +0x2F4
	int AircraftCount;           // +0x2F8
	int BuildingCount;           // +0x2FC
	SyncLogTechno * Technos = nullptr; // +0x300  in the buffer: infantry, units, aircraft, buildings
	int LayerCounts[5] = {};     // +0x304
	SyncLogObject * Layers[5] = {}; // +0x318  in the buffer, after the technos
	int LogicCount = 0;          // +0x32C
	SyncLogObject * Logic = nullptr; // +0x330  in the buffer, after the layers
	unsigned char * Buffer = nullptr; // +0x334  operator new
	unsigned BufferSize = 0x20000; // +0x338
};

namespace Game {

// YRpp Game::EnableMPSyncDebug (Unsorted.h): each frame's sync log is kept
// while it is set.
extern bool EnableMPSyncDebug; // 0xB04880

// (?) The scenario randomizer's draw of a frame that is not logged (the
// draw a logged frame keeps in its record). Named by behavior.
extern int FrameRandom; // 0xAFA26C

// (?) The sync logs, one per frame slot. Named by behavior.
extern SyncLogFrame SyncLog[256]; // 0xAC6660

// The sync log of frame slot `slot` (a __fastcall, the slot in ECX). While
// EnableMPSyncDebug is clear only the scenario's randomizer is drawn from
// (into FrameRandom). Otherwise the record of SyncLog[slot] gets the frame's
// CRC, the draw and the frame number; then the eight player lines: for a
// house that exists, its lobby name (the last NodeNameType of that house
// index, as at most 20 characters of WideToCharRing), else for the Neutral
// and Special countries the country's ID, whether a human plays it, its
// colour scheme's ID and its country's (the country index's) ID, at most 31
// characters each; every line gets the house's index or -1. The buffer
// grows (to the room the technos and objects need plus 1 KB, rounded up to
// 64 KB; the old one freed) when too small. Into it go a record per
// infantry, vehicle, aircraft and building (in that order), then one per
// object of each of the five display layers and of the logic list, skipping
// animations whose Fetch_ID is -2. Where a techno record leaves a field
// (an infantry or aircraft has no turret facing nor locomotor words, a
// building none of those nor a speed; its destination is written as none),
// the buffer keeps what it held.
void LogFrameCRC(int slot);

// YRpp Game::ComputeFrameCRC (a __fastcall without arguments): the frame's
// sync check value into EventClass::CurrentFrameCRC, from 0, each step the
// value rotated left by one bit and a term added (wrapping): per infantry
// its place (X / 10 plus Y / 10 times 0x10000, toward zero) plus its body's
// facing in 256 steps (((Raw >> 7) + 1) >> 1, a byte); per vehicle the
// place plus the body's and the turret's facings; per building the place
// plus the body's facing (no aircraft); per house its MapIsClear byte; per
// object of the five display layers and then of the logic list the place
// plus its kind (WhatAmI), animations whose Fetch_ID is -2 skipped; then a
// draw of the scenario's randomizer. The lists' counts are read anew each
// round. Last LogFrameCRC for the frame's slot, CurrentFrame % 256 (C's
// remainder: a negative frame, which the game never has, would give a
// negative slot).
void ComputeFrameCRC();

} // namespace Game
