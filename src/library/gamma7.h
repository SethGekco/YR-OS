#pragma once
// Not game functions: library Gamma 7, Ares 0.9 (2015-02-14), 0.A
// (2016-01-01) and 0.B (2016-03-29), series A7, from the releases'
// documentation each diffed against the one before (docs/LIBRARIES.md,
// "Gamma 7"). Gamma 7 carries Gamma 6 to 1: `Gamma6::In_Series()` and the
// earlier ones hold for it, and what 0.9 to 0.B changed asks for the
// series here.

#include "core/basicstructures.h"

class BuildingTypeClass;
class CCINIClass;
class HouseClass;
class INIClass;
class ObjectClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;

namespace Library {
namespace Gamma7 {

// Whether the series chosen is Gamma 7 or a later one.
bool In_Series();

// The keys of every Gamma 7 feature: a techno type's
// (Library::Read_Techno_Type), a warhead's (Read_Warhead_Type), the
// General ones (Read_General).
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);
void Read_General(CCINIClass * ini);

// Forgets every key read and everything kept for the game.
void Reset();

// Manual control (0.A, 0.B; gamma7manual.cpp): [TechnoType]
// NoManualFire=, NoManualEnter=, [VehicleType] NoManualUnload=,
// [InfantryType] NoSelfGuardArea=, [BuildingType] MassSelectable=.
// Manual_Object_Action and Manual_Cell_Action (DisplayClass::DecideAction
// for the cursor and OrderSelection for the order, in place of the
// selected object's MouseOverObject and MouseOverCell): a NoManualFire
// object's Attack, AreaAttack and IvanBomb become no action (auto
// targeting and retaliation stay); a NoManualUnload transport's Deploy
// and NoDeploy over itself (a vehicle with passengers that deploys into
// nothing) become Select; Enter and NoEnter over a NoManualEnter object
// become Select, as over no transport (scripts and the AI still load
// it). No_Self_Guard_Area (InfantryClass::MouseOverObject over itself): a
// healer with the key gets the answer it had before the healer's
// GuardArea, so a deploy cursor can show. Mass_Selectable (the band
// selection, TacticalClass): the key when given, else gamemd's answer (a
// 1x1 building that undeploys). Modelled: no action for a hidden attack,
// IvanBomb counted as attacking.
void Read_Manual_Keys(TechnoTypeClass const * type, INIClass * ini);
int Manual_Object_Action(ObjectClass * doer, ObjectClass * object);
int Manual_Cell_Action(ObjectClass * doer, CellStruct const * cell, bool checkFog);
bool No_Self_Guard_Area(ObjectClass const * soldier);
bool Mass_Selectable(BuildingTypeClass const * type, bool fallback);
void Reset_Manual();

// Small tags (0.9, 0.A; gamma7tags.cpp).
// - [Warhead] KillDriver.Owner= (civilian, special, neutral; default
//   special; Gamma2::Kill_Driver): Driver_Owner gives the house a
//   driverless vehicle goes to (Gamma1::Delivery_Owner's houses; the
//   Special house when the one named is missing). Driver_Owner_Kind: 1
//   neutral, 2 special, 3 civilian.
// - [General] Message.SilosNeeded= (CSF label; Gamma5::Silos_Needed):
//   printed with the EVA warning; a blank value leaves it (the
//   documentation: it cannot be unset).
// - [BuildingType] LostEvaEvent= (default EVA_TechBuildingLost),
//   Message.Capture=, Message.Lost= (BuildingClass's capture speech, so a
//   NeedsEngineer= building's): Lost_Eva for the speech; Tech_Messages
//   prints Message.Lost= to the player who lost it, Message.Capture= to
//   the one who took it.
// - [VehicleType], [AircraftType] Passengers.Allowed=,
//   Passengers.Disallowed= (UnitClass's and AircraftClass's loading and
//   QueryCanEnter answers, so the enter cursor too): Passenger_Allowed.
//   A non-empty Allowed= lets only those in (a BuildingType's name in it
//   keeps everyone out).
// - uimd.ini's [UISettings] QuickExit= (Select_Game's quit question):
//   Quick_Exit, uimd.ini read once.
// Modelled: messages in the player's colour for the message delay; the
// names compared as written, case-blind (a name of no type counts as an
// entry).
void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Tag_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
void Read_Tag_General(CCINIClass * ini);
int Driver_Owner_Kind(WarheadTypeClass const * warhead);
HouseClass * Driver_Owner(WarheadTypeClass const * warhead, HouseClass * special);
void Silos_Message();
char const * Silos_Label();
char const * Lost_Eva(BuildingTypeClass const * type, char const * fallback);
char const * Tech_Label(BuildingTypeClass const * type, bool captured);
void Tech_Messages(BuildingTypeClass const * type, HouseClass * loser, HouseClass * taker);
bool Passenger_Allowed(TechnoTypeClass const * transport, TechnoClass const * passenger);
void Read_UI_Settings(INIClass * ui);
bool Quick_Exit();
void Reset_Tags();

} // namespace Gamma7
} // namespace Library
