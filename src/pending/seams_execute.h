#pragma once

// Not game functions: the forwarding seams of the trigger actions (AGENTS.md,
// runtime/pending.h, docs/PLAN.md "Decisions of wave 10a").
//
// TActionClass::Execute and its handlers call into the house, the map, the
// sidebar, the weather and the movie player. A callee that belongs to another
// class and is not converted yet is reached through a free function here:
// Seam::Class_Method(self, args...) whose whole body is
// Pending::Call<R>(0xADDRESS, self, args...). The call aborts unless a test
// installed a handler of that exact signature (a reference parameter
// travels as a pointer). When the owner converts the function, the
// forwarder's callers call the real member and the forwarder goes.
//
// A function without a known name is named by its address (sub_XXXXXX), with
// the class of the object it is called on in front when it has one. The
// map object at 0x87F7E8 is one object in the executable; here the layer the
// function's address lies in gives the type of `self`.

#include "abstract/abstractclass.h"
#include "core/basicstructures.h"
#include "runtime/structures.h"

class AbstractClass;
class BuildingClass;
class BulletClass;
class BulletTypeClass;
class CellClass;
class DisplayClass;
class FootClass;
class HouseClass;
class MapClass;
class RadarClass;
class SidebarClass;
class TacticalClass;
class TeamTypeClass;
class TechnoClass;
class TechnoTypeClass;
class WarheadTypeClass;
class WWMouseClass;

