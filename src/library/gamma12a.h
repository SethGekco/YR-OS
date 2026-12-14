#pragma once

// Not game functions: library Gamma 12A, Ares 3.0p1 as Antares rebuilds it
// (docs/LIBRARIES.md, "Gamma 12A"; the survey re/survey/ares-kratos.md
// 1.4). Gamma 12A is Gamma 12 (Library::Gamma_Series() answers 12 for it)
// with the 17 "Fixes to Ares bugs" of Antares' changelog, each on only
// for it (Chosen: Library::Active(Id::Gamma12A)). Sources
// src/library/gamma12a*.cpp.

class CCINIClass;
class FootClass;
class HouseClass;
class TechnoClass;
class TechnoTypeClass;

namespace Library {
namespace Gamma12A {

bool Chosen();

// Amphibious crushers and destroyers (changelog 2): Amphibious_Enters, in
// BuildingClass::ReceiveRadio's naval test, lets MovementZone=
// AmphibiousDestroyer (3) and AmphibiousCrusher (4) into land and water
// buildings alike, as gamemd lets Amphibious (5).
bool Amphibious_Enters(int zone);

// The AltCameo of a building that undeploys (changelog 4): Undeploy_
// Veteran (Gamma 1's veteran cameo): the building shows it once the
// factory of what it undeploys into has been spied (the war factory, or
// Gamma 11's spied naval yard for a naval vehicle); -1: not asked (not
// chosen, or no UndeploysInto=).
int Undeploy_Veteran(HouseClass const * player, TechnoTypeClass const * type);

// Type conversion (changelog 8 and 12): Converted (the end of Gamma 11's
// Convert): a victim of the object's temporal weapon is let go
// (TemporalClass::LetGo), and the barrel takes the new type's FireAngle=
// (as TechnoClass's default aim, the angle in the high byte).
void Converted(TechnoClass * techno, TechnoTypeClass const * to);

// Survivors at the wreck (changelog 9): Hold_Init raises ScenarioInit
// around Gamma 1's survivors' Unlimbo (true when it did), Release_Init
// lowers it again, as gamemd places a destroyed vehicle's own crew: a
// soldier is put in the wreck's cell.
bool Hold_Init();
void Release_Init(bool held);

// InitialPayload (changelog 11 and 15): Payload_Infantry lets infantry
// types read InitialPayload.Types= and .Nums= (Gamma 7); Payload_Boarded
// marks a passenger put into an OpenTopped= carrier as entered
// (TechnoClass::EnteredOpenTopped: it may fire from it).
bool Payload_Infantry();
void Payload_Boarded(TechnoClass * carrier, FootClass * passenger);

// [CombatDamage] Warhead.PreventScatter= (changelog 16; no): the default
// of every warhead's PreventScatter= (Gamma 6). Modelled: the changelog
// names no section and no default; [CombatDamage] and no.
void Read_General(CCINIClass * ini);
bool Prevent_Scatter_Default();

// SW.AutoFire= (changelog 17): Auto_Fire_Needed is false: SW.ManualFire=
// and SW.ShowCameo= work without it (Gamma 2's No_Manual_Fire and
// Hidden_Cameo).
bool Auto_Fire_Needed();

void Reset();

} // namespace Gamma12A
} // namespace Library
