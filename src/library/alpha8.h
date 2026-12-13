#pragma once

// Library Alpha 8: RockPatch 1.10 (RP-8, the last RockPatch; MDK and its
// "Update 2"), as its help (RockPatch_1.10_MDK_Update_2/RockPatch_chm)
// describes it. Every change of Alpha 7 stays but the ones 1.10 dropped
// (SovietAdvancedPower, FourthPowerPlant, HideSelectCampaignsBtn);
// docs/LIBRARIES.md lists what each reproduces and how. Not game
// functions.

class BuildingTypeClass;
class CCINIClass;
class HouseClass;

namespace Library {
namespace Alpha8 {

// True in series 8.
bool In_Series();

// The side sections' keys (Using_the_new_AI_PS.htm; [GDI], [Nod],
// [ThirdSide], [FourthSide] ..., each side's [Sides] name), read with the
// rules' [General] (the sides are read before it; a later read without a
// key keeps it): PowerPlant=, PowerPlants= and Hunter= (the Hunter Seeker
// superweapon's unit).
void Read_General(CCINIClass * ini);

// The AI's power plant when it is short of power (HouseClass's base
// construction; "When AI needs more power, engine will try to select
// random power plant from PowerPlants list ... but only if AI can build
// it"): one of the side's PowerPlants= the house can build, picked with
// the game's random numbers; else the side's PowerPlant=; else `plant`,
// gamemd's choice, for the first three sides and the third side's
// (ThirdPowerPlant) for the others ("All other sides use ThirdPowerPlant
// as default power plant"). `plant` before series 8.
BuildingTypeClass * Ai_Power_Plant(HouseClass * house, BuildingTypeClass * plant);

// The side's Hunter= name, empty when none (the side's index).
char const * Hunter_Name(int side);

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha8
} // namespace Library