namespace Seam {

// --- HouseClass -----------------------------------------------------------

// 0x4F9B70 HouseClass::MakeAlly(HouseClass *, bool) and 0x4F9F90
// HouseClass::MakeEnemy(HouseClass *, bool). Called by MakeTwoHousesAlly
// and MakeTwoHousesEnemy.
void HouseClass_MakeAlly(HouseClass * self, HouseClass * other, bool announce);
void HouseClass_MakeEnemy(HouseClass * self, HouseClass * other, bool announce);

// 0x4FC6D0 HouseClass::DestroyAll(). Called by DestroyAllObjectsOf.
void HouseClass_DestroyAll(HouseClass * self);

// 0x501400, IHouse slot 14 of HouseClass (YRpp: AllToHunt), reached in the
// executable through the interface pointer at house +0x24; here the house
// itself is handed over. Called by case 6 of Execute.
void HouseClass_AllToHunt(HouseClass * self);

// 0x50D6D0: every object of the house is moved to `cell` (the action's
// name is all that says so). Called by TeleportAllHouseObjectTo.
void HouseClass_sub_50D6D0(HouseClass * self, CellStruct cell);

// 0x50C210: called once on a house whose base plan (BaseClass::BaseNodes)
// is empty when automatic base building is switched on. Called by
// AutoBaseBuilding (case 0x1E of Execute).
void HouseClass_sub_50C210(HouseClass * self);

// --- BuildingClass / TechnoClass -------------------------------------------

// 0x4549B0: called on a Powered or PoweredSpecial building right after it
// changed hands. Called by SwitchAllObjectsToHouse.
void BuildingClass_sub_4549B0(BuildingClass * self);

// 0x457DE0 with (0, 0): the occupants of a garrisoned building leave it.
// Called by EjectOccupantsOfFirstAttachedBuilding.
void BuildingClass_sub_457DE0(BuildingClass * self, int first, int second);

// 0x70D990, TechnoClass slot 296 (+0x4A0), the one body every vtable holds
// for the slot. Called with true on every building by ResizePlayerView.
int TechnoClass_sub_70D990(TechnoClass * self, bool flag);

// 0x70F120, a __fastcall with the object in ECX and a number in EDX: a talk
// bubble of kind `bubble` over `techno` (null and 0 when the action names
// no team). Called by TalkBubble.
void sub_70F120(FootClass * techno, int bubble);

// --- the map object --------------------------------------------------------

// 0x57B790: the ore on `cell` goes. Called by ReduceTiberiumAt.
void MapClass_sub_57B790(MapClass * self, CellStruct * cell);

// 0x578710: the next cell of the walk MapClass::ZoneIteratorReset
// (0x578850) starts; null at the end. Called by RevealZoneOfWaypoint.
CellClass * MapClass_sub_578710(MapClass * self);

// 0x567F70: the shroud comes back within `radius` cells of `coords`, and
// 0x578100 finishes the job for the whole map. Called by
// ReshroudMapAroundWaypoint.
void MapClass_sub_567F70(MapClass * self, CoordStruct * coords, int radius);
void MapClass_sub_578100(MapClass * self);

// 0x581F50 and 0x588AC0: called by ResizePlayerView (after the zones are
// rebuilt) and by ClearSmudges.
void MapClass_sub_581F50(MapClass * self);
void MapClass_sub_588AC0(MapClass * self);

// 0x586AC0: a cell for `cell` written to `result` and answered (the launch
// cell of the chemical missile). Called by ChemLauncherAtWP.
CellStruct * MapClass_sub_586AC0(MapClass * self, CellStruct * result, CellStruct * cell, bool flag);

// 0x577C90 with the acting house. Called by case 0x33 of Execute.
void MapClass_sub_577C90(MapClass * self, HouseClass * house);

// 0x4ACAC0: the shroud grows by one step. Called by GrowShroud.
void DisplayClass_sub_4ACAC0(DisplayClass * self);

// 0x4F4480 GScreenClass::Render(): the screen is drawn now. Called by
// ZoomIn and ZoomOut.
void GScreenClass_Render(MapClass * self);

// 0x655990: called after the playable area changed. Called by
// ResizePlayerView.
void RadarClass_sub_655990(RadarClass * self);

// 0x653810 with a cell's position and the player's house; the answer is not
// read. Called for every cell by case 0x10 of Execute (reveal the map).
bool RadarClass_sub_653810(RadarClass * self, CellStruct * cell, HouseClass * house);

// 0x6A7590 SidebarClass::SetTab(int). Called by SwitchToTab.
void SidebarClass_SetTab(SidebarClass * self, int tab);

// 0x6AC5F0 with a techno type and the action's number: the type's cameo
// flashes. Called by FlashCameo.
void SidebarClass_sub_6AC5F0(SidebarClass * self, TechnoTypeClass * type, int value);

// 0x6D6070 TacticalClass::SetTacticalPosition(CoordStruct *). Called by case
// 0x70 of Execute.
void TacticalClass_SetTacticalPosition(TacticalClass * self, CoordStruct * coords);

// 0x7B9A60, WWMouseClass slot 6 (+0x18; YRpp: CaptureMouse), which the
// class does not declare yet: the game takes the mouse again. Called by
// PlayMovie after the movie.
void WWMouseClass_CaptureMouse(WWMouseClass * self);

// --- weather, lighting, screen effects ---------------------------------------

// 0x539EB0 LightningStorm::Start(int, int, CellStruct, HouseClass *), a
// __fastcall static (duration in ECX, deferment in EDX), and 0x53A140
// LightningStorm::Strike(CellStruct). Called by LightningStormStart,
// LightningStormAtWP and LightningStrikeAt.
void LightningStorm_Start(int duration, int deferment, CellStruct cell, HouseClass * owner);
void LightningStorm_Strike(CellStruct cell);

// 0x53AD00 ScenarioClass::RecalcLighting(int, int, int, bool), a __fastcall
// static. Called by SetTintRed, SetTintGreen and SetTintBlue.
void ScenarioClass_RecalcLighting(int red, int green, int blue, bool tint);

// 0x53B460 ChronoScreenEffect::Start(int), the duration in ECX. Called by
// SetChronoScreenEffectState.
void ChronoScreenEffect_Start(int duration);

// --- teams, weapons, animations ----------------------------------------------

// 0x65D8E0 and 0x65EC30, __fastcalls with the team type in ECX and a
// waypoint in EDX (-1: the type's own): the team arrives as
// reinforcements, or (0x65EC30) chronoshifts in; whether it did. Called by
// SpawnTeam, SpawnTeamAtWP and ChronoInTeam.
bool sub_65D8E0(TeamTypeClass * type, int waypoint);
bool sub_65EC30(TeamTypeClass * type, int waypoint);

// 0x422B20, a __fastcall with the name in ECX: the index of the animation
// type of that name, -1 for none. Called by StartMeteorShower.
int AnimTypeClass_sub_422B20(char const * name);

// 0x773030, a __fastcall with the name in ECX: the index of the weapon type
// of that name. Called by NukeAtWP and ChemLauncherAtWP.
int WeaponTypeClass_sub_773030(char const * name);

// 0x48ACE0 with a position by value: -15 as the executable has it (the Z
// adjustment of the animation FireWeaponAtWP makes).
int sub_48ACE0(CoordStruct coords);

// 0x46B050 BulletTypeClass::CreateBullet: the type in ECX, the target in
// EDX, the rest on the stack. Called by NukeAtWP and ChemLauncherAtWP.
BulletClass * BulletTypeClass_CreateBullet(BulletTypeClass * self, AbstractClass * target, TechnoClass * owner,
	int damage, WarheadTypeClass * warhead, int speed, bool bright);

// 0x468670, BulletClass slot 124 (+0x1F0; YRpp: MoveTo): the projectile
// starts at `where` with `velocity`. Called by NukeAtWP and
// ChemLauncherAtWP.
void BulletClass_MoveTo(BulletClass * self, CoordStruct * where, Vector3D<double> * velocity);

// --- movies and the camera -----------------------------------------------------

// 0x72DDB0 / 0x72DEF0 (before and after a movie), 0x6842F0 (a __fastcall
// with a flag in CL: false before, true after) and 0x5BF260 (a __fastcall:
// the movie's number in ECX, -1 in EDX, three 1s on the stack). Called by
// PlayMovie.
void sub_72DDB0();
void sub_72DEF0();
void sub_6842F0(bool flag);
void sub_5BF260(int movie, int theme, int first, int second, int third);

// 0x5BF390, a __fastcall: the movie's number in ECX, a flag in DL (whether
// the game pauses). Called by PlayMovieInSidebar and
// PlayMovieInSidebarPauseGame.
void sub_5BF390(int movie, bool pause);

// 0x7315A0: the view jumps to the player's base. Called by JumpCameraHome.
void sub_7315A0();

} // namespace Seam
