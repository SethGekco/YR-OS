#pragma once

// Not game functions: library Gamma 2, Ares 0.2 to 0.2p2 (docs/LIBRARIES.md,
// "Gamma 2"), from the releases' documentation. Gamma 2 carries Gamma 1
// (Gamma1::In_Series() holds with it); what 0.2 changed in 0.1's features
// asks for the series there (Library::Gamma_Series() >= 2).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AircraftClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class BSurface;
class InfantryClass;
class InfantryTypeClass;
class FactoryClass;
class BulletClass;
class HouseClass;
class INIClass;
class LaserDrawClass;
class ObjectClass;
class ObjectTypeClass;
class Surface;
class SuperClass;
struct LightingStruct;
class SuperWeaponTypeClass;
class TechnoTypeClass;
enum class AbstractType : int;
class CellClass;
class CCINIClass;
class ConvertClass;
class TeamTypeClass;
class TemporalClass;
class UnitClass;
class UnitTypeClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class WeaponTypeClass;

namespace Library {
namespace Gamma2 {

// Whether Gamma 2 is chosen (Library::Gamma_Series() >= 2).
bool In_Series();

// "Animated Super Weapon Cursor" (Type 1): the paradrop's (47), the
// Chronosphere's (58) and the Iron Curtain's (57) cursors play all their
// frames, at the interval of gamemd's own animated superweapon cursors
// (4; modelled, the page gives none): gamma2cursor.h's Cursor_Data. Gamma
// 12 (Ares 3.0) adds Detonate (51) and IvanBomb (38) at the same interval.

// "Chronoshift Will Sink Jumpjet Units" (Type 1): true in the series for
// a jumpjet type (its locomotor the jumpjet's, or JumpJet=yes) with
// SpeedType=Hover (3): the teleport locomotor sinks it on water (gamemd
// floats every Hover type).
bool Jumpjet_Sinks(TechnoTypeClass const * type);

// "Firing Voices and Veterancy" (Type 1): an elite's attack voice for a
// weapon slot (TechnoClass's attack response): with no elite voice for
// the slot (-1) the rookie's for it, `rookie` (gamemd goes straight to
// VoiceAttack); without the series `elite` as it is.
int Elite_Attack_Voice(int elite, int rookie);

// "Mind-Controlled Buildings Stopped Working When Freed" (Type 1): a
// freed building (CaptureManagerClass::FreeUnit, after the fate gamemd
// decides) goes on guard; a building cannot hunt, gamemd's mission for a
// freed object.
void Free_Building(TechnoClass * unit);

// "Hijackers are reimbursed when a unit is grinded" (Type 2): the refund
// of the hijacker inside `unit` (its HijackerInfantryType's, for the
// unit's house), which UnitClass's grinding pays with the vehicle's; 0
// for none or without the series.
int Hijacker_Refund(TechnoClass const * unit);

// "Mind-Controlled Slaves" (Type 2): a slave master changing hands
// (TechnoClass::SetOwningHouse: captured, mind-controlled or freed) takes
// its slaves along: each that exists is given `house` too (gamemd left
// them with the old owner).
void Slaves_Follow(TechnoClass * master, HouseClass * house);

// "Negatively Damaging Weapons With AnimList" (Type 2): the AnimList entry
// MapClass's pick by damage reads, `index` (damage over 25): below 0 (a
// damage of -25 or less, gamemd reading before the list) the first, as
// -24 to -1 give in gamemd. Modelled: the page does not say which plays.
// Without the series `index` as it is.
int Anim_List_Index(int index);

// "Reinforcements and Multiplayer Map Triggers" (Type 2): true in the
// series when `type`'s teams have no house (a Player@X slot nobody
// plays): the actions Reinforcement, Reinforcement at Waypoint and
// Reinforcement by Chrono make no team (gamemd crashed).
bool No_Team_House(TeamTypeClass const * type);

// "AircraftTypes and Railguns" (Type 2): true in the series when the
// aircraft's target is gone after it fired (a railgun deals its damage as
// it fires; the destroyed target is cleared): AircraftClass::
// Mission_Attack then scatters nothing at the target's cell (gamemd read
// the cleared target, an internal error).
bool Target_Gone(AircraftClass const * aircraft);

// "AI ignores BuildLimit when creating teams" (Type 2): [GlobalControls]
// AllowBypassBuildLimit= (the rules INI; a list by difficulty, easy,
// medium, hard; only the word yes counts, any case; default no,no,no;
// Read_Build_Limits from Gamma 1's Read_General). Team_Over_Limit: true in
// the series when the computer house `house`, its difficulty not let
// through, would break a positive BuildLimit= to fill `type`'s task
// force: an entry wants more of its type than the house has free (alive,
// in no team), and those in teams plus the entry's Amount exceed the
// limit. HouseClass::Update then makes no team of it. Modelled: what is
// free, the count (the house's live objects of the type, TechnoClass::
// Array) and the case of yes. Reset_Build_Limits: back to no,no,no.
void Read_Build_Limits(CCINIClass * ini);
bool Team_Over_Limit(HouseClass const * house, TeamTypeClass const * type);
void Reset_Build_Limits();

// Interface (0.2):
// - Read_Debug_Keys: [GlobalControls] DebugKeysEnabled= (the rules INI,
//   default yes; from Gamma 1's Read_General). Debug_Key_Refused: true in
//   the series with it off, after showing TXT_COMMAND_DISABLED (its one
//   %s the command's name `name`) in white (the White scheme, else
//   LightGrey) for MessageDelay; Gamma 1's Map Snapshot, Dump Type Data
//   and AI Assume Control and Gamma 2's Dump AI Base Plan (the computer
//   houses' BaseNodes into the debug log, only while it is written; the
//   command DebugKeysEnabled names, no page describes it) ask it first.
// - Blank_Text: true in the series for a text of nothing but blanks, or
//   none: LoadProgressManager darkens no box behind the country's name or
//   briefing then.
// - Reset_Debug_Keys: back to yes.
// Gamma 1's tools in the series: the start-up notice names Gamma 2 (Ares
// 0.2), screenshots are SCRN.<stamp>.bmp (SCRN.<stamp>.<n>.bmp when that
// is taken), and ares.mix's ten strings 0.2 adds answer when the tables
// lack them (Default_String). Modelled: the colour's scheme, what is
// blank, the names and words of the files, the command and the dump.
void Read_Debug_Keys(CCINIClass * ini);
bool Debug_Key_Refused(char16_t const * name);
bool Blank_Text(char16_t const * text);
void Reset_Debug_Keys();
// -STRICT (Gamma 1's Strict_Switch): an internal error naming the key and
// its value when the switch is given, in the series; nothing otherwise.
// Asked where Gamma 2 reads a value it cannot parse: EMP.Threshold= (not
// inair, a boolean or a number) and an AllowBypassBuildLimit= entry that
// is no boolean. Modelled: which keys.
void Strict_Error(char const * section, char const * key, char const * value);

// Art (gamma2art.cpp):
// - [TechnoType] PassengerTurret= (Read_Art_Keys, from Read_Techno_Type):
//   Passenger_Turret, from TechnoClass::Update after the charge turret,
//   sets a multi-turret (TurretCount) type's turret to its passenger
//   count, the last turret for more; the weapon is left.
// - [Animation] CustomPalette= (Read_Anim_Type; a later read without the
//   key keeps it): Custom_Palette, by the animation's name, the drawer of
//   the file (~~~ the theater's three letters; none for a file not found
//   or a theater outside the six) for an animation drawn with the
//   animation palette (AnimClass::Draw's last case, over AltPalette and
//   Alpha 4's Palette=) and for a projectile of the same name
//   (BulletClass::Draw, over its AnimPalette= and FirersPalette=; "you have
//   to add the projectile to the [Animations] list").
// - Reset_Art: none of either.
// Modelled: which draws the palette replaces, the weapon kept.
void Read_Art_Keys(TechnoTypeClass const * type, INIClass * ini);
void Passenger_Turret(TechnoClass * techno);
// [VehicleType] WaterImage= (a VehicleType; Read_Art_Keys; a name no
// vehicle type has: none) in place of Gamma 1's WaterVoxel=: Water_Image,
// in UnitClass::DrawIt as the harvester's UnloadingClass (the unit drawn
// as that type for the moment), the named type for a unit on a water
// cell, not on a bridge, when both are voxels or both shapes. Modelled:
// the shadow keeps the unit's own.
UnitTypeClass * Water_Image(UnitClass const * unit);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
ConvertClass * Custom_Palette(char const * id);
void Reset_Art();

// Buildings (gamma2buildings.cpp; Read_Building_Keys, from
// Read_Techno_Type; a later read without a key keeps it):
// - [BuildingType] CanBeOccupiedBy= (InfantryTypes; empty, or no name a
//   type has: anybody): May_Occupy, in BuildingClass::CanBeOccupiedBy
//   for an occupier (also under Bunker.Raidable= and between IsTrench=
//   segments, which ask it).
// - [UnitType] PoweredBy= (BuildingTypes, "or"): Power_By, each frame of
//   UnitClass::Update after Operator=, switches the unit off (Deactivate,
//   as a robot tank) while its house has none of the listed buildings
//   working (IsPowerOnline, not in limbo) and on again when it has one,
//   unless Operator= or a robot tank's control centre keeps it off;
//   Powered answers it (yes without the key). Aircraft do not read it
//   (0.2p2's "PoweredBy aircraft" fix).
// - [BuildingType] LightningRod= (no), LightningRod.Modifier= (1.0):
//   Rod_Cell, for a storm's random cloud (LightningStorm::Update's
//   scatter), when of the technos in the cell and its eight neighbours
//   the nearest to the cell's centre is a rod, the cloud forms over the
//   rod's centre; Rod_Damage, in BuildingClass::ReceiveDamage while a
//   bolt deals its damage (Lightning_Damage, around Strike2's
//   DamageArea), multiplies a rod's damage (toward zero).
// - Reset_Buildings: none of them.
// Modelled: "close range" as the 3 x 3 cells; the nearest by the flat
// distance; the multiplier before the armor; no EVA line for PoweredBy.
void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini);
bool May_Occupy(BuildingTypeClass const * building, InfantryTypeClass const * soldier);
bool Powered(TechnoClass const * techno);
void Power_By(UnitClass * unit);
CellStruct Rod_Cell(CellStruct cell);
void Lightning_Damage(bool on);
void Rod_Damage(BuildingClass const * building, int * damage);
void Reset_Buildings();

// Multi Engineer (gamma2engineer.cpp; Read_Engineer, from Gamma 1's
// Read_General, the rules' [General]): EngineerDamage= (a fraction of
// Strength, 0), EngineerAlwaysCaptureTech= (yes), EngineerDamageCursor.*;
// gamemd's own EngineerCaptureLevel= (1.0) is the level.
// - Engineer_Box: uimd.ini's [UISettings] AllowMultiEngineer= (no; read
//   once, at the first ask), the skirmish menu's multi-engineer box (Alpha
//   7's, Box_Shown), kept in RA2MD.INI as Alpha 7's.
// - Engineer_Rules: whether the rules hold: a skirmish with the box shown
//   as the box says (Config.MultiEngineer), else always.
// - Engineer_Damages: they hold, the building is above the level (its
//   health fraction, as the mouse's test) and not a tech building (first
//   owned by a MultiplayPassive country) while EngineerAlwaysCaptureTech=
//   holds. Engineer_Damage: Strength x EngineerDamage= (toward zero).
// - Engineer_Enter, in InfantryClass's entry at a capturable building in
//   place of gamemd's own MultiEngineer damage: a building it damages
//   takes the damage (C4Warhead, defences ignored, as gamemd's) and is not
//   captured; the engineer is used up either way.
// - InfantryClass's mouse answers Capture (9) above the level too (gamemd:
//   28, no order); Engineer_Damage_Cursor, in DisplayClass::ConvertAction,
//   shows EngineerDamageCursorId there for a selected engineer at an
//   enemy's capturable building it would damage.
// Modelled: the cursor's default frames; a selected engineer for the
// cursor; network games without the box (the rules hold).
int const EngineerDamageCursorId = 0x1F0;
void Read_Engineer(CCINIClass * ini);
bool Engineer_Box();
bool Engineer_Rules();
bool Engineer_Damages(BuildingClass const * building);
int Engineer_Damage(BuildingClass const * building);
bool Engineer_Enter(InfantryClass * engineer, BuildingClass * building);
bool Engineer_Damage_Cursor(ObjectClass const * object);
void Reset_Engineer();

// Vehicle thieves (gamma2thieves.cpp; Read_Thief_Keys, from
// Read_Techno_Type; a later read without a key keeps it):
// - VehicleThief= alone (InfantryClass's theft update reads gamemd's
//   money Thief= flag; in the series VehicleThief=).
// - [TechnoType] VehicleThief.Allowed= (yes; vehicles and aircraft) in
//   place of NonVehicle=: Hijackable, the mouse's test (InfantryClass's
//   action at a vehicle) and Hijack_Refused (the theft update; the
//   vehicle that drives over its thief): a vehicle, allowed, not allied
//   with the thief, and not mind-controlled unless the thief's
//   [InfantryType] VehicleThief.BreakMindControl= (yes) holds.
// - Begin_Hijack (before the vehicle changes hands): a mind-controlled
//   vehicle's link is dropped; a mind-controlled thief takes it for its
//   own first house. Hijacked (after): VehicleThief.EnterSound= at the
//   vehicle; VehicleThief.KillPilots= (0; -1 all) of its pilots killed
//   (Pilots_Killed: Gamma 1's Survivor.Pilot* pilots, who in the series
//   also leave a hijacked vehicle, are fewer); VehicleThief.OneTime= (no)
//   noted (Thief_Consumed: no thief comes out at the vehicle's death, and
//   its crew may as an unhijacked one's unless the thief killed pilots);
//   gamemd's vehicle that drives over its thief notes no
//   HijackerInfantryType (no thief comes out, quirk kept); a
//   mind-controlled thief's link goes over to the vehicle unless that is
//   ImmuneToPsionics= (the controller then holds neither).
// - Thief_Left (the thief out of the wreck): VehicleThief.LeaveSound=; a
//   mind-controlled vehicle's link goes over to the thief (back to the
//   vehicle's first house) unless it is immune. Forget_Hijack: the
//   vehicle's notes go (UnitClass's death).
// Modelled: vehicles only (gamemd's theft takes units; aircraft read the
// key); a link dropped quietly (no MindClearedSound, no trip home); the
// computer's targets unchanged; KillPilots= and OneTime= noted per
// vehicle by its UniqueID, not saved.
void Read_Thief_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Hijackable(InfantryClass const * thief, ObjectClass const * object);
bool Hijack_Refused(InfantryClass const * thief, ObjectClass const * object);
HouseClass * Begin_Hijack(InfantryClass * thief, TechnoClass * vehicle);
void Hijacked(InfantryClass * thief, TechnoClass * vehicle);
bool Thief_Consumed(TechnoClass const * vehicle);
int Pilots_Killed(TechnoClass const * vehicle);
void Thief_Left(TechnoClass * vehicle, InfantryClass * survivor);
void Forget_Hijack(TechnoClass const * vehicle);
void Reset_Thieves();

// Killing drivers (gamma2thieves.cpp; [Warhead] KillDriver= (no) read
// with Read_Warhead_Type, Kills_Driver; [TechnoType] ProtectedDriver=
// (no) of vehicles and [InfantryType] CanDrive= (no) with
// Read_Thief_Keys):
// - Kill_Driver, at the top of UnitClass::ReceiveDamage: a KillDriver=
//   warhead with damage above 0 and a Verses above 0% against a vehicle
//   that is not ProtectedDriver=, Organic= or Natural= nor neutralised
//   already kills its driver in place of the damage: the first passenger
//   its Operator= (Gamma 1) asks for dies (by the attacker), the others
//   are put down around it (those with no room die), a thief inside dies
//   with it (HijackerInfantryType -1), a mind-control link is dropped, a
//   mind controller lets go of its own, and the vehicle goes to the
//   Special house switched off (Deactivate; Gamma 1's Operate and
//   PoweredBy= leave it off: Neutralised).
// - Steals: VehicleThief= or CanDrive= (the theft update's flag in the
//   series). Hijackable: a neutralised vehicle to CanDrive= soldiers only
//   (vehicle thieves cannot unless also CanDrive=); a CanDrive= soldier
//   steals nothing else. Reclaim (the theft update, when it reaches the
//   vehicle): the driver's house (a mind-controlled driver's first house)
//   gets it, VehicleThief.EnterSound= plays, a mind-control link goes
//   over to the vehicle, and the driver goes in as a passenger when the
//   vehicle has an Operator= (Operate switches it on), else it is
//   swallowed and the vehicle switched on.
// Modelled: vehicles (UnitClass) only; the Special house (Ares 0.9's
// KillDriver.Owner= default, Gamma 7 reads the key); a neutralised vehicle switched off; the
// computer reclaims nothing; noted by UniqueID, not saved.
bool Kills_Driver(WarheadTypeClass const * warhead);
bool Steals(InfantryClass const * infantry);
bool Neutralised(TechnoClass const * vehicle);
bool Kill_Driver(UnitClass * vehicle, int damage, WarheadTypeClass const * warhead, ObjectClass * attacker,
	bool selected);
// Remove_Driver (Gamma 12's trigger action 147 and team script 66): the
// same taking without a warhead, to `owner` (null: the Special house):
// not for a neutralised vehicle or one the house has, a PROTECTED_DRIVER
// (Gamma 10), Iron-Curtained or force-shielded one, nor as
// ProtectedDriver= and ProtectedDriver.MinHealth= (Gamma 7), Organic= and
// Natural= spare it.
bool Remove_Driver(UnitClass * vehicle, HouseClass * owner);
bool Reclaim(InfantryClass * driver, TechnoClass * vehicle);

// Prism forwarding (gamma2prism.cpp; Read_Prism_Keys, from
// Read_Techno_Type; a later read without a key keeps it). [BuildingType]
// PrismForwarding= (yes, no, forward: supports only, attack: fires only;
// yes for the rules' PrismType, else no) with .Targets= (the types it
// supports; the type itself), .MaxFeeds= (direct feeders of this tower;
// PrismSupportMax, -1 none), .MaxChainLength= (the firing tower's depth;
// 1, -1 none), .MaxNetworkSize= (the firing tower's supporters;
// PrismSupportMax, -1 none), .SupportModifier= (PrismSupportModifier),
// .DamageAdd= (0), .MyHeight= (where beams aim, above the centre;
// PrismSupportHeight; Gamma 12: removed, the rule's height), .ToAllies= (no; allied with the tower fed and the
// firing tower), .BreakSupport= (no), .ChargeDelay= (1, at least 1),
// .Intensity= (-2), .SupportWeapon= and .EliteSupportWeapon= (the
// support one).
// - Prism_Attack (BuildingClass::Mission_Attack ready to fire, in place
//   of gamemd's PrismType branch; not with an upgrade's double shot): a
//   tower that may fire enlists its network at once, level by level to
//   the chain length, each tower fed by its nearest free supporters (they
//   may feed it: mode, Targets=, owner or ToAllies=; free: working,
//   IsPowerOnline (so not being built or sold, not under EMP) and not
//   switched off, not charging or rearming, not drained, not attacking,
//   in no network; within the support weapon's Range= (-2 any) and not
//   under its MinimumRange=, else the primary's range and a cell) up to
//   MaxFeeds= and the network size. The farthest start charging at once,
//   each tower its ChargeDelay= after the last of its feeders
//   (Prism_Update, at the top of UpdateDelayedFire); alone it charges at
//   once (gamemd's). Overpowerable=: an overpowered firing tower fires
//   weapon 1 (gamemd: always 0). The PrismType with PrismForwarding=no or
//   forward fires as any building. A tower in a network is busy, unless
//   a charging supporter with BreakSupport= that may fire is given a
//   target (Breaks_Support, in GetFireError): it fires instead, its
//   charge kept.
// - Prism_Support_Beam (BuildingClass::FireLaser, the supporter's charge
//   done): the support beam from AlternateFLH0 (AlternateFLH1 when
//   elite; the weapon's FLH when 0,0,0): without a support weapon the
//   traditional laser; with one its Report= (the first), IsLaser= (its
//   colours, duration and LaserThickness=), IsElectricBolt= (Bolt.Color*)
//   and IsRadBeam= (Beam.*); rearmed for its ROF= (PrismSupportDelay).
//   A supporter no longer working adds nothing. The power goes to the
//   tower fed when it still charges in the same network: its
//   SupportModifier= and DamageAdd= with all that reached it.
// - Prism_Fired (UpdateDelayedFire's shot; null when none was made): the
//   bullet's damage plus the DamageAdd= sum, times 100% plus the
//   modifiers. Prism_Laser (TechnoClass::Fire's building laser): a prism
//   tower's beam 3 thick (LaserThickness=), supported: + the negated
//   Intensity= when that is negative, else Intensity= times the links
//   behind it (support beams grow so too).
// Modelled: the networks are not saved; distances between centres; the
// first Report= sound.
void Read_Prism_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Prism_Attack(BuildingClass * tower, int weaponIndex);
bool Breaks_Support(BuildingClass const * tower);
bool Prism_Update(BuildingClass * tower);
bool Prism_Support_Beam(BuildingClass * tower, CoordStruct const & coords);
void Prism_Fired(BuildingClass * tower, BulletClass * bullet);
void Prism_Laser(BuildingClass const * tower, LaserDrawClass * laser, WeaponTypeClass const * weapon);
void Reset_Prisms();

// Customizable veterancy (gamma2experience.cpp; Read_Experience_Keys,
// from Read_Techno_Type; a later read without a key keeps it):
// [TechnoType] Experience.FromPassengers= (yes), .PromotePassengers= (no),
// .PassengerModifier= (100%), .FromAirstrike= (no), .AirstrikeModifier=
// (100%), .MindControlSelfModifier= (0%), .MindControlVictimModifier=
// (100%). Share_Experience (TechnoClass::RegisterDestruction, a scored
// kill, in place of gamemd's sharing; false leaves it to gamemd: a
// garrison's kill): a passenger's kill from an open-topped transport, or
// the kill of a Gunner= vehicle with passengers, goes to the transport
// times its PassengerModifier= (an elite one with PromotePassengers=: to
// the passenger instead; FromPassengers=no: a passenger's own kill is its
// own, a gunner vehicle with passengers earns nothing; an untrained
// transport as gamemd; a mind-controlled transport earns nothing from a
// passenger not allied with it); an air strike's aircraft's to its
// designator with FromAirstrike= times its AirstrikeModifier=; else the
// destroyer's, or a missile's spawner's. A mind-controlled earner gets
// its MindControlVictimModifier= share and its controller the
// controller's MindControlSelfModifier= share, unless the earner's first
// house is allied with the controller's. Trainable=no earns nothing. The
// experience is VeterancyStruct::Add's times the share. Gamma 6 adds the
// spawn shares (gamma6.h, "Spawners").
void Read_Experience_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Share_Experience(TechnoClass * victim, TechnoClass * destroyer, int cost);
void Reset_Experience();

// [Country] ListIndex= (gamma2countries.cpp; Read_List_Index, from Gamma
// 1's Read_General; default 100): Listed_Country gives the array index of
// the country at `position` of the country lists (GDlgSupp::
// FillSideCombo, the modem lobby's), ListIndex= order, ties in
// [Countries] order; -1 past the listed ones (a negative ListIndex= is not
// listed). Without a ListIndex= given it is `position`.
void Read_List_Index(CCINIClass * ini);
int Listed_Country(int position, int count);
void Reset_List_Index();

// Factories and cloning (gamma2factories.cpp; Read_Factory_Keys, from
// Read_Techno_Type; a later read without a key keeps it). Built_At
// (ObjectTypeClass::FindFactory, after the Factory= kind): a type with
// [InfantryOrVehicle] BuiltAt= (BuildingTypes) is made only at those; a
// type without one not at a [BuildingType] Factory.ExplicitOnly=yes
// building. Clones: true when Cloned does the cloning in place of gamemd's
// cloning vats (BuildingClass::KickOutUnit's infantry path). Cloned
// (BuildingClass::KickOutUnit, a unit or infantry let out, `result` 2):
// the product of a factory of its kind (not Cloning= nor CloningFacility=)
// is copied, once per object, into each building of the owner its
// ClonedAt= names (only buildings without Factory=), else an infantry
// into the owner's cloning vats (gamemd's), a vehicle into each
// CloningFacility=yes building of the owner (without Factory=) with the
// vehicle's Naval=; none with Cloneable=no. A clone the vat cannot let out
// is lost (UnInit). Gamma 12 (Ares 3.0): made as its ClonedAs= type
// (Gamma12::Clone_Type).
void Read_Factory_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Built_At(ObjectTypeClass const * type, BuildingClass const * building);
bool Clones();
void Cloned(BuildingClass * factory, TechnoClass * techno, int result);
void Reset_Factories();

// Carryalls (gamma2carryall.cpp; Read_Carryall_Keys, from
// Read_Techno_Type; a later read without a key keeps it):
// [AircraftType] Carryall.SizeLimit= (default -1, any) and [UnitType]
// Carryall.Allowed= (not set: a unit is liftable unless Organic=yes or
// NonVehicle=yes). May_Tote (AircraftClass's mouse action, the Tote
// offered only then; UnitClass's answer to QueryCanTote, negative
// otherwise): false for a unit a parasite is inside, past the carryall's
// SizeLimit= (Size=), or not allowed as above; true for anything else.
void Read_Carryall_Keys(TechnoTypeClass const * type, INIClass * ini);
bool May_Tote(TechnoClass const * carryall, ObjectClass const * object);
void Reset_Carryalls();

// Chrono prisons (gamma2abductor.cpp; Read_Abductor_Keys from
// Read_Weapon_Type, Read_Abduction_Keys from Read_Techno_Type; a later
// read without a key keeps it): [Weapon] Abductor= (default no),
// Abductor.Anim=, Abductor.ChangeOwner= (default no),
// Abductor.AbductBelowPercent= (default 100%); [TechnoType]
// ImmuneToAbduction= (default no). Abduct (BulletClass::Detonate, in
// place of the damage; false: the damage as usual): an Abductor= weapon's
// projectile takes its target, a living foot on the map not immune, at or
// below the health ratio, into the firer's hold when it has room
// (Passengers=, SizeLimit=, the passengers' Size= summed): the animation
// at its place, a parasite inside it let go, its slaves and spawns left to
// the house Special, its mind control both ways ended, and it is taken in
// as a vehicle a building absorbs (no target, no destination, limbo,
// undiscovered); ChangeOwner= gives it to the firer's house unless
// ImmuneToPsionics=yes. A destroyed abductor lets it out as any transport.
// Gamma 9 (0.D): [Weapon] Abductor.Temporal= (no; with Abductor=yes):
// Abduct leaves the target to the temporal warhead, and Temporal_Abduct
// (TemporalClass::Update, as the warp runs out) takes it in on Abduct's
// terms (no glancing test) instead of the erasing: the warp let go
// (JustLetGo) and the owner idle; true when it was; else the target is
// erased.
void Read_Abductor_Keys(WeaponTypeClass const * weapon, INIClass * ini);
void Read_Abduction_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Abduct(BulletClass * bullet);
bool Temporal_Abduct(TemporalClass * temporal);
void Reset_Abductors();

// Reverse engineering (gamma2reverse.cpp; Read_Reverse_Keys, from
// Read_Techno_Type; a later read without a key keeps it): [BuildingType]
// ReverseEngineersVictims= and SpyEffect.UndoReverseEngineer= (default
// no); [InfantryOrVehicle] CanBeReversed= (default yes). Reverse_Engineer
// (a soldier or vehicle eaten by a building, before it is gone): a
// Grinding=yes building with ReverseEngineersVictims= teaches its owner
// the victim's type when the owner could not build it
// (EVA_ReverseEngineeredInfantry or EVA_ReverseEngineeredVehicle and
// EVA_NewTechnologyAcquired to its player; a tech-tree recheck).
// Reverse_Engineered (HouseClass::CanBuild, beside PrerequisiteOverride
// and the secret labs): such a type passes as a secret lab's product does
// (no Prerequisite=, TechLevel=, stolen tech, RequiredHouses= nor
// ForbiddenHouses=; theaters, negative prerequisites, BuildLimit= and
// the factory still asked). Undo_Reverse_Engineer (BuildingClass::
// Infiltrate, before the other effects): a spy in a building with
// SpyEffect.UndoReverseEngineer= takes away what that building taught
// (EVA_TechnologyStolen to the owner's player).
void Read_Reverse_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Reverse_Engineered(HouseClass const * house, TechnoTypeClass const * type);
void Reverse_Engineer(BuildingClass * building, TechnoClass * victim);
// Reverse_Engineer_By (Delta 6's ReverseEngineer= warhead): the house
// learns the victim's type as a grinder's owner does, with no building
// (no spy undoes it, no trigger events); whether it learned it.
bool Reverse_Engineer_By(HouseClass * house, TechnoClass * victim);
void Undo_Reverse_Engineer(BuildingClass * building, HouseClass * spyHouse, bool evented);
void Reset_Reverse();

// PCX cameos (gamma2cameo.cpp): [UnitArt] CameoPCX= and AltCameoPCX=
// (the art INI's image section; Read_Cameo_PCX, from Read_Techno_Type)
// and [SuperWeapon] SidebarPCX= (Read_Sidebar_PCX, from Gamma 1's
// Read_Super_Weapon_Type); file names with the extension, kept in lower
// case (PCX caches by such names); a later read without a key keeps it.
// Cameo_PCX: the file for a type (AltCameoPCX= for what the player
// builds veteran, as the SHP's AltCameo) or a super weapon; null: none.
// Draw_Cameo_PCX (StripClass's cameo slot, in place of the SHP; false:
// the SHP): the file read once (as a 16-bit picture; one that cannot be
// read is not asked again) and copied onto the sidebar at `where`
// (Blit_Cameo: within `clip` and the surface, magenta left out).
void Read_Cameo_PCX(TechnoTypeClass const * type);
void Read_Sidebar_PCX(SuperWeaponTypeClass const * type, INIClass * ini);
char const * Cameo_PCX(TechnoTypeClass const * type, SuperWeaponTypeClass const * super);
bool Blit_Cameo(Surface * dest, Surface * source, Point2D const & where, RectangleStruct const & clip);
// Cameo_Picture: the PCX file `name` (lower case) as Draw_Cameo_PCX reads
// it (once; null when it cannot be read). Gamma 3's observer pictures.
BSurface * Cameo_Picture(char const * name);
bool Draw_Cameo_PCX(TechnoTypeClass const * type, SuperWeaponTypeClass const * super, Point2D const & where,
	RectangleStruct const & clip);
void Reset_Cameos();

// 0.2p1's fix "bridges jammed by tank paradrop" (no doc text; the cause
// modelled): gamemd's SpawnParachuted only ever sets OnBridge (over a
// bridge's cells), and a drop refused there puts the trooper back aboard
// with the flag kept, so a later drop elsewhere lands it "on a bridge"
// off one. Drop_Off_Bridge (SpawnParachuted, before the bridge test): in
// the series a vehicle's OnBridge is cleared first (infantry keep
// gamemd's).
void Drop_Off_Bridge(ObjectClass * object);

// Superweapons' general keys (gamma2supers.cpp), read by Read_Super_Keys
// (from Gamma 1's Read_Super_Weapon_Type, after its kinds): SW.Range=
// (one value: a radius in cells, negative for the whole map; two: a
// rectangle width,height about the cell, the odd cell to the right and
// below), SW.CreateRadarEvent= (Fired, after ClickFire's launch: a
// SuperweaponActivated radar event at the cell), SW.AffectsHouse= (none,
// owner, allies, team, enemies, all; comma-combined), SW.AffectsTarget=
// (land, water, empty, infantry, units, buildings: no land or water word
// allows both, no other word everything; units are vehicles and
// aircraft), SW.Deferment= (frames) and SW.PostDependent= (the weapon the
// chronosphere's first click aims next, else the first ChronoWarp:
// Post_Dependent, which remembers the chronosphere; Pre_Dependent gives
// the warp that one, else the house's first chronosphere, in place of
// PreDependent=). In the series PreClick= is the chronosphere's (kind 3),
// PostClick= the ChronoWarp's (kind 4) and PreDependent= none, whatever
// the INI says. In_Range, Range_Radius (the radius; a rectangle or no key:
// `fallback`), Deferment, House_Mask, Target_Mask: the keys or `fallback`
// (the type's default); House_Allowed, Target_Allowed, Affects: a house or
// a thing (no techno: the empty ground) against the masks.
enum { Affects_Owner = 1, Affects_Allies = 2, Affects_Enemies = 4 };
enum {
	Target_Land = 1,
	Target_Water = 2,
	Target_Empty = 4,
	Target_Infantry = 8,
	Target_Units = 16,
	Target_Buildings = 32
};
void Read_Super_Keys(SuperWeaponTypeClass * type, INIClass * ini);
bool In_Range(SuperWeaponTypeClass const * type, CellStruct const & centre, CellStruct const & cell, double fallback);
double Range_Radius(SuperWeaponTypeClass const * type, double fallback);
int Deferment(SuperWeaponTypeClass const * type, int fallback);
int House_Mask(SuperWeaponTypeClass const * type, int fallback);
// A house list (none/owner/allies/team/enemies/all, comma-combined) as a
// mask, `fallback` when no word is one.
int Houses_Of(char * value, int fallback);
int Target_Mask(SuperWeaponTypeClass const * type, int fallback);
// SW.RequiresTarget='s mask (the force shield's buildings; -1 none).
int Required_Targets(SuperWeaponTypeClass const * type);
bool House_Allowed(int mask, HouseClass const * firer, HouseClass const * house);
bool Target_Allowed(int mask, bool water, AbstractType kind);
bool Affects(SuperWeaponTypeClass const * type, HouseClass const * firer, TechnoClass const * techno, bool water,
	int houses, int targets);
void Fired(SuperClass const * super, CellStruct const & cell);
// Type=PsychicReveal (Ares 0.2): with SW.Range= given, Psychic_Reveal
// uncovers that area (a circle or a rectangle round the cell drawn at
// `coords`, as RevealArea2 places it; negative: the whole map; no cap of
// 10) for the firer, in RevealArea2's two passes, and answers true; without
// it false (gamemd's PsychicRevealRadius, capped at 10).
bool Psychic_Reveal(SuperClass const * super, CoordStruct const & coords);
// How many cells SW.Range='s area reaches from its centre each way (-1:
// no SW.Range=; 511: the whole map).
int Range_Reach(SuperWeaponTypeClass const * type);
int Post_Dependent(SuperClass const * super, int fallback);
bool Pre_Dependent(HouseClass const * house, SuperClass * & dependent);
void Reset_Super_Keys();

// Superweapons' targeting keys (gamma2superai.cpp), read by
// Read_Super_AI_Keys (beside Read_Super_Keys): SW.AutoFire= (no),
// SW.ManualFire= (yes) and SW.ShowCameo= (yes; both only with AutoFire),
// SW.RequiresTarget= and SW.RequiresHouse= (as the Affects keys; none: no
// requirement; the force shield's buildings of the team by default),
// SW.AITargeting= (by the kind: Nuke, LightningStorm, PsychicDominator,
// GeneticMutator, ForceShield, ParaDrop for the paradrops, spy plane,
// psychic reveal and Type=UnitDelivery, Stealth for Type=SonarPulse,
// Offensive for Type=GenericWarhead, None for the rest). AI_Fire (in
// HouseClass::AI_TryFireSW, for each ready weapon of a computer house):
// gamemd's own picks for its kinds' modes (Alpha3::AI_Fire_As), else
// AI_Target's cell: NoTarget at once, Offensive at the preferred target
// type's pick (no trigger waypoint; an enemy needed), Stealth at the first
// cloaked techno of an enemy (or of SW.RequiresHouse=) SW.RequiresTarget=
// allows, Base at the base centre, Self (a building of the house's
// granting the weapon needed) at the origin, cell 0,0, which Ares 0.8
// (Gamma 6) moved to that building's cell. Auto_Fire (HouseClass::Update, each
// weapon): a human's ready, unsuspended AutoFire weapon fires as AI_Fire.
// No_Manual_Fire (StripClass's click: no cursor), Hidden_Cameo
// (SidebarClass::AddCameo: no cameo), Cannot_Fire_At (Gamma 1's
// Super_Action: the "cannot" action) for the cell's first techno and its
// ground.
enum {
	Targeting_None,
	Targeting_LightningStorm,
	Targeting_Nuke,
	Targeting_PsychicDominator,
	Targeting_GeneticMutator,
	Targeting_ParaDrop,
	Targeting_ForceShield,
	Targeting_NoTarget,
	Targeting_Offensive,
	Targeting_Stealth,
	Targeting_Base,
	Targeting_Self
};
void Read_Super_AI_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
int AI_Targeting(SuperWeaponTypeClass const * type);
bool AI_Target(HouseClass const * house, SuperClass const * super, CellStruct & cell);
bool AI_Fire(HouseClass * house, SuperClass * super);
bool Auto_Fire(HouseClass * house, SuperClass * super);
bool No_Manual_Fire(SuperWeaponTypeClass const * type);
bool Hidden_Cameo(AbstractType kind, int index);
bool Cannot_Fire_At(SuperWeaponTypeClass const * type, HouseClass const * firer, CellStruct const & cell);
void Reset_Super_AI();

// Superweapons' charge/drain, cost, EVA and cameo texts
// (gamma2supercost.cpp), read by Read_Super_Cost_Keys (beside
// Read_Super_Keys). Drain_Ratio: SW.ChargeToDrainRatio= (0 not taken) in
// place of [General] ChargeToDrainRatio (SuperClass::AnimStage and
// ClickFire); Unstoppable: SW.Unstoppable= ignores the click that would
// switch a draining weapon off. Cannot_Afford (ClickFire, before the
// launch): a Money.Amount= cost (Gamma 1's key) above Available_Money
// aborts it, the weapon still ready; for the player EVA.InsufficientFunds=
// (EVA_InsufficientFunds) is said and Message.InsufficientFunds= shown
// (Print_Message: Message.FirerColor= the firer's colours, else
// Message.Color=, else the player's). Drain_Money (HouseClass::Update,
// each weapon): while a charge/drain weapon is on, Money.DrainAmount= is
// given (taken when negative) every Money.DrainDelay= frames (1 at least),
// the first a delay after it went on. Super_Tip (StripClass::GetTip): a
// weapon with a cost shows it as a techno's tip (TXT_MONEY_FORMAT_2, each
// space a line break) cut to the 66 characters of the tip buffer.
// Impatient (StripClass's click on a weapon that cannot fire):
// EVA.Impatient=. Readiness_Text (SuperClass::NameReadiness): Text.Hold=
// (held), Text.Active= (draining), Text.Charging= (charge/drain, can be
// fired, not full), Text.Ready= (full), Text.Preparing= (otherwise); no
// key: gamemd's. An EVA key of none says nothing.
void Read_Super_Cost_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
double Drain_Ratio(SuperWeaponTypeClass const * type, double fallback);
bool Unstoppable(SuperWeaponTypeClass const * type);
void Print_Message(SuperWeaponTypeClass const * type, HouseClass const * firer, char const * label);
bool Cannot_Afford(SuperClass const * super);
void Drain_Money(HouseClass * house, SuperClass const * super);
WideChar const * Super_Tip(SuperWeaponTypeClass const * type);
void Impatient(SuperClass const * super);
WideChar const * Readiness_Text(SuperClass const * super);
// The messages (CSF labels, Print_Message's colours): Message.Detected=
// (Detected_Messages: every player, when BuildingClass::Place places a
// building granting the weapon, as SuperWeapon= or SuperWeapon2=; gamemd's
// detected line is for enemies only), Message.Ready= (Ready_Message, with the player's ready line in
// SuperClass::Grant and SetCharged), Message.Launch= (Launched, after
// ClickFire's launch), Message.Activate= (a storm's when it strikes:
// Storm_Activated, LightningStorm's update; at once without a deferment),
// Message.Abort= (Abort_Message, in place of gamemd's line when another
// storm or Dominator holds the weapon back). Launched also plays SW.Sound=
// at the cell; Anim_Visible: SW.AnimationVisibility= (all) shows the
// weapon's SW.Animation= to the player (Gamma 1's End_Fire).
void Detected_Messages(BuildingTypeClass const * type, HouseClass const * owner);
void Ready_Message(SuperClass const * super);
bool Abort_Message(SuperClass const * super);
void Launched(SuperClass const * super, CellStruct const & cell);
// SW.Sound= given (Launched plays it in place of the type's own sound).
bool Sound_Given(SuperWeaponTypeClass const * type);
void Storm_Activated();
bool Anim_Visible(SuperClass const * super);

// Superweapons' lighting (gamma2superlight.cpp), read by
// Read_Super_Light_Keys: Light.Enabled= (yes), Light.Ambient=, Light.Red=,
// Light.Green=, Light.Blue= (-1: the scenario's) for the three weapons
// that light the map: the nuke (Type=0, the nuclear flash; its scenario
// values are gamemd's constants 200, 175/150/125), the lightning storm
// (2, [Lighting] Ion*) and the Psychic Dominator (7, Dominator*). The
// weapon launched last of each kind (Light_Launched, from Launched) lights
// its effect while it runs. Super_Lighting(kind): null without a Light.*
// key (gamemd's); with Light.Enabled=no the lighting the readers take
// without the effect (the map's own; the nuclear flash's while it fades
// in, for the other two); else the scenario's with the tint keys put in
// (Ground and Level kept). Super_Lit: false with Light.Enabled=no.
// Super_Ambient: Light.Ambient=, the map's own when not lit. The storm's
// and the Dominator's readers take these through Alpha 5's and Alpha 2's
// clone lighting (Storm_Lighting, Dominator_Lighting and the rest, when no
// clone runs); the nuclear flash's in NukeFlash::FadeIn,
// ScenarioClass's lighting, LightConvertClass's tint, the cells' and the
// infantry's and vehicles' levels.
void Read_Super_Light_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
void Light_Launched(SuperClass const * super);
LightingStruct const * Super_Lighting(int kind);
bool Super_Lit(int kind);
int Super_Ambient(int kind, int ambient);
void Reset_Super_Light();
void Reset_Super_Cost();
bool Visibility_Given(SuperWeaponTypeClass const * type);

// The kinds' own keys (gamma2superkinds.cpp), read by
// Read_Super_Kind_Keys.
// - Type=IronCurtain (1) and Type=ForceShield (10): Protect (from
//   SuperClass::Launch, `centre` the raised cell centre) protects for
//   Protect.Duration= frames (ForceShieldDuration / IronCurtainDuration)
//   the technos SW.Range= covers (by default the iron curtain's nine cells
//   and the force shield's ForceShieldRadius round the cell's centre),
//   SW.AffectsHouse= (team / all) and SW.AffectsTarget= (buildings / all)
//   allow, a foot that is immobilized left out; a force shield's buildings
//   in its colour. Protect.PowerOutage= (ForceShieldBlackoutDuration / 0)
//   blacks the owner out; Protect.PlayFadeSoundTime=
//   (ForceShieldPlayFadeSoundTime / 0) plays the type's SpecialSound so
//   many frames before the end. The force shield's StartSound as gamemd's.
// - Own_Anim: in series 2 an iron curtain, force shield or genetic
//   mutator with SW.Animation=, SW.AnimationHeight= or
//   SW.AnimationVisibility= has its animation played by Gamma 1's
//   End_Fire, not by the launch; Type_Anim gives End_Fire the animation
//   (SW.Animation=, else IronCurtainInvokeAnim, ForceShieldInvokeAnim,
//   IonBlast) and the height (SW.AnimationHeight=, else 5).
void Read_Super_Kind_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
bool Protect(SuperClass * super, CellStruct const & cell, CoordStruct const & centre);
// - Type=GeneticConverter (9): Mutate (from SuperClass::Launch, `centre`
//   the raised cell centre). Mutate.Explosion= ([General]
//   MutateExplosion): an explosion of SW.Damage= (10000) with SW.Warhead=
//   (MutateExplosionWarhead); otherwise every infantry of the cells
//   SW.Range= covers (the nine) whose house SW.AffectsHouse= (all) allows,
//   on ground SW.AffectsTarget= allows (land, water; the things are
//   ignored), takes its full strength from SW.Warhead= (MutateWarhead),
//   defences ignored; Mutate.IgnoreCyborg= and Mutate.IgnoreNotHuman=
//   (no) spare those, Mutate.KillNatural= (yes) kills a Natural=yes one
//   (by C4Warhead) in place of mutating it.
bool Mutate(SuperClass * super, CellStruct const & cell, CoordStruct const & centre);
// - Type=ChronoSphere (3), its keys read for the warp (Warp_Sphere: the
//   chronosphere Pre_Dependent gave the warp fired, else the house's
//   first). Chrono_Anim and Chrono_Anim_Height: the first click's
//   animation (SW.Animation=, ChronoPlacement) and lift (SW.AnimationHeight=,
//   gamemd's 5; CreateChronoAnim adds 5 more); Chrono_Blast: the warp's
//   Chronosphere.BlastSrc= (ChronoBlast) and .BlastDest= (ChronoBlastDest);
//   Chrono_Reach and Chrono_Covers: the chronosphere's SW.Range= round
//   its cell (-1: gamemd's nine); Chrono_Leaves: a foot SW.AffectsHouse=
//   (all), SW.AffectsTarget= (infantry,units) or
//   Chronosphere.AffectsUnwarpable= (yes; no: a Warpable=no type stays)
//   leaves alone; Chrono_Kills: Chronosphere.KillOrganic= (yes: gamemd's
//   organic non-teleporters die) and .KillTeleporters= (no);
//   Chrono_Curtained: Chronosphere.AffectsIronCurtain= (no: gamemd skips
//   the curtained).
SuperWeaponTypeClass const * Warp_Sphere(SuperClass const * warp);
AnimTypeClass * Chrono_Anim(SuperClass const * sphere, AnimTypeClass * anim);
int Chrono_Anim_Height(SuperWeaponTypeClass const * sphere, int height);
AnimTypeClass * Chrono_Blast(SuperClass const * warp, bool destination, AnimTypeClass * anim);
int Chrono_Reach(SuperClass const * warp);
bool Chrono_Covers(SuperClass const * warp, CellStruct const & by);
bool Chrono_Leaves(SuperClass const * warp, TechnoClass const * foot);
bool Chrono_Kills(SuperClass const * warp, TechnoTypeClass const * type, bool kill);
bool Chrono_Curtained(SuperClass const * warp, bool curtained);
// - Chronoshifted buildings (Ares 0.2): Chrono_Building_Mode answers how
//   the warp takes a building: 0 not (another kind, dead or in limbo,
//   Chronoshift.Allow=no, Warpable=no without .AffectsUnwarpable=, iron
//   curtained without .AffectsIronCurtain=, building up or selling, a
//   house SW.AffectsHouse= leaves, or SW.AffectsTarget= without buildings
//   or, for one taken as a vehicle, without units), 1 as a building, 2 as
//   a vehicle (Chronoshift.IsVehicle=yes with
//   Chronosphere.ReconsiderBuildings=yes; with
//   Chronosphere.AffectsUndeployable=yes any building with UndeploysInto=,
//   SW.AffectsTarget= not asked). Chrono_Collect notes each such building
//   once as the walk meets it in a cell of the area; Chrono_Shift_Buildings
//   then moves them, in that order, by the warp's offset (its cell less
//   ChronoMapCoords): each leaves the map (Limbo) and comes back at its
//   cell moved, else (a vehicle) at the nearest place within
//   Chrono_Search_Rings rings, else at its own cell, then destroyed (its
//   full strength from C4Warhead, defences ignored) with
//   Chronosphere.BlowUnplaceable=yes (default).
int const Chrono_Search_Rings = 8;
int Chrono_Building_Mode(SuperClass const * warp, BuildingClass const * building);
void Chrono_Collect(SuperClass const * warp, ObjectClass * object);
void Chrono_Shift_Buildings(SuperClass * warp, CellStruct const & cell);
bool Own_Anim(SuperWeaponTypeClass const * type);
AnimTypeClass * Type_Anim(SuperClass const * super, AnimTypeClass * given, bool heightGiven, int & height);
void Reset_Super_Kinds();

// "Remappable Walls" (Type 2): the colour scheme a Wall=yes overlay is
// drawn in (CellClass::DrawOverlay): the scheme of the house the cell's
// WallOwnerIndex names, else `current` (gamemd: the player's always).
int Wall_Scheme(int owner, int current);

// "Summoned Airstrikes No Longer Dependent On SovParaDropInf" (Type 2):
// true in the series when that list is empty (`count` 0): the airstrike
// (AirstrikeClass::Launch) passes no passenger type (-1) instead of
// reading the list's first entry; it carries none anyway.
bool Airstrike_Without_Paradrop(int count);

// "Destroyable Cliffs" (Type 2): any blast of positive damage (MapClass::
// DamageArea) on a destroyable cliff cell collapses it into a ramp
// (MapClass::DestroyCliff) when a roll of 0 to 99 (the scenario's random
// numbers) is below [CombatDamage] CollapseChance; gamemd lets only the
// railgun's and the sonic wave's paths do it. Modelled: the blast's cell
// is the one asked.
void Collapse_Cliff(CellClass * cell, int damage);

// "Mirage Logic with Turrets/Barrels" (Type 2): true in the series for a
// vehicle the player sees as its disguise (not clearly visible to the
// player, a disguise other than its own type): the shape drawing
// (UnitClass::DrawAsSHP) draws its body as the disguise without its own
// turret and barrel (gamemd drew them over the disguise).
bool Turret_Disguised(UnitClass const * unit);

// "Cloakable AircraftTypes and BuildingTypes" (Type 2): true in the
// series: the aircraft's and the building's constructors take the type's
// Cloakable= (gamemd: the vehicle's and the soldier's only), as Alpha 5
// does; gamemd's cloaking takes it from there. "AircraftTypes will
// decloak when told to attack" is the page's account of how that plays
// (not built apart).
bool Cloakable_Any();

// "Alternate Theater Art For BuildingTypes" (Type 2): the first letter
// of a NewTheater=yes image name as the theater-letter rule reads it
// (both copies: ObjectTypeClass's art load and ImageName_
// SetTheaterLetter, which the buildups take), `first` folded to lower
// case: any letter a to z counts as g, so the second letter (a or t)
// takes the theater's letter, the G fallback after; gamemd: g, n, c and
// y only. Without the series `first` as it is. Modelled: the shared copy
// (animations and overlays too) as the art load's.
char Theater_First_Letter(char first);

// "Disappearing Ivan Bombs" (Type 1), in the series (gamma2bomb.cpp):
// Move_Bomb puts `from`'s bomb on `to` (its BombVisible with it; nothing
// when `to` has one already): a vehicle deploying into a building
// (UnitClass::TryToDeploy) and a building undeploying into a vehicle
// (BuildingClass::Mission_Selling) take it along, where gamemd disarms it
// as the old object goes. Keep_Bomb is true when a building changing
// owner (BuildingClass::SetOwningHouse) keeps its bomb (gamemd disarms it
// unless CanBeOccupied=yes). Sold_Bomb sets off the bomb of a vehicle or
// building being sold (FootClass::Sell, BuildingClass::Mission_Selling)
// and is true when there was one: the bomb's damage and warhead (Gamma
// 1's IvanBomb.* keys, else the rules') where it stood, its explosion
// animation, the bomb harmless. Modelled: the bomb goes off once the
// object has left the map (after Limbo), so the blast reaches what is
// around it, never the object sold, whose sale is paid as before; a
// bridge repair hut's bridge is not asked about (huts are not sold).
void Move_Bomb(ObjectClass * from, ObjectClass * to);
bool Keep_Bomb();
bool Sold_Bomb(TechnoClass * techno);

// The warheads' new keys (gamma2warheads.cpp), read by Read_Warhead_Type
// (Library::Read_Warhead_Type; a later read without a key keeps it):
// Malicious= (boolean, default yes), PreImpactAnim= (an animation, none
// or empty for none) and KillDriver= (boolean, default no).
void Read_Warhead_Type(WarheadTypeClass const * warhead, INIClass * ini);

// "Non-Malicious Warheads": Malicious is false in the series for a
// warhead with Malicious=no: the player's ore miner it damages is not
// announced (EVA_OreMinerUnderAttack; UnitClass::ReceiveDamage, and
// through Hit_By for a deployed miner, HouseClass::BuildingUnderAttack).
// Hit_By notes the warhead damaging a building around its owner's
// BuildingUnderAttack and gives the one noted before; Miner_Alert_Quiet
// is true while a non-malicious one is noted. Modelled: the radar event
// stays (the page names the announcement only); the temporal weapon's
// warp keeps gamemd's.
bool Malicious(WarheadTypeClass const * warhead);
WarheadTypeClass const * Hit_By(WarheadTypeClass const * warhead);
bool Miner_Alert_Quiet();

// "PreImpactAnim": a projectile whose warhead has PreImpactAnim= shows
// that animation where it lands and goes off when the animation ends
// (BulletClass's follow-up animation, as gamemd's NUKEBALL for the
// warhead NUKE). Pre_Impact_Anim is true in the series for a warhead
// with the key, the animation in `anim` (null for none). Pre_Impact
// (BulletClass::AI, before the NUKE test) is true when it decided:
// NUKE keeps its flash and radar event; with an animation `waits` is
// set. Without the key gamemd's NUKE logic runs.
bool Pre_Impact_Anim(WarheadTypeClass const * warhead, AnimTypeClass ** anim);

// IronCurtain.Cap= of a warhead (integer, -1 without the key or out of
// the series) and IronCurtain.Modifier= of a techno type (a multiplier,
// 100%; read by Read_Techno_Type): see Gamma1::Curtain_After_Damage.
int Curtain_Cap(WarheadTypeClass const * warhead);
double Curtain_Modifier(TechnoTypeClass const * type);

// EMP (gamma2emp.cpp; Gamma 1's EMP with 0.2's changes, in Gamma1::
// Apply_EMP). [TechnoType] EMP.Modifier= (a multiplier, 100%):
// Emp_Duration scales a positive EMP.Duration= by it before Gamma 1's
// counter rule (none when it comes to nothing); a Verses of 0% against
// the armor gives no EMP. EMP.Threshold= (yes 1, no 0, inair -1 the
// default, or frames): Emp_Destroys after the lock is set: above 0 when
// the lock exceeds it; below 0 when the techno is in the air (not
// parachuting) and the lock exceeds its negation; 0 never. Emp_Destroy,
// after the pulse's loop: a crash for one in the air that can, else a
// hit of its whole health ignoring defences; Gamma 1's crash of an
// aircraft in the air as a lock starts gives way to the threshold.
// Buildings under EMP: Emp_Unpowered (HouseClass::UpdatePower) a power
// plant gives no power, Emp_Changed (the lock's start, end and Gamma 1's
// waking) has the house count its power again; Factory_Stopped
// (FactoryClass::Update) holds production while every building of the
// house that makes the object's kind (naval yards for naval units) is
// under EMP. Spy satellites and radars already stop in gamemd (UpdateSpySat
// and UpdateRadar ask the lock). Modelled: a factory's kind as
// BuildingTypeClass::Factory names it; the documentation's "frames
// exceed" is read as more than.
void Read_Emp(TechnoTypeClass const * type, INIClass * ini);
double Emp_Modifier(TechnoTypeClass const * type);
int Emp_Threshold(TechnoTypeClass const * type);
int Emp_Duration(TechnoClass const * techno, int duration);
bool Emp_Destroys(TechnoClass const * techno, int frames);
void Emp_Destroy(TechnoClass * techno, WarheadTypeClass * warhead, TechnoClass * firer);
bool Emp_Unpowered(BuildingClass const * building);
void Emp_Changed(TechnoClass * techno);
bool Factory_Stopped(FactoryClass const * factory);
void Reset_Emp();
bool Pre_Impact(BulletClass * bullet, bool * waits);

// The warhead keys forgotten (Reset).
void Reset_Warheads();

// New keys of the weapons and the techno types (gamma2types.cpp), read
// by Read_Weapon_Type and Read_Techno_Type (Library's readers; a later
// read without a key keeps it). "LaserThickness": a laser of a weapon
// with IsHouseColor=yes and LaserThickness= above 0 is drawn that wide
// (Laser_Thickness, after gamemd's 2 and the prism tower's 3 and 5 in
// TechnoClass::Fire; the page: "the same bugs as the NPatch version,
// only works with IsHouseColor=yes"). "Chronoshift.Allow" (default yes):
// Chrono_Allowed is false for a type with Chronoshift.Allow=no, which
// the Chronosphere's warp leaves where it is, untouched (SuperClass::
// Launch; a living one is not killed either). "VoiceIFVRepair" (a sound;
// default the rules' [AudioVisual] VoiceIFVRepair for [FV], else none):
// Repair_Voice is true in the series when an IFV (Gunner=yes, or the type
// named FV) answers an order with a repairing weapon (Damage below 0;
// TechnoClass::VoiceAttack), `voice` then the type's VoiceIFVRepair=, else
// the default (none: its VoiceAttack= list); gamemd: FV alone, the rules'
// voice. Reset_Types forgets the keys (Reset).
void Read_Weapon_Type(WeaponTypeClass const * weapon, INIClass * ini);
void Laser_Thickness(LaserDrawClass * laser, WeaponTypeClass const * weapon);
void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini);
bool Chrono_Allowed(TechnoTypeClass const * type);
// "[BuildingType] Chronoshift.IsVehicle" (default no; Ares 0.2): the
// Chronosphere's warp with Chronosphere.ReconsiderBuildings=yes takes such
// a building as a vehicle (Chrono_Building_Mode).
bool Chrono_Is_Vehicle(TechnoTypeClass const * type);
bool Repair_Voice(TechnoClass const * techno, WeaponTypeClass const * weapon, int * voice);
void Reset_Types();

