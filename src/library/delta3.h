#pragma once

// Library Delta 3: Phobos 0.3 and 0.3.0.1 (2023-01 to 07), series P3
// (docs/LIBRARIES.md "Delta 3"): 0.3's fixes of the game's own behaviour
// (delta3fixes.cpp). Delta 3's changes to Delta 2's keys stay with them
// (delta2*.cpp by Delta_Series()). This header is read by gamemd's own
// files: forward declarations only (VC6).

#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class AnimClass;
class AnimTypeClass;
class BuildingClass;
class BuildingTypeClass;
class CCINIClass;
class ConvertClass;
class LightConvertClass;
class ObjectClass;
class ObjectTypeClass;
class RLEBlitter;
class Surface;
class FacingClass;
class Randomizer;
class TacticalClass;
struct SHPStruct;
class UnitClass;
class UnitTypeClass;
class VoxelAnimTypeClass;
class BulletClass;
class BulletTypeClass;
class CellClass;
class FootClass;
class HouseClass;
class INIClass;
class InfantryClass;
class InfantryTypeClass;
class SuperClass;
class SuperWeaponTypeClass;
class TechnoClass;
class TechnoTypeClass;
class TerrainClass;
class TerrainTypeClass;
class TiberiumClass;
class WarheadTypeClass;
class WeaponTypeClass;
class WWMessageBox;
struct WeaponStruct;
struct ScriptActionNode;
class TeamClass;
class TActionClass;
class TEventClass;

