#pragma once

// Not a game function: the community libraries (docs/LIBRARIES.md).
//
// A library reproduces what one series of a community extension added to
// the game (its INI tags, its changes to the game's own behavior), written
// from that extension's documentation, never its code. Libraries are chosen
// per game at start-up; with none chosen OpenYR is the executable.
//
// The game's code reaches a library only at extension points:
//
//     if constexpr (Library::Points) {
//         // LIBRARY Alpha1 <name>: what the extension does here.
//         ...
//     }
//     ... the executable's own path ...
//
// Library::Points is on in OpenYR's builds; the VC6 copy (tools/vc6) takes
// it as off, as it does Fixes::Enabled, so the extension points never reach
// the byte comparison. Configure with -DOPENYR_LIBRARIES=OFF to build
// without them.

#ifndef OPENYR_LIBRARIES
#define OPENYR_LIBRARIES 1
#endif

class AnimTypeClass;
class BulletTypeClass;
class TerrainTypeClass;
class CCINIClass;
class INIClass;
class InfantryTypeClass;
class ParticleSystemTypeClass;
class ParticleTypeClass;
class SuperWeaponTypeClass;
class TechnoTypeClass;
class UnitTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {

inline constexpr bool Points = OPENYR_LIBRARIES != 0;

// The libraries, named by family (a Greek letter per extension family, in
// the order the community made them) and series. docs/LIBRARIES.md maps
// each to the extension releases it reproduces.
enum class Id : int {
	Alpha1, // RockPatch 1.00 to 1.04c (RP-1)
	Alpha2, // RockPatch 1.05 to 1.05c (RP-2)
	Alpha3, // RockPatch 1.06 (RP-3)
	Alpha4, // RockPatch 1.07 to 1.07b (RP-4)
	Alpha5, // RockPatch 1.08 (RP-5)
	Alpha6, // RockPatch 1.08 SE (RP-6)
	Alpha7, // RockPatch CE, 1.09 and the CE74 branch (RP-7)
	Alpha8, // RockPatch 1.10 (RP-8)
	Beta1, // NPatch 1.00 (NP-1)
	Beta2, // NPatch SE #0020 to #0022 (NP-2)
	Beta3, // NPatch AE #0011 (NP-3)
	Beta4, // NPatch SE #0022 Extended #173 (NPExt on SE)
	Beta5, // NPatch AE #0011 Extended #175 (NPExt on AE)
	Beta6, // NPSE 2.0 #208
	Gamma1, // Ares 0.1 to 0.1p1 (A1)
	Gamma2, // Ares 0.2 to 0.2p2 (A2)
	Gamma3, // Ares 0.3 (A3)
	Gamma4, // Ares 0.4 (A4)
	Gamma5, // Ares 0.5 (A5)
	Gamma6, // Ares 0.6 to 0.8 (A6)
	Gamma7, // Ares 0.9 to 0.B (A7)
	Gamma8, // Ares 0.C to 0.Cp1 (A8)
	Gamma9, // Ares 0.D to 0.Dp1 (A9)
	Gamma10, // Ares 0.E to 1.0p1 (A10)
	Gamma11, // Ares 2.0 to 2.0p1 (A11)
	Gamma12, // Ares 3.0 to 3.0p1 (A12)
	Gamma12A, // Ares 3.0p1 as Antares rebuilds it (A12 with its changelog's fixes)
	Delta1, // Phobos 0.1 to 0.1.1 (P1)
	Delta2, // Phobos 0.2 to 0.2.2.2 (P2)
	Delta3, // Phobos 0.3 to 0.3.0.1 (P3)
	Delta4, // Phobos 0.4 to 0.4.0.1 (P4)
	Delta5, // Phobos 0.4.0.2 (P5)
	Delta6, // Phobos 0.5 (P6)
	LiveRules, // YR OS's own: rules read again during a game (live modding)
	Performance, // YR OS's own, from Udo's Revenge: 21 speeds, paced drawing
	Count
};

// Whether `id` is chosen for this game.
bool Active(Id id);

// Whether any library is chosen.
bool Any();

// Chooses `id` (again: no change). The order of choosing is kept: a later
// library's change wins where two change the same thing. A family has one
// series at a time: choosing another series of a family chosen replaces
// it where it stood.
void Select(Id id);

// The RockPatch series chosen (1 for Alpha1, 2 for Alpha2, 3 for Alpha3,
// 4 for Alpha4, 5 for Alpha5, 6 for Alpha6, 7 for Alpha7, 8 for Alpha8), 0 for none. A series has every change of the series
// before it that it kept; each change asks for the series it lived in.
// NPatch carried RockPatch 1.10 on: with a Beta series chosen it is 8 (an
// Alpha series chosen with it gives way).
int Alpha_Series();

// The NPatch series chosen (1 for Beta1, 2 for Beta2, 3 for Beta3, 4 for
// Beta4, 5 for Beta5, 6 for Beta6), 0 for none. Not a line: Beta 4 (NPExt
// on SE) and Beta 6 (NPSE 2.0) have no Beta 3 change (Beta3::In_Series).
int Beta_Series();

// The Ares series chosen (1 for Gamma1, 2 for Gamma2, 3 for Gamma3, 4 for
// Gamma4, 5 for Gamma5, 6 for Gamma6, 7 for Gamma7, 8 for Gamma8, 9 for Gamma9, 10 for Gamma10, 11 for Gamma11, 12 for Gamma12 and Gamma12A), 0 for
// none. A
// series has every change of the series before it that it kept. Ares
// carries no RockPatch or NPatch change: a Gamma series sets neither of
// theirs.
int Gamma_Series();

// The Phobos series chosen (1 for Delta1, 2 for Delta2, 3 for Delta3, 4 for Delta4, 5 for Delta5, 6 for Delta6), 0 for none. Phobos is a family
// of its own: it is chosen beside a Gamma (Ares) series or alone, and sets
// no change of another family.
int Delta_Series();

// A decimal as the Phobos libraries' own readers take it ("0.5", the number
// of "50%"): with Delta 3 (0.3.0.1 fixed its parsing "to match the game")
// as INIClass::ReadDouble scans one, a float (single precision); before
// it at double precision (strtod). `end` (may be null) gets where the
// number's text stopped.
double Delta_Number(char const * text, char ** end);

// Chooses none (the executable's behavior throughout).
void Clear();

// EventQueue::Add finding `queue` full: whether a library made room
// (Performance UnitLimit=, Delta 6's order limit), so the event goes in.
bool Out_List_Full(void const * queue);

// The library a name gives (`Alpha1`, any letter case), or Id::Count for
// none.
Id Find(char const * name);

// The library's name (`Alpha1`).
char const * Name(Id id);

// The libraries a command line names: every `-LIBRARY=<name>` argument, in
// order. Other arguments are left to the game. Unknown names do nothing.
void Select_From_Command_Line(int argc, char const * const * argv);

// The libraries a manifest in the game folder names: `[Libraries]` with
// `1=<name>`, `2=<name>` and so on, in that order. A missing file or
// section chooses none. Answers whether the file was read.
bool Select_From_Manifest(char const * path);

// The manifest's name in the game folder.
inline constexpr char const * ManifestName = "openyr-libraries.ini";

// After RulesClass::Read_General: every chosen library reads its own
// [General] keys from the same INI.
void Read_General(CCINIClass * ini);

// At the end of WeaponTypeClass::LoadFromINI: every chosen library reads
// its own keys of that weapon.
void Read_Weapon_Type(WeaponTypeClass * weapon, INIClass * ini);

// At the end of SuperWeaponTypeClass::LoadFromINI: every chosen library
// reads its own keys of that superweapon.
void Read_Super_Weapon_Type(SuperWeaponTypeClass * type, INIClass * ini);

// At the end of InfantryTypeClass::LoadFromINI: every chosen library
// reads its own keys of that infantry type.
void Read_Infantry_Type(InfantryTypeClass * type, INIClass * ini);

// In UnitTypeClass::LoadFromINI, before the IFV's turret keys: every
// chosen library reads its own keys of that vehicle type.
void Read_Unit_Type(UnitTypeClass * type, INIClass * ini);

// At the end of AnimTypeClass::LoadFromINI (the art INI): every chosen
// library reads its own keys of that animation.
void Read_Anim_Type(AnimTypeClass * type, INIClass * ini);

// At the end of WarheadTypeClass::LoadFromINI: every chosen library
// reads its own keys of that warhead.
void Read_Warhead_Type(WarheadTypeClass * warhead, INIClass * ini);

// [Projectile] keys of the chosen libraries (BulletTypeClass::LoadFromINI).
void Read_Bullet_Type(BulletTypeClass * type, INIClass * ini);

// [TerrainType] keys of the chosen libraries (TerrainTypeClass::LoadFromINI).
void Read_Terrain_Type(TerrainTypeClass * type, INIClass * ini);

// At the end of ParticleTypeClass::LoadFromINI: every chosen library's
// own keys of that particle type.
void Read_Particle_Type(ParticleTypeClass * type, INIClass * ini);

// At the end of ParticleSystemTypeClass::LoadFromINI: the same for a
// particle system type.
void Read_Particle_System_Type(ParticleSystemTypeClass * type, INIClass * ini);

// At the end of TechnoTypeClass::LoadFromINI (every kind's loader calls
// it): every chosen library reads its own keys of that type.
void Read_Techno_Type(TechnoTypeClass * type, INIClass * ini);
// At start-up, after the libraries are chosen (the game folder is the
// current one): every chosen library's own command-line switches.
void Start_Up(int argc, char const * const * argv);

} // namespace Library