// "Radar Jammers" (gamma2jammers.cpp): [TechnoType] RadarJamRadius=
// (cells), read by Read_Jammer (from Read_Techno_Type). A living object
// on the map with a radius above 0 jams every Radar=yes and SpySat=yes
// building of a house not allied to its owner whose centre is within
// the radius of its place: the building does not count when its house
// counts its radar and its spy satellite (HouseClass::UpdateRadar and
// UpdateSpySat; another unjammed one still does); nothing else about it
// changes. Jam_Changed (HouseClass::Update, before the radar recount) is
// true when the house's jammed buildings differ from its last answer,
// which asks for the recount; Jammed tells a building jammed by that
// answer. The jammers are listed once a frame; without the key anywhere
// nothing is done. Jam_Radius gives a type's radius (0 without).
// Modelled: the distance is the straight line on the ground (X and Y),
// to the building's centre.
void Read_Jammer(TechnoTypeClass const * type, INIClass * ini);
int Jam_Radius(TechnoTypeClass const * type);
bool Jam_Changed(HouseClass * house);
bool Jammed(BuildingClass const * building);
void Reset_Jammers();

// Keys 0.2 renamed (MIG and the pages), read under the new names in
// series 2 by Gamma 1's readers (the old names no more): Deployed.Damage=
// as Damage.Deployed= (0.2p2), Survivor.PilotCount= as Survivor.Pilots=,
// Secret.RequiredHouses= and .ForbiddenHouses= as SecretLab.*=,
// Nuke.Sound= as SW.ActivationSound=, GenericWarhead.Warhead= and
// .Damage= as SW.Warhead= and SW.Damage=, SW.Deliver= and
// SW.DeliverBuildups= as Deliver.Types= and Deliver.Buildups=. Changed:
// IvanBomb.Image= is given without .shp (added), File.LoadScreen= is a
// plain name (no %s), AllowParallelAIQueues= defaults to yes.

// Gamma 2's state back to none (Library::Clear).
void Reset();

} // namespace Gamma2
} // namespace Library