namespace Library {
namespace Delta3 {

// Delta_Series() is 3 or more.
bool In_Series();

// Foundation=0x0 on a TerrainType: no cells (the executable's row 21 has
// no end and runs on past the table); else stock.
CellStruct * Terrain_Foundation(int foundation, CellStruct * stock);
// An IsAnimated= TerrainType animates without SpawnsTiberium=.
bool Animated_Terrain(TerrainTypeClass const * type);
// The cell's tree is RadarInvisible=: no tree colour on the radar.
bool Radar_Hidden_Terrain(CellClass const * cell);
// The part of a map before [Map] has no [PreviewPack]: the preview is
// read from the whole map.
bool Preview_After_Map(INIClass & head);
// A self-healing building above ConditionYellow again leaves its damaged
// animations, as a repair does.
void After_Self_Heal(TechnoClass * techno, int before);
// The self-heal sign moves with PixelSelectionBracketDelta= as the
// health pips do.
int Heal_Pip_Lift(TechnoClass const * techno);

// A Burst weapon's laser, electric bolt and beams from the side its
// projectile left (the burst index before the step; TechnoClass::Fire):
// noted before the step, swapped in for the effects (true) and back.
void Note_Burst(TechnoClass const * techno);
void Effect_Burst(TechnoClass * techno, bool start);
// A building's laser after the weapon firing (its Secondary too), not
// its first.
WeaponTypeClass * Laser_Weapon(TechnoClass * techno, WeaponTypeClass * weapon);
// A building target's TargetCoordOffset= in the lead aim (the fire angle,
// the target lines).
void Building_Aim(AbstractClass const * target, CoordStruct * aim);
// The railgun's end where its projectile aims: a building's
// TargetCoordOffset=, a bridge's height.
CoordStruct * Railgun_End(AbstractClass * target, CoordStruct * result);
// The nuke's carrier and payload with their weapon's Bright=.
bool Nuke_Bright(WeaponTypeClass const * weapon, bool stock);
// A projectile keeps its firer's house once the firer is gone.
void Firer_Gone(BulletClass const * bullet);
HouseClass * Bullet_House(BulletClass const * bullet);
void Forget_Bullet(BulletClass const * bullet);
// An animation without an owner takes the house (explosions, trailers,
// the Play Anim action, a bomb's).
void Own_Anim(AnimClass * anim, HouseClass * house);
// An open-topped transport's range from a passenger's
// OpenTransportWeapon=, not its turret weapon.
WeaponStruct * Open_Weapon(FootClass * passenger);
// Nested passengers die by the transport's killer, not by themselves.
TechnoClass * Nested_Killer(TechnoClass * source, TechnoClass * passenger);
// The EMPulse cannon's projectile carries its weapon (its radiation).
void Pulse_Weapon(BulletClass * bullet, WeaponTypeClass * weapon);
// The tables cleared (Library::Clear).
void Read_General(CCINIClass * ini);
bool Laser_Thick();
LightConvertClass * Unit_Convert(UnitClass const * unit, LightConvertClass * stock);
void Read_Anim_Type(AnimTypeClass const * type, INIClass * ini);
int X_Draw_Offset(AnimTypeClass const * type);
void Note_Ring(TechnoClass const * techno, AnimClass const * ring, int raise, bool building);
void Restore_Ring(TechnoClass * techno);
// A vehicle deployed into a building (Delta 1's Deployed): the ring noted
// for it is the building's, raised as CaptureUnit raises one over a
// building (its Height= in levels).
void Move_Ring(TechnoClass const * from, BuildingClass const * to);
void Forget_Ring(TechnoClass const * techno);
void Read_Muzzle_Flashes(BuildingTypeClass const * type, INIClass * art, char const * image);
Point2D const * Muzzle_Flash(BuildingTypeClass const * type, int index);
RLEBlitter * Lucent_RLE(ConvertClass const * convert, int translucency, RLEBlitter * stock);
void Forget_Convert(ConvertClass const * convert);
void Reset_Draw();
bool Naval_On_Land(BuildingTypeClass const * type);
bool Deploy_Sound(bool finished);
bool Grinder_Takes(BuildingTypeClass const * type, TechnoClass const * techno);
bool Engineer_Grinds(InfantryClass const * engineer, BuildingClass const * building);
bool Grinder_Refuses(UnitClass const * unit, ObjectClass const * object);
int Modified_Speed(FootClass const * foot, int speed);
void Unit_Kill_Events(TechnoClass * techno, bool culprit);
void Read_Deploy_Weapon(TechnoTypeClass const * type, INIClass * ini);
int Deploy_Fire_Weapon(UnitClass * unit, AbstractClass * target, int index);
void Deploy_Fired_Once(UnitClass const * unit, WeaponTypeClass const * weapon);
bool Deploy_Cooling(UnitClass const * unit);
void Forget_Deploy(TechnoClass const * techno);
int Infantry_Weapon(InfantryClass const * infantry, AbstractClass * target, int stock);
// Batch d-7a (0.3.0.1): a cloaked vehicle's DecloakToFire= deploy weapon
// (Deploy_Fire_Decloak, from Delta 2's deploy fire with GetFireError's
// answer: true when it decloaked); a deployed building the mind control
// cannot hold freed with the MindClearedSound (Deployed_Control, after
// Delta 1's Deployed in UnitClass::TryToDeploy).
bool Deploy_Fire_Decloak(UnitClass * unit, int error);
bool Deployed_Control(BuildingClass * building);
// Batch d-7b: DeployingAnim.AllowAnyDirection=, .KeepUnitVisible=,
// .ReverseForUndeploy=, .UseUnitDrawer= (UnitClass::Deploy, DrawIt,
// Undeploy and the deploy animation's making).
void Read_Deploying_Anim(TechnoTypeClass const * type, INIClass * ini);
bool Deploys_Any_Way(UnitClass const * unit);
bool Deploy_Visible(UnitClass const * unit);
bool Undeploy_Reversed(UnitClass const * unit);
bool Deploy_Anim_Remapped(UnitClass const * unit);
// Batch d-7b, art Image= for every TechnoType (delta3art.cpp): [General]
// ArtImageSwap= (Read_Art_Rules); Swap_Image before a type's art loads,
// Restore_Image after them.
void Read_Art_Rules(CCINIClass * ini);
void Swap_Image(ObjectTypeClass * type);
void Restore_Image(ObjectTypeClass * type);
void Reset_Art();

// Batch d-8a, the sidebar and tooltips (delta3sidebar.cpp). The power
// delta counter: uimd.ini [Sidebar] PowerDelta.Show=,
// .ConditionYellow= (75%), .ConditionRed= (100%) and [ToolTips]
// PowerLabel=, PowerBlackoutLabel= (Read_UI_Keys, read once from
// UIMD.INI); [Side] Sidebar.PowerDelta.Offset=, .ColorGreen=,
// .ColorYellow=, .ColorRed=, .ColorGrey=, .Align= (Read_UI_Rules).
// Power_Delta answers the player's output less drain and its colour
// (green, yellow past ConditionYellow= of the output drained, red past
// ConditionRed=, yellow with neither output nor drain, grey under a
// power blackout); Draw_Power_Delta draws it beside the credits
// (TabDataClass::Draw), Power_Changed asks for the redraw.
// Build_Frames: TechnoClass::TimeToBuild for a type and a house (-1 out
// of the series), the extended tooltips' build time. Tip_Background
// fills a tooltip's box ([AudioVisual] and [Side]
// ToolTip.Background.Color=, .Opacity=, .BlurSize=; RA2MD.INI [Phobos]
// ToolTipBlur=), Tip_Wrap the width its text is drawn wrapped at
// (MaxWidth= with the extended tips, as it was measured). Quicksave
// saves a campaign or skirmish game (the Quicksave hotkey,
// Add_UI_Commands; Quick_Save the save, a seam).
enum PowerState { PowerGreen = 0, PowerYellow = 1, PowerRed = 2, PowerGrey = 3 };
void Read_UI_Keys(INIClass * ui);
void Read_UI_Rules(CCINIClass * ini);
bool Power_Delta(int * delta, int * state);
bool Power_Changed();
void Draw_Power_Delta();
int Build_Frames(TechnoTypeClass const * type, HouseClass const * house);
void Tip_Background(Surface * surface, RectangleStruct const & box);
int Tip_Wrap(int stock);
bool Quicksave();
void Add_UI_Commands();
void Reset_Sidebar();

// Batch d-8b, the placement preview and loading screens
// (delta3preview.cpp). [AudioVisual] PlacementPreview= (no),
// PlacementPreview.Translucency= (75), PlacementGrid.Translucency= (0)
// and RA2MD.INI [Phobos] ShowPlacementPreview= (yes) (Read_Preview_Rules);
// [BuildingType] PlacementPreview= (yes), PlacementPreview.Shape=,
// .ShapeFrame=, .Offset= (0,-15,1), .Remap= (yes), .Palette=,
// .Translucency= (Read_Preview_Keys). Preview_Of answers what
// Draw_Placement_Preview draws for the building being placed
// (TacticalClass::DrawPlacement's pass without alpha); Grid_Translucency
// the placement grid's translucency bits (CellClass::DrawPlacement).
// Campaign_PCX and Draw_Campaign_Screen: a campaign's PCX background;
// Observer_Screen puts LS<size>OBS.PCX in `name` when there is one.
struct PreviewDraw
{
	SHPStruct * Shape;
	int Frame;
	ConvertClass * Convert;
	unsigned Flags;
	Point2D Where;
	int ZAdjust;
};
void Read_Preview_Rules(CCINIClass * ini);
void Read_Preview_Keys(TechnoTypeClass const * type, INIClass * ini);
unsigned Grid_Translucency();
bool Preview_Of(TacticalClass const * tactical, PreviewDraw * draw);
void Draw_Placement_Preview(TacticalClass const * tactical);
bool Campaign_PCX(char const * name);
void Draw_Campaign_Screen(Surface * surface, RectangleStruct const & area, char const * name);
bool Observer_Screen(char const * size, char * name, unsigned length);
void Reset_Preview();

// Batch d-8c, the developer tools (delta3debug.cpp). Hotkeys
// (Add_Debug_Commands): DisplayDamageNumbers (with [GlobalControls]
// DebugKeysEnabled=) shows the damage technos take as rising numbers
// (Note_Damage: ObjectClass::ReceiveDamage and Delta 2's shields; red, blue
// against a shield; healing green, cyan); FrameByFrame and FrameStep1 to
// FrameStep60 hold the logic of a campaign or skirmish (Frame_Held, the
// main loop) but for the frames stepped. Dump_More: Dump Object Info's
// target, team and AI triggers, production and money (Delta 2's dump).
// The sync log (0.3.0.1): in a network game (Sync_Notes, Read_Debug_Rules)
// the scenario generator's calls (Note_Random, Hush_Randoms around a
// ranged call's own draws) and target, destination and facing changes
// (Note_Target, Note_Facing) are kept, the last ones, and printed after
// the sync log's own lines (Print_Sync_Notes).
extern bool Sync_Notes;
void Read_Debug_Rules(CCINIClass * ini);
void Add_Debug_Commands();
bool Damage_Numbers();
void Note_Damage(ObjectClass const * object, int amount, bool shield);
bool Frame_Held();
void Note_Random(Randomizer const * from, void const * caller, int min, int max, int result, bool ranged);
void Hush_Randoms(bool on);
void Note_Target(TechnoClass const * techno, AbstractClass const * target, bool destination);
void Note_Facing(FacingClass const * facing, int value);
int Sync_Note_Count(bool randoms);
void Print_Sync_Notes(void (*print)(void * context, char const * line), void * context);
int Dump_More(TechnoClass const * techno, char * out, unsigned size);
void Reset_Debug();

// Batch d-9a, the AI's team script actions (delta3scripts.cpp;
// Script_Step after Delta 2's in TeamClass's script step). Attacks
// 10000-10017 and moves 10050-10061 on a Target Type# (1 to 36) or an
// [AITargetTypes] list (Read_Script_Rules; the Ares keys the groups ask
// about from Read_Target_Keys), 10102 regroup around the leader,
// 12000-12002 and 14000 for the next attack or move, 14001-14003, timed
// jumps 16000-16002 (Team_Jumps, TeamClass::Update before the step),
// 16003 and 16004 ([AIScriptsList]), and from Delta 4 16005 back to the
// script 16004 replaced. Note_Kill (ObjectClass::
// ReceiveDamage's death) tells a team its member killed its target;
// Team_Gone (~TeamClass) drops a team's state.
void Read_Script_Rules(CCINIClass * ini);
// Whether the [AITargetTypes] list of key number `index` names `id`
// (Delta 4's trigger event 605).
bool In_Target_List(int index, char const * id);
void Read_Target_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Script_Step(TeamClass * team, ScriptActionNode const & node, bool firstPass);
void Team_Jumps(TeamClass * team);
void Note_Kill(ObjectClass const * victim, ObjectClass const * attacker);
void Team_Gone(TeamClass const * team);
int Team_States();
void Reset_Scripts();
void Reset_Deploy();
void Read_AI_Rules(CCINIClass * ini);
void Read_Curtain_Type(TechnoTypeClass const * type, INIClass * ini);
int Gate_Axis(BuildingTypeClass const * type);
bool Gate_Links_Wall(CellClass const * cell, int overlay, int facing);
void Gate_Walls(BuildingTypeClass const * type, CellStruct const & here);
int Building_Count(HouseClass const * house, TechnoTypeClass const * object, int stock);
bool Radial_Visible(BuildingClass const * building);
void Keep_Iron_Curtain(TechnoClass const * from, TechnoClass * to);
void Deploy_Elsewhere(UnitClass * unit);
int Retry_Answer(WWMessageBox & box, WideChar const * ask, WideChar const * yes, WideChar const * no);
bool Retry_Loaded();
void Retint_Cells();
// Delta 4: the frame's retint rebuild, once after its logic (the main loop).
void Pending_Retint();
void Reset_Light();
void Read_Jumpjet_Rules(CCINIClass * ini);
void Read_Jumpjet_Type(TechnoTypeClass const * type, INIClass * ini);
// Batch d-7b: [JumpjetControls] as the types' defaults and
// JumpjetAllowLayerDeviation= (Read_Jumpjet_Keys); Layer_Deviates for
// JumpjetLocomotionClass::In_Which_Layer (false: the air layer only).
void Read_Jumpjet_Keys(TechnoTypeClass * type, INIClass * ini);
bool Layer_Deviates(TechnoClass const * techno);
bool Jumpjet_Turns(ObjectClass const * object);
void Jumpjet_Sensors(FootClass * foot, CellStruct const & cell);
CellStruct Sensors_Cell(TechnoClass const * techno, CellStruct const & stock);
void Forget_Sensors(TechnoClass const * techno);
void Reset_Jumpjet();

// Phobos' Affected House lists (delta3warheads.cpp): the bits (the
// firer's own house, its allies, the rest); House_Mask, a list's bits
// (none, owner/self, allies/ally, team, enemies/enemy, all; -1 for any
// other word); House_Affected, whether `other` is among those of `house`
// (no house: no).
enum { HousesOwner = 1, HousesAllies = 2, HousesEnemies = 4, HousesAll = 7 };
int House_Mask(char * value);
bool House_Affected(int mask, HouseClass const * house, HouseClass const * other);

// Warheads (0.3; delta3warheads.cpp). Read_Warhead reads
// TransactMoney.Display= (.AtFirer=, .Houses=, .Offset=),
// DetonateOnAllMapObjects= (.AffectTargets=, .AffectHouses=,
// .AffectTypes=, .IgnoreTypes=, .RequireVerses=), NotHuman.DeathSequence=,
// AllowDamageOnSelf=, DecloakDamagedTargets=, ShakeIsLocal= and LaunchSW=
// (.RealLaunch=, .IgnoreInhibitors=, .IgnoreDesignators=).
// Shake_Here: whether BulletClass::Detonate shakes the screen (with
// ShakeIsLocal=, only for a detonation within the tactical view).
// Damages_Self: MapClass::DamageArea and BuildingClass::ReceiveDamage let
// the warhead hurt its firer without DamageSelf=. Decloaks: whether
// TechnoClass::ReceiveDamage uncloaks what it hurts. Death_Sequence: the
// NotHuman= soldier's death (Die1 to Die5; `stock` Die1). Detonate_On: the
// warhead going off on a techno with no projectile (MapClass's area
// damage, the damage animation, Delta 1's and Delta 2's keys; Delta 2's
// Crit.Warhead=; nested at most 8 deep). Detonated (BulletClass::Detonate,
// after Delta 2's keys): the money text over the place or the firer for
// the houses listed (Gamma 7's rising text, the offset in pixels), and
// DetonateOnAllMapObjects=: Detonate_On with the bullet's damage on every
// techno standing on the map (not sinking or crashing) of the kinds and
// houses (when the firing house is known) given, of the types listed if
// any, not of those ignored, the warhead's Verses not 0 when required;
// not again from those detonations. LaunchSW= (both detonations): the
// house's weapons listed go off at the cell (.IgnoreInhibitors=,
// .IgnoreDesignators= for Ares' SW.Inhibitors= and SW.Designators=;
// .RealLaunch=: only those the house has, Money.Amount= given or taken,
// one it cannot pay for left out; the charge left as it is).
void Read_Warhead(WarheadTypeClass const * warhead, INIClass * ini);
bool Shake_Here(WarheadTypeClass const * warhead, CoordStruct const & coords);
bool Damages_Self(WarheadTypeClass const * warhead);
bool Decloaks(WarheadTypeClass const * warhead);
int Death_Sequence(WarheadTypeClass const * warhead, int stock);
void Detonate_On(WarheadTypeClass * warhead, int damage, TechnoClass * target, TechnoClass * firer);
// Detonate_On's work at a point (Delta 4's ExtraWarheads=).
void Detonate_At(WarheadTypeClass * warhead, int damage, CoordStruct const & where, TechnoClass * firer,
	HouseClass * house, AbstractClass * target);
void Detonated(BulletClass * bullet, CoordStruct const & coords);
// Phobos' warhead effects without the damage (Detonate_At's and Delta 4's
// damage areas): Delta 1's, TransactMoney.Display=, LaunchSW=, Delta 2's.
void Warhead_Effects(WarheadTypeClass * warhead, CoordStruct const & where, TechnoClass * firer, HouseClass * house,
	AbstractClass * target);
void Reset_Warheads();

// Weapons (0.3; delta3weapons.cpp). Read_Weapon reads CanTarget=,
// CanTargetHouses=, AreaFire.Target=, Burst.Delays=, FeedbackWeapon= and
// IsSingleColor=. Can_Target (TechnoClass::GetFireError: else illegal):
// whether the weapon may fire at the target: a techno of a kind listed
// (infantry; units: vehicles and aircraft; buildings), a place with none
// (a cell, or an object not a techno, by what stands in its cell, on a
// bridge's deck first) only with `empty`; land or water, when the list
// names either, the target's surface (a bridge is land); the techno's
// house among CanTargetHouses='s; an AreaFire= weapon's given target is
// not held (its shot goes elsewhere). Pick_Weapon (TechnoClass::
// SelectWeapon, after the fixed choices: no ammo, several turrets, the
// open-topped weapon, Gattling): the one weapon that may fire at the
// target when only one may, else -1. Burst_Delay (TechnoClass::GetROF,
// within a salvo, before a vehicle's BurstDelayN=): the delay after the
// shot, the last given for the shots past the list, -1 (gamemd's) for
// none, a negative delay or an aircraft. Area_Target (TechnoClass::Fire,
// an AreaFire= weapon, after gamemd's cell under the firer): self, the
// firer as its target (held, false, unless CanTarget= and
// CanTargetHouses= allow it and the warhead's Verses against it are not
// 0); random, a cell within Range picked from those Can_Target allows
// (sync random; none: false, no shot). Feedback (TechnoClass::Fire, the
// shot made): FeedbackWeapon= goes off on the firer by Detonate_On (its
// Damage, the firer its source: hurt only by an AllowDamageOnSelf=
// warhead), or, from an open-topped transport, on the transport when it
// has FireInTransport=. Single_Color (TechnoClass::CreateLaser and Fire):
// IsSingleColor=, a house-colour laser in LaserInnerColor (outer at half,
// as the house colour's; Thickness 2 from a unit).
void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini);
bool Can_Target(TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target);
int Pick_Weapon(TechnoClass const * techno, AbstractClass * target, WeaponTypeClass const * primary,
	WeaponTypeClass const * secondary);
int Burst_Delay(TechnoClass const * techno, WeaponTypeClass const * weapon);
bool Area_Target(TechnoClass * firer, WeaponTypeClass const * weapon, AbstractClass ** target, CoordStruct * aim);
void Feedback(TechnoClass * firer, WeaponTypeClass const * weapon);
bool Single_Color(WeaponTypeClass const * weapon);
void Reset_Weapons();

// TechnoTypes (0.3, batch d-3a; delta3technos.cpp). Read_Techno reads
// NoSecondaryWeaponFallback=, ForceWeapon.Naval.Decloaked=,
// InitialStrength=, [Building] InitialStrength.Cloning= (a share or
// "low,high", in percents too) and the art's <weapon>FLH.BurstN=
// (PrimaryFire, SecondaryFire or, with several turrets, WeaponN; each
// with its Elite key, which falls back to the plain one; from N = 0 until
// neither is given). No_Secondary_Fallback (TechnoClass::SelectWeapon):
// the secondary is not taken for a target the primary cannot hurt (Verses
// 0), for one in the air the secondary's AA reaches, nor by CanTarget=
// (Pick_Weapon); the choices that always take it stand (no ammo, the
// open-topped weapon, deployed fire, draining, locomotor and electric
// assault warheads, overpowered buildings, C4, AreaFire on unload,
// kamikaze, LandTargeting=2, naval targeting, several turrets, Gattling).
// Naval_Decloaked (TechnoClass::SelectNavalTargeting): the weapon
// ForceWeapon.Naval.Decloaked= names against an Underwater= techno that
// is not cloaked, else -1. Initial_Strength (the four constructors): the
// type's InitialStrength= (at most Strength), else Strength.
// Cloned_Strength (BuildingClass::KickOutUnit, each vat's copy): the
// copy's health from the vat's InitialStrength.Cloning= (a sync-random
// share between the two; at least 1, at most Strength). Burst_FLH
// (TechnoClass::GetFLH): the offset for the shot (CurrentBurstIndex),
// elite or not, in place of the weapon's and with no mirroring of every
// second shot; false without one.
void Read_Techno(TechnoTypeClass const * type, INIClass * ini);
bool No_Secondary_Fallback(TechnoClass const * techno);
int Naval_Decloaked(TechnoClass const * techno, TechnoClass const * target);
int Initial_Strength(TechnoTypeClass const * type);
void Cloned_Strength(BuildingClass const * vat, ObjectClass * copy);
bool Burst_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * flh);
void Reset_Technos();

