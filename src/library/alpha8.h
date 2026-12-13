#pragma once

// Library Alpha 8: RockPatch 1.10 (RP-8, the last RockPatch; MDK and its
// "Update 2"), as its help (RockPatch_1.10_MDK_Update_2/RockPatch_chm)
// describes it. Every change of Alpha 7 stays but the ones 1.10 dropped
// (SovietAdvancedPower, FourthPowerPlant, HideSelectCampaignsBtn);
// docs/LIBRARIES.md lists what each reproduces and how. Not game
// functions.

#include "runtime/vectorclass.h"

class BSurface;
class BuildingTypeClass;
class CCINIClass;
class ConvertClass;
class HouseClass;
class INIClass;
class TechnoTypeClass;
struct SHPStruct;
class WarheadTypeClass;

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

// The fourth side's own UI (Adding_a_new_Side.htm, "The UI of fourth
// side"; alpha8ui.cpp): in series 8 side 3 (the fourth [Sides] entry) no
// longer shows the third side's (Yuri's) score screens, score bars and
// message dialog but its own, unless [Maximums] _StillUseYuriUI=true
// ("Third side(Yuri) UI will be used, as in previous versions"). Its
// sidebar was already its own, SIDEC04.MIX, which gamemd loads by number.
bool Fourth_Ui(int side);
// [Maximums] _StillUseYuriUI=, with the rules' [General] (Read_General).
void Read_Maximums(CCINIClass * ini);
// The single-player score screen's shapes for `piece` 0 (the background,
// S04SCRBK.SHP), 1 (the animation the Continue button starts, S04SCRT.SHP)
// and 2 (the idle animation, S04SCRA.SHP), one name at every size (the
// executable has a small and a medium one a side), and its palette
// (S04SCORE.PAL); the multiplayer score screen's background (MP04SCRN.SHP)
// and palette (MP04SCRN.PAL). Null when side `side` keeps gamemd's.
char const * Score_Shape_Name(int side, int piece);
char const * Score_Palette_Name(int side);
char const * End_Score_Shape_Name(int side);
char const * End_Score_Palette_Name(int side);
// The multiplayer score screen's bars, MP04SCRN01.PCX to MP04SCRN10.PCX
// (the help's "MP04SCRNyy.PCX ... yy from 01 to 10", gamemd's being
// mpyscrnlbar01.pcx and on): read with the shell's pictures in series 8
// (LoadPCXFiles; one missing is skipped), and bar `bar` (0 to 9) for side
// `side`, null when there is none or the side keeps gamemd's (which has
// no bars for a fourth side).
void Load_Fourth_Bars();
BSurface * Fourth_Bar(int side, int bar);
// PUDLGBK04.SHP with DIALOG04.PAL, the message dialog's background (saving,
// leaving the game): read with the executable's dialog art in series 8
// and released with it; for side `side`, true with them (null when not
// read) when the side shows its own, false (both left alone) otherwise.
void Load_Dialog_Art();
void Release_Dialog_Art();
bool Fourth_Dialog(int side, SHPStruct *& shape, ConvertClass *& convert);

// Armor types (Add_new_armor_type.htm; alpha8armor.cpp): [ArmorTypes]
// names (a section's values in order, "start the list from one and
// shouldn't skip the numbers" being the modder's part), read with the
// rules' [General] (a later read without the section keeps them, one with
// it replaces them), are armor types 11 and on; "Only up to 96 different
// armor types supported, including original 11 types" (the rest are not
// read); "Maximum length of armor type name is 32 chars" (longer ones are
// cut); "Name of armor type is not case-sensitive" (the eleven are found
// first; an unknown name is "none", 0, as gamemd has it).
int const Max_Armors = 96;
int const Armor_Name_Length = 32;
void Read_Armor_Types(CCINIClass * ini);
// The armor type a name gives in series 8 past the eleven, -1 for none.
int Armor_Index(char const * name);
// A custom armor type's name, null for the eleven or none.
char const * Armor_Name(int armor);
// The armor types there are: 11, more in series 8 with [ArmorTypes].
int Armor_Count();
// A warhead's EVerses= ("Extended Verses"): its verses against armor 11
// and on, in order, read as Verses' pieces are (WarheadTypeClass::
// ReadVerse); the default and anything past the list is 100%; a later
// read without the key keeps them, a shorter list keeps the rest.
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
// The warhead's verse against `armor`: Verses for the eleven (and out of
// series 8, as the executable reads it), else its EVerses (100% past 96).
double Verse(WarheadTypeClass const * warhead, int armor);

// Prerequisites (New_Prerequisite_System.htm; alpha8prereq.cpp), read
// from any techno type's section (a later read without a key keeps it):
// - AlternatePrerequisite= (read as Prerequisite= is, generic names
//   included): "Player can build this unit, if he have all buildings from
//   Prerequisite= list OR have all buildings from AlternatePrerequisite=
//   list". HouseClass::CanBuild asks it where it asks Prerequisite= (for
//   a human's house: gamemd's AI houses skip that list there), each entry
//   met as gamemd meets one of Prerequisite=; the AI's
//   AllPrerequisitesAvailable asks it as it asks Prerequisite=.
// - NegativePrerequisite=: buildable only while the house has none of the
//   list ("haven't any building from NegativePrerequisite list"), asked
//   in the same two places.
// - RequiresTheater= (TEMPERATE, SNOW, URBAN, DESERT, NEWURBAN, LUNAR; an
//   unknown name sets none): only in a map of that theater.
// - RequiresStolenTech=[building type] with the building's
//   IsStolenTech=yes: only after one of the house's spies entered such a
//   building. Theater and stolen tech are asked of every house, beside
//   gamemd's RequiresStolen...Tech.
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
// CanBuild's questions: false when RequiresTheater= or
// RequiresStolenTech= stand against the house; true when one of
// NegativePrerequisite= is active (as a Prerequisite= entry is met);
// true when AlternatePrerequisite= is given and met.
bool Theater_And_Stolen_Tech(HouseClass const * house, TechnoTypeClass const * type);
bool Negative_Prerequisite(HouseClass * house, TechnoTypeClass const * type);
bool Alternate_Prerequisite(HouseClass * house, TechnoTypeClass const * type);
// AllPrerequisitesAvailable's: 0 when one of NegativePrerequisite= is
// among `buildings`, 1 when all of AlternatePrerequisite= are, -1 (the
// executable's answer) otherwise.
int Ai_Prerequisites(TechnoTypeClass const * type, DynamicVectorClass<BuildingTypeClass *> const & buildings, int count);
// A spy of house `spy` entering a building of type `type`: with
// IsStolenTech=yes the house has its technology and true ("This system
// have greater priority, than another spy-in-building logics": the
// building's other spy effects are not had; EVA_TechnologyStolen,
// EVA_BuildingInfiltrated and EVA_NewTechnologyAcquired are said as for
// gamemd's tech buildings); false otherwise. The thefts are forgotten
// when the house is deleted (and are not kept in a saved game: the
// library saves nothing).
bool Steal_Tech(BuildingTypeClass const * type, HouseClass const * spy);
bool Has_Stolen_Tech(HouseClass const * house, int building);
void Forget_House(HouseClass const * house);

// Forgets the keys read (Library::Clear).
void Reset();
void Reset_UI();
void Reset_Armors();
void Reset_Prerequisites();

} // namespace Alpha8
} // namespace Library
