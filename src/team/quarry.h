#pragma once

// (?) The YRpp ThreatType bits that stand for a YRpp QuarryType, the
// argument of the attack and chronoshift script steps (and of
// HouseClass::PickTargetByType): Buildings (2) 0x20, Harvesters (3) 0x40,
// Infantry (4) 0x08, Vehicles (5) 0x10, Factories (6) 0x1000, Defenses (7)
// 0x2000, Power (9) 0x800, OccupiableBuildings (10) 0x8000, TechBuildings
// (11) 0x10000; 0 for anything else, Anything (1) and Threats (8) among
// them. A __fastcall (the quarry in ECX). Named by behavior.
unsigned QuarryToThreat(int quarry);

// (?) The names of the twelve quarries, in QuarryType order: "N/A",
// "Anything", "Buildings - any", "Harvesters", "Infantry", "Vehicles -
// any", "Factories", "Base Defenses", "Base Threats", "Power Facilities",
// "Occupiable Buildings Only", "Tech Buildings Only". The table at
// 0x7F0248. Named by behavior.
extern char const * const QuarryNames[12];

// (?) The quarry named `name` (case ignored, _stricmp): the index of the
// first of QuarryNames that matches, 0 (N/A) when none does. A __fastcall
// (the name in ECX). No caller in the executable. Named by behavior.
int QuarryFromName(char const * name);

// (?) The name of quarry `quarry`: QuarryNames[quarry], the index not
// checked. A __fastcall (the quarry in ECX); no caller in the executable.
// Named by behavior.
char const * QuarryToName(int quarry);