// TechnoTypes (0.3, batch d-3b; delta3transports.cpp). Read_Transport
// reads PassengerDeletion.Rate= (frames; 0: none), .Rate.SizeMultiply=
// (yes), .Soylent=, .SoylentFriendlies=, .ReportSound=, .Anim=;
// Passengers.SyncOwner=, .SyncOwner.RevertOnExit= (yes); AutoFire=,
// AutoFire.TargetSelf=; OpenTopped.RangeBonus=, .DamageMultiplier=,
// .WarpDistance= (the rules' when not given), .IgnoreRangefinding=,
// .AllowFiringIfDeactivated= (yes); AutoDeath.Behavior= (kill, vanish or
// sell; none: off), .OnAmmoDepletion=, .AfterDelay= (frames); and
// Explodes.KillPassengers= (yes). Update_Techno (TechnoClass::Update;
// true when the object was killed or removed): a synced passenger that
// has left gets its old owner back (RevertOnExit=); the passenger aboard
// longest goes after Rate frames (times its Size= with SizeMultiply=),
// played out with the sound and animation, its grinder refund (with
// those it carries) to the transport's owner with Soylent= (friends' only
// with SoylentFriendlies=); with no target, AutoFire= targets its own
// cell (TargetSelf=: itself); AutoDeath= kills it (the C4 warhead, no
// one's), removes it (vanish) or sells a building with a build-up (no
// click; else kills) once out of ammo (a type with Ammo=) or AfterDelay=
// frames after its first update. Sync_Passengers
// (TechnoClass::SetOwningHouse): the passengers take the transport's new
// owner (not those an Abductor= weapon took: Abducted, from
// Gamma2's abduction), each remembering its first. Synced (the
// mind-controlled open-topped transport checks of target scanning): the
// transport's passengers follow its owner, so those checks are off.
// Open_Range_Bonus, Open_Damage_Multiplier, Open_Warp_Distance (a
// passenger's: its transport's key, else the rules'); Ignore_Rangefinding
// (TechnoClass::GetWeaponRange: the passengers' ranges are not asked);
// Keeps_Target (TechnoClass::SetTargetForPassengers; Delta 4's
// OpenTopped.ShareTransportTarget=no: the transport's target is not handed
// to its passengers); Transport_Holds_Fire (TechnoClass::GetFireError: a deactivated
// transport with AllowFiringIfDeactivated=no); Spare_Passengers
// (TechnoClass::ReceiveDamage: an Explodes= death with
// Explodes.KillPassengers=no leaves the passengers to the vehicle's own
// way). Forget_Transport (the techno's destructor).
void Read_Transport(TechnoTypeClass const * type, INIClass * ini);
bool Update_Techno(TechnoClass * techno);
void Sync_Passengers(TechnoClass * transport);
bool Synced(TechnoClass const * transport);
void Abducted(FootClass const * victim);
int Open_Range_Bonus(TechnoClass const * passenger);
double Open_Damage_Multiplier(TechnoClass const * passenger);
int Open_Warp_Distance(TechnoClass const * passenger);
bool Ignore_Rangefinding(TechnoClass const * transport);
bool Keeps_Target(TechnoClass const * transport);
bool Transport_Holds_Fire(TechnoClass const * passenger);
bool Spare_Passengers(TechnoClass const * techno);
void Forget_Transport(TechnoClass const * techno);
void Reset_Transports();

