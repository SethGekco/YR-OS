#pragma once

class CCINIClass;

// The orders an object can carry out (YRpp Mission). The value indexes
// MissionControlClass::Array and the name table at 0x816CAC.
enum class Mission : int
{
	None = -1,
	Sleep = 0,
	Attack = 1,
	Move = 2,
	QMove = 3,
	Retreat = 4,
	Guard = 5,
	Sticky = 6,
	Enter = 7,
	Capture = 8,
	Eaten = 9,
	Harvest = 10,
	Area_Guard = 11,
	Return = 12,
	Stop = 13,
	Ambush = 14,
	Hunt = 15,
	Unload = 16,
	Sabotage = 17,
	Construction = 18,
	Selling = 19,
	Repair = 20,
	Rescue = 21,
	Missile = 22,
	Harmless = 23,
	Open = 24,
	Patrol = 25,
	ParadropApproach = 26,
	ParadropOverfly = 27,
	Wait = 28,
	AttackMove = 29,
	SpyplaneApproach = 30,
	SpyplaneOverfly = 31,
	Count = 32,
};

// The behavior flags of one mission, read from its section ([Sleep],
// [Attack], ...) of rulesmd.ini (YRpp MissionClass.h). 0x20 bytes; the 32
// of them live in the static Array. Converted from gamemd 0x5B3700-0x5B3910.
class MissionControlClass
{
public:
	static int const Count = 32;

	// One entry per Mission.
	static MissionControlClass Array[Count];  // 0xA8E3A8

	// The mission names the executable carries ("Sleep", "Attack", ...,
	// "Spyplane Overfly"); the section names and what FindIndex matches.
	static char const * const Names[Count];   // 0x816CAC

	// The Mission whose name matches (ASCII case ignored), or -1; a null
	// name gives -1.
	static int FindIndex(char const * name);

	// (?) The name of a mission, "<none>" for -1; a __fastcall free function
	// of this file in the executable (the mission in ECX). Named by
	// behavior; the index is not checked otherwise.
	static char const * GetNameOf(Mission mission);

	// Not recruitable, no threat, zombie or paralyzed; retaliates and
	// scatters; both rates 0.016; ArrayIndex -1.
	MissionControlClass();

	// The name of this entry's mission, "<none>" while ArrayIndex is -1.
	char const * GetName() const;

	// Reads the flags and rates from the section named after the mission
	// (each flag keeps its value as the default); false when the section
	// is absent. An AARate that reads as zero takes Rate's value.
	bool LoadFromINI(CCINIClass * ini);

	int ArrayIndex;    // +0x00  the Mission this entry describes; -1 until assigned
	bool NoThreat;     // +0x04
	bool Zombie;       // +0x05
	bool Recruitable;  // +0x06
	bool Paralyzed;    // +0x07
	bool Retaliate;    // +0x08
	bool Scatter;      // +0x09
	double Rate;       // +0x10
	double AARate;     // +0x18
};
static_assert(sizeof(MissionControlClass) == 0x20);
