#pragma once

// Not a game function: library Alpha 5, RockPatch 1.08 (series RP-5;
// docs/LIBRARIES.md), what the series added to Alpha 4's changes
// (src/library/alpha4.h), which it kept but for the names 1.08 changed
// and the lists it withdrew. Written from RockPatch's own 1.08 help (the
// ModEnc RockPatch pages it shipped: RockPatch_Docs_Reference.htm gives
// each key's version, RockPatch_Docs_Important_Changes.htm the renames).

class AnimTypeClass;
class CCINIClass;
class INIClass;
class TechnoTypeClass;
class WarheadTypeClass;

namespace Library {
namespace Alpha5 {

// The keys 1.08 renamed (Important_Changes.htm, v1.08), read where the
// earlier series read the old names, which series 5 no longer reads:
// - Dominator clones' lighting (alpha2.cpp): DomAmbient, DomRed,
//   DomGreen, DomBlue, DomGround, DomLevel, DomAmbientChangeRate and
//   DomLight become LightAmbient, LightRed, LightGreen, LightBlue,
//   LightGround, LightLevel, LightAmbientChangeRate and Lighting.
// - UseRadColor becomes IsCustomColor (alpha4radiation.cpp).
// Withdrawn: [NewInfDeaths] and [NewInfMutations] (Alpha 1;
// "abolished"), for InfDeathAnim= below.
bool Renamed();

// Warhead InfDeathAnim= (Adding_new_infantry_death_animations.htm), read
// at the end of WarheadTypeClass::LoadFromINI: the animation a soldier
// the warhead kills plays. Inf_Death_Anim gives it in series 5 while the
// death is still the warhead's InfDeath (`death`: a paradropping soldier
// or a laser fence's victim keeps gamemd's), else null. "The patch
// auto-recognizes whether the specified animation is a mutation": one that
// makes infantry (artmd MakeInfantry=) plays as InfDeath 9's
// InfantryMutate does (the mutant at the soldier's spot, or the second
// death where none fits), another as InfDeath 3's InfantryExplode.
// Modelled: its place among gamemd's choices, after the infantry type's
// own DeathAnims and NotHuman, as Alpha 1's lists stood.
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
AnimTypeClass * Inf_Death_Anim(WarheadTypeClass const * warhead, int death);

// Techno DontSayUnitLost= (Reference.htm), read at the end of
// TechnoTypeClass::LoadFromINI: the owner hears no "Unit lost" and sees
// no radar event when the unit dies (FootClass::Destroyed).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
bool Dont_Say_Unit_Lost(TechnoTypeClass const * type);

// [General] ScreenshotFileName= (Changing_the_screenshot_file_names.htm):
// the screenshot command's file name, a printf form taking the picture's
// number (gamemd's SCRN%04d.pcx when not given); a subfolder must exist.
// Screenshot_Name writes the name for `number` into `name` and is true in
// series 5 with a usable form. Modelled: a form with anything but one
// %d (flags and a width allowed; %% for a percent sign), or a name longer
// than the buffer, keeps gamemd's name (the help: "Don't play with
// this").
void Read_General(CCINIClass * ini);
bool Screenshot_Name(char * name, int size, int number);

// Forgets the keys read (Library::Clear).
void Reset();

} // namespace Alpha5
} // namespace Library
