#pragma once

// (?) The YRpp ThreatType bits that stand for a YRpp QuarryType, the
// argument of the attack and chronoshift script steps (and of
// HouseClass::PickTargetByType): Buildings (2) 0x20, Harvesters (3) 0x40,
// Infantry (4) 0x08, Vehicles (5) 0x10, Factories (6) 0x1000, Defenses (7)
// 0x2000, Power (9) 0x800, OccupiableBuildings (10) 0x8000, TechBuildings
// (11) 0x10000; 0 for anything else, Anything (1) and Threats (8) among
// them. A __fastcall (the quarry in ECX). Named by behavior.
unsigned QuarryToThreat(int quarry);
