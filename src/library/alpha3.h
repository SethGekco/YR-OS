#pragma once

// Not a game function: library Alpha 3, RockPatch 1.06 (series RP-3;
// docs/LIBRARIES.md), what the series added to Alpha 2's changes
// (src/library/alpha2.h, which it kept). Written from RockPatch's own 1.06
// help pages (feat.htm lists the version of each change).

class BuildingTypeClass;
class CCINIClass;
class InfantryTypeClass;

namespace Library {
namespace Alpha3 {

// The fourth side's AI (1.06, "fully functional new side AI"): gamemd
// gives the AI's base defences, their per-difficulty counts, a building's
// crew and its survivor divisor for sides 0 to 2 only (side 3 takes the
// third side's defences, no defence count, the Technician and no
// survivors). The series reads, from the rules, [General]
// FourthBaseDefenseCounts= (three numbers), FourthCrew= (an infantry type),
// FourthSurvivorDivisor= (a number) and [AI] FourthBaseDefenses= (building
// types). The help: the divisor "is only known to allow one survivor",
// and FourthCrew "works, but see note at survivor divisor". Modelled: a
// fourth side's building gives one survivor when FourthSurvivorDivisor is
// above 0; a key not given leaves gamemd's choice. A later read without a
// key keeps it. Kept by name (resolved when asked).
void Read_General(CCINIClass * ini);

// Whether the fourth side's keys answer for `side` (series 3 or later, side
// 3, the key given). Base_Defense_Count: the number for the difficulty, 0
// past the list. Crew: the type, null when not given or not a type.
// Survivors: the number of survivors (one), -1 when the key does not
// answer. Base_Defense: the list's `index`th type, null past it or for a
// name that is no type; Base_Defense_Count_Of the list's length, -1 when
// the key does not answer.
bool Fourth_Counts_Answer(int side);
int Fourth_Base_Defense_Count(int difficulty);
InfantryTypeClass * Fourth_Crew(int side);
int Fourth_Survivors(int side);
int Fourth_Base_Defenses(int side);
BuildingTypeClass * Fourth_Base_Defense(int index);

// The library's state back to none (Library::Clear).
void Reset();

} // namespace Alpha3
} // namespace Library