// TechnoTypes (0.3, batch d-3c; delta3warp.cpp). Read_Warp reads
// WarpOutWeapon=, WarpInWeapon=, WarpInMinRangeWeapon= (WarpInWeapon=
// when not given), WarpInWeapon.UseDistanceAsDamage=, EVA.Sold= and
// SellSound= and EnemyUIName=. Warp_Out and Warp_In (TeleportLocomotionClass::Process,
// with Delta 2's warp animations): the weapon's warhead goes off on the
// techno, it the firer (Detonate_On); the jump's length is kept from the
// start, and the arrival takes WarpInMinRangeWeapon= when it was under
// the type's ChronoRangeMinimum=, with Damage= the whole cells crossed
// for UseDistanceAsDamage=. Sold_Eva (BuildingClass::Mission_Selling,
// FootClass::Sell): the type's EVA.Sold=, else the stock name. Sell_Sound
// (the building's sale and a sold wall): the type's SellSound=, else
// stock. Sell_Sound_At (FootClass::Sell): the unit's sound played where it
// stands (false under Delta 3: gamemd's global one). Enemy_Name
// (DisplayClass's tooltip, after Gamma 7's): any TechnoType's EnemyUIName=
// for a player neither observer nor allied (a building's is Gamma 7's
// while that is on). Forget_Warp (the techno's destructor).
void Read_Warp(TechnoTypeClass const * type, INIClass * ini);
void Warp_Out(FootClass * foot, CoordStruct const & to);
void Warp_In(FootClass * foot, int rangeMinimum);
char const * Sold_Eva(TechnoTypeClass const * type, char const * stock);
int Sell_Sound(TechnoTypeClass const * type, int stock);
bool Sell_Sound_At(FootClass const * foot);
WideChar const * Enemy_Name(TechnoClass const * techno, WideChar const * name);
void Forget_Warp(TechnoClass const * techno);
void Reset_Warp();

