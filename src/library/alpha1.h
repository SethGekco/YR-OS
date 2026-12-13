#pragma once

#include "runtime/vectorclass.h"

// Not a game function: library Alpha 1, RockPatch 1.00 to 1.04c (series
// RP-1; docs/LIBRARIES.md). Written from RockPatch's own help pages. Its
// changes are the later series' too while they kept them (Alpha 2 kept
// all, the spy plane's keys respelt): each asks Library::Alpha_Series().

class AnimTypeClass;
class BSurface;
class CCINIClass;
class ColorScheme;
class INIClass;
class InfantryTypeClass;
class SuperWeaponTypeClass;
class WeaponTypeClass;
struct ColorStruct;

namespace Library {
namespace Alpha1 {

// What the library reads from [General].
struct GeneralSettings
{
	// LoadSpecialYuriUI= (1.01): Yuri's side loads its own sidebar
	// archives (SIDEC03.MIX) where the executable gives it the Soviets'
	// (SIDEC02.MIX). The help: the archive must exist to play as Yuri,
	// and holds Yuri's own sidebar files (BKGDLGY.SHP, BKGDMDY.SHP,
	// BKGDSMY.SHP, RADARY.SHP, UIBKGDY.PAL, RADARYURI.PAL), the names the
	// executable already loads for Yuri.
	bool LoadSpecialYuriUI = false;

	// Spyplane= and SpyplanesNum= (1.04; Alpha 2 reads SpyPlane= and
	// SpyPlanesNum=, the 1.05 spelling): the spy plane superweapon's
	// aircraft type (the executable's SPYP) and how many come (-1, the
	// default: the executable's one for each entry of the Allied paradrop
	// list).
	char Spyplane[32] = "SPYP";
	int SpyplanesNum = -1;

	// NewPlayableCountries= (1.02): how many countries Random picks past
	// the executable's ten (negative: fewer).
	int NewPlayableCountries = 0;
};

extern GeneralSettings General;

// Reads the keys above from [General] (the defaults when absent), the
// lists [NewInfDeaths] and [NewInfMutations] (a list whose section is
// absent stays as it was) and [MenuColors]. After the rules' [Animations].
//
// [MenuColors] (1.04): `1=` to `8=`, "r,g,b", the colours of the player
// colour boxes and lists (gold, red, blue, green, orange, sky blue, purple,
// pink: GDlgSupp::ColorValues); a missing key keeps its colour. Gray, the
// ninth, stays. Not read with Beta 2 (NPatch SE: "MenuColors system was
// deprecated").
//
// [SpecialColors] (1.03): `n=r,g,b`, colours a weapon names by number.
void Read_General(CCINIClass * ini);

// [NewInfDeaths] and [NewInfMutations] (1.00): `n=<animation>` lines, the
// animations declared in [Animations]. A warhead's InfDeath 100 + n plays
// [NewInfDeaths] n as the soldier's death, as InfDeath 3 plays
// InfantryExplode (the soldier goes). InfDeath 10 + n, n from 1 to 89
// (11 to 99), makes [NewInfMutations] n the mutant, as InfDeath 9 makes
// InfantryMutate (the animation's MakeInfantry picks the AnimToInfantry
// entry it becomes). InfDeath 10 stays InfantryBrute (1.01b). Null for
// none: the library not chosen, another number, or no such entry.
AnimTypeClass * New_Infantry_Death(int infDeath);
AnimTypeClass * New_Infantry_Mutation(int infDeath);

// "Have infinite extra palettes for buildings, infantry and animations"
// (1.03, the 1.07 help's feat.htm): true in the series, when the
// executable's limit of one techno palette scheme (a second art
// Palette= name ends the game as TechnoTypeClass::Load reads it: "You
// have violated the limit of having only one extra building palette")
// is not kept. A building's animations take its palette, so they are
// covered with it.
bool Unlimited_Palettes();

// Colour `index` (0 to 7) of the player colour boxes and lists put in as
// [MenuColors] puts it (Beta 2's drop-down colours), kept for Reset to
// put back.
void Put_Menu_Color(int index, int value);

// Whether Yuri's side keeps its own side number for its archives: the
// library is chosen and LoadSpecialYuriUI is on (with Beta 1,
// [UISettings] UseSpecialThirdUI instead).
bool Special_Yuri_UI();

// A weapon's UseSpecialColor= (1.03): the number of its colour in
// [SpecialColors], 0 (the default) for the executable's; kept by the
// weapon's ID.
void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini);

// Type=NewParaDrop (1.04b): a superweapon that drops its own infantry
// (ParaDropInf=, ParaDropNum=, the two lists of one length) from its own
// plane (ParaDropPlane=, PDPLANE by default) as the American paradrop
// does, with its ready line. The executable reads the type as none (-1),
// so its AI never fires one (the help's AI targeting is 1.06), and the
// click fires the first superweapon of its Action= as for any other.
struct ParaDropClone
{
	char ID[0x18 + 1];
	DynamicVectorClass<InfantryTypeClass *> Infantry;
	DynamicVectorClass<int> Numbers;
	char Plane[0x18 + 1];
};

// The superweapon's Type=NewParaDrop and its lists, kept by its ID (a
// later INI's Type= of another kind ends the clone; a key missing keeps
// its value).
void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini);

