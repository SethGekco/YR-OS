#pragma once

// Not a game function: library Alpha 3, RockPatch 1.06 (series RP-3;
// docs/LIBRARIES.md), what the series added to Alpha 2's changes
// (src/library/alpha2.h, which it kept). Written from RockPatch's own 1.06
// help pages (feat.htm lists the version of each change).

class AircraftClass;
class AnimTypeClass;
class BuildingTypeClass;
class CCINIClass;
class ConvertClass;
class HouseClass;
class INIClass;
class InfantryTypeClass;
class SuperClass;
class SuperWeaponTypeClass;
struct RectangleStruct;
struct SHPStruct;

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
// the key does not answer. With Beta 3 (NPatch AE: "Old Fourth side tags
// NO LONGER SUPPORTED") the counts, the crew and the defences are the side
// sections' for any side (Beta3::Counts_Answer and on) and Survivors
// answers -1 (Beta3::Survivors, which needs the building, is asked first).
bool Fourth_Counts_Answer(int side);
int Fourth_Base_Defense_Count(int side, int difficulty);
InfantryTypeClass * Fourth_Crew(int side);
int Fourth_Survivors(int side);
int Fourth_Base_Defenses(int side);
BuildingTypeClass * Fourth_Base_Defense(int side, int index);

// The superweapons' own keys (1.06), read at the end of LoadFromINI and
// kept by the type's ID (a later read without a key keeps it; a later
// Type= of another kind ends a clone). A clone's kind is none (-1), as
// Alpha 1's and Alpha 2's.
// - Type=NewSpyPlane (airstrike.htm): a clone of the spy plane. SpyPlane=
//   names its plane (the original's without it: [General] SpyPlane=, else
//   SPYP), SpyPlanesNum= how many come (the 1.06 page's example spells it
//   SptPlanesNum, the 1.07 help SpyPlanesNum; the original's number
//   without it). IsAirstrike=yes (no by default): "an airstrike plane can
//   only attack once, then it flies out"; modelled: each plane flies the
//   spy plane's way and, where the spy plane takes its picture (its first
//   weapon's Range from the target), fires its first weapon at the target
//   once instead, then flies out as the spy plane does (the help: with a
//   weapon Range below 2 the plane may fly out backwards).
// - Type=Fire (firesw.htm): "the building with EMPulseCannon=yes" fires
//   its Primary weapon at the target, any range. Modelled as the nuclear
//   missile finds its silo: the first building type with EMPulseCannon=yes
//   that has the clone as its SuperWeapon= or SuperWeapon2=; the house's
//   building of that type is told the target (the house's EMPTarget) and
//   fires as gamemd's pulse cannon does (Mission_Missile).
// - Type=Animation (animsw.htm): Animation= is played at the target (on
//   the ground, a bridge's top on a bridge; modelled).
// - AITargetingType= (aitargeting.htm: "a number from 1 to 13", an entry
//   of the stock [SuperWeaponTypes] list; 1 by default): the AI fires a
//   clone of any series (paradrops, Dominators and nuclear missiles too)
//   as HouseClass::AI_TryFireSW fires the kind of that number less one
//   (1 the nuclear missile's way, 6 the paradrop's, 8 the Psychic
//   Dominator's, 10 the Genetic Mutator's; the help: the numbers it does
//   not list do nothing or act as a listed one, as the switch's other
//   cases do: 3 the storm's way, 7, 9 and 12 the paradrop's, 11 the force
//   shield's; 2, 4, 5 and 13 nothing).
void Read_Super_Weapon_Type(SuperWeaponTypeClass const * type, INIClass * ini);
bool Is_Clone(SuperWeaponTypeClass const * type);
bool Is_Spy_Plane_Clone(SuperWeaponTypeClass const * type);
bool Is_Fire_Clone(SuperWeaponTypeClass const * type);
bool Is_Animation_Clone(SuperWeaponTypeClass const * type);
// A spy plane clone's plane (an aircraft type's index, -1 for none), its
// number of planes (`original` without the key) and whether they strike.
int Spy_Plane_Type(SuperWeaponTypeClass const * type);
int Spy_Planes_Num(SuperWeaponTypeClass const * type, int original);
bool Is_Airstrike(SuperWeaponTypeClass const * type);
// An animation clone's Animation= (null: none).
AnimTypeClass * Clone_Animation(SuperWeaponTypeClass const * type);
// The kind the AI fires `type` as (0 to 12), -1 when it does not fire it
// this way (not a clone, before series 3, or a number outside 1 to 13).
int AI_Kind(SuperWeaponTypeClass const * type);
// `house` fires `super` as HouseClass::AI_TryFireSW fires a ready
// superweapon of the kind `kind` (its switch; nothing for a kind it does
// not fire).
void AI_Fire_As(HouseClass * house, SuperClass * super, int kind);

// An airstrike's planes, tagged when sent until the plane is gone (not
// saved with a game: open). Airstrike_Strike: a tagged plane that has not
// fired fires its first weapon at its target; true for any tagged plane
// (it takes no picture).
void Tag_Airstrike(AircraftClass const * plane);
bool Airstrike_Strike(AircraftClass * plane);
void Untag_Airstrike(AircraftClass const * plane);

// The campaign menu (3rdbutton.htm, 1.06): "the buttons on the campaign
// selection screen have been moved", and with THIRDBUTTON.SHP found (on
// disk or in a mix; its palette THIRDBUTTON.PAL) a third button is shown:
// the Boot Camp button gamemd's menu code still serves (id 0x6EB: lit and
// its BootCampSelect sound on hover, the campaign TUT1 when clicked; not
// told of its frames, so its animation loops, as the help says), which
// gamemd's menu (dialog 0x94) no longer has. Modelled layout (dialog
// units on a screen under 800 wide, gamemd's fixed pixel places on one
// 800 wide or more; the help gives none): the three buttons one above the
// other (Allied, Soviet, the third) at gamemd's x, the two labels under
// their buttons, the difficulty slider and its labels at the bottom; one
// picture for both screen sizes. The art is read when the menu is first opened and
// kept until Reset.
// Dialog_Template: the template UI::GetResource gives for dialog `id`
// instead of `original` (null: the original), in series 3 for the
// campaign menu only. Third_Button_Shape/Drawer: the third button's
// picture and drawer for the owner-drawn control (null: gamemd's answer).
void const * Dialog_Template(int id, void const * original);
// The menu's fixed place of control `id` on a screen `renderWidth` wide
// (OwnerDraw::GetFixedControlRect, 800 or more), false: gamemd's answer.
bool Campaign_Control_Rect(int dialog, int id, int renderWidth, RectangleStruct * rect);
SHPStruct * Third_Button_Shape(int dialog, int id);
ConvertClass * Third_Button_Drawer(int dialog, int id);
// [General] ThirdCampaignButton= (1.08) or, in series 7, [UISettings]
// ShowThirdButton=: from 1.08 on the campaign menu changes only with it.
void Read_Campaign_Menu(CCINIClass * ini);
void Reset_Campaign_Menu();

// The library's state back to none (Library::Clear).
void Reset();

} // namespace Alpha3
} // namespace Library