// Infantry (0.3, batch d-4; delta3infantry.cpp, the firing offsets in
// delta3technos.cpp). Read_Infantry reads [InfantryType] DefaultDisguise=,
// NotHuman.RandomDeathSequence=, Slaved.OwnerWhenMasterKilled= (killer,
// suicide, master or neutral) and [TechnoType] Ammo.Shared=,
// Ammo.Shared.Group= (-1). Read_Techno also reads an infantry's
// Prone/Deployed PrimaryFire/SecondaryFire FLH= and their FLH.BurstN=
// (Elite too). Stance_FLH (TechnoClass::GetFLH, after Burst_FLH): a
// prone (Crawling) or deployed infantry's offset for the primary or the
// secondary, mirrored for every second shot as ever; Burst_FLH takes the
// stance's per-shot offsets first. Default_Disguise (TechnoClass::Init,
// InfantryClass::ClearDisguise): the type's own, over Ares' per side.
// Infantry_Death (InfantryClass::ReceiveDamage, NotHuman=yes): the
// warhead's NotHuman.DeathSequence=, else with RandomDeathSequence= one of
// Die1 to Die5 (sync-random), else Die1. Slave_Dies and Slave_House
// (SlaveManagerClass::Killed): suicide kills the slave (the C4 warhead);
// master keeps its house, neutral gives it the civilians' (when there is
// one); killer is gamemd's. Share_Ammo (Update_Techno, every frame): an
// OpenTopped= Ammo.Shared= transport with ammo hands one round a frame to
// each passenger with Ammo.Shared= (of its Ammo.Shared.Group= unless that
// is -1) that is short of its type's Ammo=.
void Read_Infantry(TechnoTypeClass const * type, INIClass * ini);
bool Stance_FLH(TechnoClass const * techno, int weaponIndex, CoordStruct * flh);
InfantryTypeClass * Default_Disguise(TechnoTypeClass const * type);
int Infantry_Death(TechnoTypeClass const * type, WarheadTypeClass const * warhead, int stock);
bool Slave_Dies(InfantryClass * slave);
HouseClass * Slave_House(InfantryClass const * slave, HouseClass * civilian, HouseClass * house);
void Share_Ammo(TechnoClass * transport);
void Reset_Infantry();