// The superweapon's clone: null without the library or for another type.
ParaDropClone const * Para_Drop_Clone(SuperWeaponTypeClass const * type);

// The colour of a RadBeam a weapon fires (IsRadBeam=yes): its
// [SpecialColors] colour. False (the executable's colour) without the
// library or in series 4 (1.07 removed the system and its keys), for
// UseSpecialColor 0 or a number the list does not have.
bool Special_Color(WeaponTypeClass const * weapon, ColorStruct * color);

// More playable countries (1.02). With the library chosen, a country past
// the executable's ten ([Countries] index 10 on, Multiplay=yes, a UIName)
// is offered and chosen as the ten are; its files and texts are named by
// its index n: the flag cn_flag.pcx, the loading screen cn_ls.shp with
// the palette cn_ls.pal, the texts Name:Countryn, Name:CountrynSW (its
// special unit), LoadBrief:Countryn and STT:Countryn (the status line).
// The countries must come before the unplayable ones (GDI, Nod, Neutral
// and Special stay last).
bool More_Countries();

// The last country Random picks: 9 + NewPlayableCountries (0 at least)
// with the library, 9 (the executable's) without.
int Last_Random_Country();

// A new country's flag (cn_flag.pcx), loaded on first use; null for a
// missing file.
BSurface * Country_Flag(int country);

// Desert and Urban random maps (1.01): the random map dialog offers the
// first four theaters (temperate, snow, urban, desert) with the library,
// the executable's two without.
int Random_Map_Theaters();

// [Colors] ThirdLoad= (1.04): the loading screen's text colour for side 2
// (Yuri), where the executable uses SovietLoad. The rules make a colour
// scheme of every [Colors] key, so the key needs nothing of its own; this
// answers the one-shade scheme "ThirdLoad" for side 2 with the library
// chosen, null otherwise or without one (SovietLoad then, as the
// executable).
ColorScheme * Third_Load_Scheme(int side);

// The command line (1.04): `-LOG` (any letter case, anywhere in an
// argument, as the game reads its later switches) writes the game's debug
// prints to DEBUG.txt in the game folder, made new each run; the release
// executable prints nothing. A log a tool already installed
// (Debug::LogSink, OPENYR_LOG) is left.
void Start_Up(int argc, char const * const * argv);

// Whether this library's DEBUG.txt is being written.
bool Logging();

// Back to the defaults (a new game, a test); the log closed.
void Reset();

} // namespace Alpha1
} // namespace Library