// Projectiles (0.3, batch d-5; delta3projectiles.cpp). Read_Projectile
// reads [Projectile] Gravity=, Shrapnel.AffectsGround=,
// Shrapnel.AffectsBuildings=. Bullet_Gravity (BulletClass::Update's
// flight, TechnoClass::Fire's and ::GetFireError's arc, the aim, and
// WeaponTypeClass's speeds): the type's Gravity= over the rules' (and
// over a Floater's half). Shrapnel_Held (BulletClass::Shrapnel): no
// fragments over an empty cell unless Shrapnel.AffectsGround=, nor over a
// building unless Shrapnel.AffectsBuildings=. 0.3's interception keys are
// Delta 2's (delta2intercept.cpp, by Delta_Series()).
void Read_Projectile(BulletTypeClass * type, INIClass * ini);
double Bullet_Gravity(BulletTypeClass const * type, double stock);
bool Shrapnel_Held(BulletClass * bullet);
// Trajectories: Trajectory= Straight or Bombard, Trajectory.Speed= (100),
// Trajectory.Bombard.Height= (0), for a type neither homing (ROT=) nor
// Inviso= (Delta 3, which leaves those to gamemd). From Delta 4 a
// Trajectory= switches the type's Arcing=, ROT=, Vertical= and Inviso= off
// as it is read (the 0.4 page: the other logics are disabled and a
// warning logged); a later read that drops the Trajectory= gives them
// back. Trajectory_Launch (BulletClass::MoveTo): the flight is aimed
// at the target's centre (a bombard one's at that height above it) at its
// speed, the bullet's Speed and Velocity set to it. Trajectory_Step
// (BulletClass::Update, in place of gamemd's flight; then gamemd's
// finishing checks: the target's cell, a techno near, off the map, slow
// and low): Straight flies on and goes off at the centre once within a
// frame of it; Bombard flies to its point, then falls under its gravity
// (Bullet_Gravity) and goes off on the target's height or the ground.
// Modelled: the goal is fixed at the launch (a moving target is not
// followed); Speed 0 or less is 1. Forget_Flight (Forget_Bullet).
// Whether the projectile type has a Trajectory= (Delta 4: no strafing by
// default).
bool Has_Trajectory(BulletTypeClass const * type);
bool Trajectory_Launch(BulletClass * bullet);
bool Trajectory_Step(BulletClass * bullet, CoordStruct * coord, bool * explode);
void Forget_Flight(BulletClass const * bullet);
void Reset_Projectiles();

// Laser trails (0.3, batch d-5c; delta3trails.cpp). Trail types are art
// sections (IsHouseColor=, Color= 255,0,0, FadeDuration= 64, Thickness= 4,
// SegmentLength= 128, IgnoreVertical=, IsIntense=, CloakVisible=), read
// whenever a type names them. Read_Techno_Trails: a TechnoType's art
// LaserTrailN.Type=, .FLH=, .IsOnTurret= (N from 0 to the first missing
// Type); Read_Projectile_Trails: a projectile's art LaserTrail.Types=;
// Read_Voxel_Trails (VoxelAnimTypeClass::LoadFromINI): its
// LaserTrail.Types=. Update_Trails (Update_Techno, BulletClass::Update
// after the move, VoxelAnimClass::Update after the bounce): each trail's
// point (a techno's FLH on its body or turret, as TechnoClass::GetFLH
// turns one; else the object's position); once SegmentLength= from the
// last one a house-colour-style laser joins them (the house's
// LaserColor with IsHouseColor=, else Color=; the glow at half;
// Thickness=; IsIntense= supported; fading over FadeDuration=), not when
// the move is straight up or down with IgnoreVertical=, nor for a
// cloaked techno without CloakVisible=. In limbo or off the map, and on
// a warp (Break_Trails), a trail starts again. Forget_Trails (the
// techno's, bullet's and VoxelAnim's destructors).
void Read_Techno_Trails(TechnoTypeClass const * type);
void Read_Projectile_Trails(BulletTypeClass const * type);
void Read_Voxel_Trails(VoxelAnimTypeClass const * type, INIClass * ini);
void Update_Trails(ObjectClass * object);
// Delta 6 (Phobos 0.5): a foot's trails from FootClass::Update after its
// locomotor moved it (Update_Techno no longer); before, from
// TechnoClass::Update, a frame behind (0.4's lag).
void Update_Foot_Trails(FootClass * foot);
void Break_Trails(ObjectClass const * object);
void Forget_Trails(ObjectClass const * object);
void Reset_Trails();

// Batch d-6a, the animations' keys (delta3anims.cpp): [Animation] (art)
// Weapon=, Damage.Delay=, Damage.DealtByInvoker=, Damage.ApplyOncePerLoop=
// (Delayed_Damage in AnimClass::Update before Ares 2.0's, Anim_Hit where a
// frame's damage is dealt, Anim_Loop_Over at each loop's end),
// UseCenterCoordsIfAttached= (Center_Attached, AnimClass::SetOwnerObject;
// Delta 6 AttachedAnimPosition=, center or ground, Ground_Attached),
// Layer.UseObjectLayer= (Attached_Layer, AnimClass::InWhichLayer;
// Anim_Update moves it with its object), HideIfNoOre.Threshold=
// (Below_Ore_Threshold), CreateUnit= and its keys (Anim_Ended, when the
// last loop of the last type is over; Remap_Convert draws it in its
// owner's colours); [VehicleType] DestroyAnim.Random= (Destroy_Anim_Pick;
// Destroy_Anim_Made owns the DestroyAnim, notes the killer Note_Killer
// gave and the facings). Anim_Invoker notes a warhead animation's firer.
void Read_Anim_Keys(AnimTypeClass const * type, INIClass * ini);
// Whether the animation type has CreateUnit= (Gamma 1's MakeInfantryOwner=
// owns such an animation from Delta 4).
bool Makes_Unit(AnimTypeClass const * type);
void Read_Destroy_Anim(TechnoTypeClass const * type, INIClass * ini);
void Anim_Invoker(AnimClass * anim, TechnoClass * invoker, HouseClass * house);
void Note_Killer(UnitClass const * unit, ObjectClass * attacker, HouseClass * house);
int Destroy_Anim_Pick(UnitClass const * unit, int pick);
void Destroy_Anim_Made(UnitClass * unit, AnimClass * anim);
bool Delayed_Damage(AnimClass * anim);
bool Anim_Hit(AnimClass * anim, int damage, CoordStruct const & where, WarheadTypeClass * warhead);
// Anim_Hit's Weapon= projectile: its target and, in `at` (the animation's
// point), where it goes off. The cell under that point; from Delta 5
// (Phobos 0.4.0.2: "animation-fired weapons now snap on the object they
// are attached to") the living object the animation is attached to, at
// that object's centre (GetCoords). Modelled: the centre as the snap.
AbstractClass * Weapon_Target(AnimClass const * anim, CoordStruct & at);
void Anim_Loop_Over(AnimClass const * anim);
void Anim_Ended(AnimClass * anim);
int Attached_Layer(AnimClass const * anim);
void Anim_Update(AnimClass * anim);
bool Center_Attached(AnimTypeClass const * type);
// Delta 6 (Phobos 0.5) AttachedAnimPosition=ground: the attached
// animation at its object's centre (Center_Attached) with the ground's
// height under it (AnimClass::GetCoords).
bool Ground_Attached(AnimTypeClass const * type);
bool Below_Ore_Threshold(AnimTypeClass const * type, CellClass const * cell);
LightConvertClass * Remap_Convert(AnimClass const * anim);
// The house of the animation's invoker as Delta 3 notes it (else the
// techno it is attached to, else its own house; Delta 4's VisibleTo=).
HouseClass * Invoker_House(AnimClass const * anim);
void Forget_Anim(AnimClass const * anim);
void Forget_Invoker(TechnoClass const * techno);
void Reset_Anims();
// A projectile with no firer dealt for a house (an animation's weapon).
void Note_Bullet_House(BulletClass const * bullet, HouseClass * house);

// Batch d-6b, buildings (delta3buildings.cpp): [BuildingType]
// PowerPlantEnhancer.PowerPlants=, .Amount=, .Factor= (Enhanced_Power in
// BuildingClass::GetPowerOutput; Watch_Enhancer each frame, from
// Update_Techno, has the power counted again when an enhancer starts or
// stops, 0.3.0.1 under EMP; Forget_Enhancer as it goes), Powered.KillSpawns=
// (Low_Power_Spawns, from Update_Techno); [General] Storage.TiberiumIndex=
// (Storage_Index, -1 for none, in Ares 0.5's storage); [GlobalControls]
// ForbidParallelAIQueues.* (Parallel_Forbidden in BuildingClass's factory
// update, beside Ares's AllowParallelAIQueues=).
void Read_Building_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Building_General(CCINIClass * ini);
int Enhanced_Power(BuildingClass const * building, int output);
void Watch_Enhancer(TechnoClass * techno);
void Low_Power_Spawns(TechnoClass * techno);
int Storage_Index();
bool Parallel_Forbidden(BuildingClass const * factory);
void Forget_Enhancer(TechnoClass const * techno);
void Reset_Buildings();

// Batch d-6c, grinders (delta3grinder.cpp): [BuildingType]
// Grinding.AllowOwner=, .AllowAllies=, .AllowTypes=, .DisallowTypes=
// (Grinder_Accepts: BuildingClass's QueryCanEnter answer, the engineer's
// and the soldier's cursors through Engineer_Grinds and Grinder_Action,
// -1 out of the series), Grinding.Sound= (Grinder_Sound, `stock` the
// EnterGrinderSound=), Grinding.Weapon=, .DisplayRefund=, .Houses=,
// .Offset= (Grind_Start before the refunds, Grinded after the sound, in
// the soldier's and the vehicle's position updates; Forget_Grinder as the
// building goes, from Forget_Enhancer).
void Read_Grinder_Keys(TechnoTypeClass const * type, INIClass * ini);
bool Grinder_Accepts(BuildingClass const * building, TechnoClass const * techno);
int Grinder_Action(BuildingClass const * building, TechnoClass const * techno);
int Grinder_Sound(BuildingTypeClass const * type, int stock);
void Grind_Start(BuildingClass * building);
void Grinded(BuildingClass * building, TechnoClass * techno);
void Forget_Grinder(TechnoClass const * techno);
void Reset_Grinders();

// Batch d-6c, building-provided self-healing (delta3heal.cpp): [General]
// InfantryGainSelfHealCap=, UnitsGainSelfHealCap=; [TechnoType]
// SelfHealGainType= (Self_Heal, TechnoClass::Update's house self-healing
// in the series: true when it took the step's place); [AudioVisual]
// Pips.SelfHeal.Infantry/Units/Buildings= and their .Offset= (Heal_Pip,
// TechnoClass::DrawPipScalePips' sign: whether shown and flashing, the
// frame and the place, left as they are out of the series).
void Read_Heal_Keys(TechnoTypeClass const * type, INIClass * ini);
void Read_Heal_General(CCINIClass * ini);
bool Self_Heal(TechnoClass * techno);
void Heal_Pip(TechnoClass const * techno, bool * show, bool * flash, int * frame, int * x, int * y);
void Reset_Heal();

// Batch d-6d, LimboDelivery (delta3limbo.cpp): [SuperWeapon]
// LimboDelivery.Types=, .IDs=, .RollChances=, .RandomWeightsN=,
// LimboKill.Affects=, LimboKill.IDs= (Super_Launched, at the start of
// SuperClass::Launch). Limbo_Delivered: a building delivered to limbo,
// which HouseClass::UpdatePower, UpdateSpySat,
// UpdateSuperWeaponsUnavailable, AISupers and Ares' SuperWeapons= lists
// count though it is in limbo. Limbo_Update (HouseClass::Update): the
// house's delivered buildings whose AutoDeath= is due go (Death_Due, of
// delta3transports.cpp: true once, when it is due). Forget_Limbo as one
// goes otherwise, from Forget_Enhancer; Limbo_Count, the delivered
// buildings of a house (null: any) with an ID (-2: any).
void Read_Limbo_Keys(SuperWeaponTypeClass const * type, INIClass * ini);
void Super_Launched(SuperClass * super);
bool Limbo_Delivered(BuildingClass const * building);
void Limbo_Update(HouseClass * house);
bool Death_Due(TechnoClass * techno);
void Forget_Limbo(TechnoClass const * techno);
int Limbo_Count(HouseClass const * house, int id);
void Reset_Limbo();

// Batch d-7a, terrain objects and ore (delta3terrain.cpp): [TerrainType]
// DestroyAnim=, DestroySound= (Terrain_Destroyed, TerrainClass::
// ReceiveDamage's death), MinimapColor= (Terrain_Radar_Color, CellClass::
// GetRadarColors' tree), IsPassable= (Passable_Terrain: no occupation bits,
// passability or vehicle obstacle, the move cursor), CanBeBuiltOn=
// (Buildable_Terrain and Buildable_Bits in CellClass::CanThisExistHere and
// BuildingTypeClass::FlushForPlacement; Clear_Buildable_Terrain as
// BuildingClass::Unlimbo finds the place free); [Tiberium] MinimapColor=
// (Ore_Radar_Color: true when it gave the colours). RadarInvisible= counts
// as the section sets it (Hidden_Terrain, for Radar_Hidden_Terrain): gamemd's
// TerrainTypes are RadarInvisible from their constructor.
void Read_Terrain_Keys(TerrainTypeClass const * type, INIClass * ini);
void Read_Ore_Keys(TiberiumClass const * ore, INIClass * ini);
void Terrain_Destroyed(TerrainClass * terrain);
void Terrain_Radar_Color(CellClass const * cell, ColorStruct * left, ColorStruct * right);
bool Ore_Radar_Color(int overlay, ColorStruct * left, ColorStruct * right);
bool Hidden_Terrain(ObjectClass const * object);
bool Passable_Terrain(ObjectClass const * object);
bool Buildable_Terrain(ObjectClass const * object);
unsigned Buildable_Bits(CellClass const * cell);
void Clear_Buildable_Terrain(BuildingClass * building, CoordStruct const & coords);
void Reset_Terrain();

// Batch d-9b, numeric and unlimited trigger variables (delta3vars.cpp).
// A variable holds a whole number; gamemd's 50 global and 100 local flags
// keep its truth (not zero). One exists when it is gamemd's or
// [VariableNames] lists it (Read_Variable_Names: the rules' globals in
// ScenarioClass::Read_Scenario_INI and ReadGlobalVariableNames, the map's
// locals in ReadVariableNames, every key). Variable_Get and Variable_Set
// stand in for ScenarioClass's GetGlobalVariable, GetLocalVariable,
// SetGlobalVariable and SetLocalVariable (-1 not ours; set and clear write
// 1 and 0). Clear_Variables: Clear_Scenario's globals (and a load's
// locals; the numbers are not in the save). Event_Attach and
// Event_Occured: events 500 to 535 and 600 (TEventClass::GetAttachType and
// HasOccured, after Gamma 12's; -1 not ours). Trigger_Action: actions 500
// to 506 (TActionClass::Execute's default, after Gamma 12's; -1 not ours);
// 500's save is made by Pending_Save after the frame's logic (the main
// loop), through Trigger_Save (delta3sidebar.cpp, Quicksave's save).
// Variable_Script: script actions 18000 to 18071 (Script_Step's first).
// Show_Message puts a line in the message list.
void Read_Variable_Names(INIClass * ini, bool global);
void Clear_Variables(bool locals);
int Variable_Get(int index, bool global, bool * value);
int Variable_Set(int index, bool global, bool value);
bool Variable(int index, bool global, int * value);
bool Set_Variable(int index, bool global, int value);
unsigned Event_Attach(int kind);
int Event_Occured(TEventClass const * event, int raised);
int Trigger_Action(TActionClass const * action);
bool Variable_Script(TeamClass * team, ScriptActionNode const & node);
void Pending_Save();
bool Trigger_Save(char const * label);
void Show_Message(WideChar const * text);
// Each named variable with its number: gamemd's named flags, then those
// past them [VariableNames] named (Delta 4's Save Variables).
void Visit_Variables(bool global, void (*visit)(char const * name, int value, void * context), void * context);
void Reset_Variables();

// Batch d-9c (delta3triggers.cpp): Super_Action, trigger actions 505 and
// 506 (Trigger_Action's: a [SuperWeaponTypes] weapon of a house fired at a
// cell or a waypoint, through Launch_Unready, delta3warheads.cpp: the
// launch with the weapon's readiness lent, its charge left as it is).
// Raise_Shield_Broken: event 600 on the techno's tag (Delta 2's shield
// break, in the series).
int Super_Action(TActionClass const * action);
void Launch_Unready(SuperClass * super, CellStruct const & cell, bool isPlayer);
// LaunchSW='s rules for one weapon (shared with Delta 4's SW.Next=,
// delta3warheads.cpp): the house's weapon of that name (Super_Named);
// Launch_Listed leaves it out when an enemy inhibitor covers the cell
// (unless ignoreInhibitors), when it wants a designator there (unless
// ignoreDesignators), or (realLaunch, or any launch from Delta 4) when the
// house lacks it (realLaunch) or cannot pay its Money.Amount=; else the
// money is given or taken and it goes off (Launch_Unready). True: fired.
SuperClass * Super_Named(HouseClass * house, char const * name);
bool Launch_Listed(SuperClass * super, HouseClass * house, CellStruct const & cell, bool realLaunch,
	bool ignoreInhibitors, bool ignoreDesignators);
void Raise_Shield_Broken(TechnoClass const * techno);
void Reset_AI();
void Reset();

} // namespace Delta3
} // namespace Library
