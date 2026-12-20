// VERIFIES 0x54CA90
// The jumpjet's Crashing step (JumpjetLocomotionClass::Process_Crashing,
// wave 13b, middle range), on the wave 10a world (16 x 16 cells of flat
// clear ground at level 0, MapRect {0, 0, 4, 11}: cell (1, 1) is not a legal
// cell). Expected values by hand from the disassembly. The falling object's
// height follows its Z (the ground is at 0), it records its marks, notices
// and the kills booked to it, and answers slot 107 with a set value; what
// lies under it records the kills booked to it and how it goes. A cell's
// answer to the jumpjet question (CellClass 0x4834A0, converted) is the
// ground's: the test ground's wheels cross clear ground, not water or a
// beach. The crush sound is not heard (VocClass::Array is empty here).
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "aircraft/aircrafttrackerclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "display/displayclass.h"
#include "game/initialvalues.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "rules/rulesclass.h"
#include "spawn/slavemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <utility>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// The TechnoClass constructor appends to TechnoClass::Array: dropped again.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

CoordStruct Middle(int x, int y, int z = 0)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, z};
}

// The falling object.
template<class Base>
class Faller : public Base
{
public:
	bool Mark(MarkType mark) override
	{
		MarkLog += mark == MarkType::Up ? "up " : mark == MarkType::Down ? "down " : "other ";
		this->IsOnMap = mark == MarkType::Down;
		return true;
	}
	bool Receive_Notice(int code, int value) override
	{
		Notices.emplace_back(code, value);
		return true;
	}
	int IsCellOccupied(CellClass *, FacingType, int, CellClass *, bool) const override { return Blocked; }
	void SetLocation(CoordStruct const & coords) override
	{
		Base::SetLocation(coords);
		this->Height = coords.Z;
	}
	void RegisterDestruction(TechnoClass * destroyer) override { Destroyers.push_back(destroyer); }
	void RegisterKill(HouseClass * house) override { Killers.push_back(house); }
	std::string MarkLog;
	std::vector<std::pair<int, int>> Notices;
	int Blocked = 0;
	std::vector<TechnoClass *> Destroyers;
	std::vector<HouseClass *> Killers;
};

// What it may land on: how it goes, in order.
template<class Base>
class Victim : public Base
{
public:
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		Log += "destroyed ";
		Destroyer = destroyer;
	}
	void RegisterKill(HouseClass * house) override
	{
		Log += "killed ";
		Killer = house;
	}
	bool Mark(MarkType mark) override
	{
		Log += mark == MarkType::Up ? "up " : "down ";
		return true;
	}
	bool Limbo() override
	{
		Log += "limbo ";
		return true;
	}
	void UnInit() override { Log += "uninit "; }
	std::string Log;
	TechnoClass * Destroyer = nullptr;
	HouseClass * Killer = nullptr;
};

// A slave manager whose deletion is counted.
struct CountedManager : SlaveManagerClass
{
	explicit CountedManager(int & deleted) : Deleted(deleted) {}
	~CountedManager() override { ++Deleted; }
	int & Deleted;
};

template<class Object>
struct BasicRig
{
	explicit BasicRig(int z, int x = 5, int y = 5)
	{
		Unit.Location = Middle(x, y, z);
		Unit.Height = z;
		Unit.IsOnMap = true;
		Unit.IsAlive = true;
		Loco.Owner = &Unit;
		Loco.LinkedTo = &Unit;
		Loco.State = JumpjetLocomotionClass::Crashing;
		Loco.Crash = 5.0f;
	}
	~BasicRig()
	{
		AircraftTrackerClass::Instance.Remove(&Unit);
		if (Unit.LastLayer != Layer::None) {
			DisplayClass::Instance.Remove(&Unit);
		}
	}
	bool Ended() const
	{
		return Loco.State == JumpjetLocomotionClass::Crashed && Loco.MaxSpeed == 0.0 && Unit.Notices.size() == 1
			&& Unit.Notices[0] == std::make_pair(0x117C, 0) && Unit.BeingManipulatedBy == nullptr
			&& Unit.ChronoWarpedByHouse == nullptr;
	}
	TechnoArrayGuard Guard;
	Faller<Object> Unit;
	JumpjetLocomotionClass Loco;
	LentLocomotor Lent{Unit}; // the unit's own layer (asked when submitted): the ground
};

struct Rig : BasicRig<FakeUnit>
{
	explicit Rig(int z, int x = 5, int y = 5) : BasicRig<FakeUnit>(z, x, y) { Unit.Type = &Type; }
	UnitTypeClass Type;
};

DirStruct Dir(unsigned short raw)
{
	DirStruct dir{};
	dir.Raw = raw;
	return dir;
}

// Whether the aircraft tracker lists the object anywhere.
bool Tracked(TechnoClass * object)
{
	for (auto & row : AircraftTrackerClass::Instance.TrackerVectors) {
		for (auto & list : row) {
			for (int i = 0; i < list.Count; ++i) {
				if (list.Items[i] == object) {
					return true;
				}
			}
		}
	}
	return false;
}

// --- The fall ---------------------------------------------------------------

void TestFall()
{
	world.Reset();
	{
		// In the air: down by Crash (197.5 truncated), spinning (0x2D00 more
		// than it faces), lifted off the map and put back there; the speed
		// left alone.
		Rig rig(200);
		rig.Loco.Crash = 2.5f;
		rig.Loco.CurrentSpeed = 3.0;
		rig.Loco.MaxSpeed = 4.0;
		rig.Loco.LocomotionFacing.SetCurrent(Dir(0x1000));
		rig.Loco.Process_Crashing();
		Check("fall: down by Crash, truncated", rig.Unit.Location.Z == 197 && rig.Unit.Location.X == 5 * 256 + 128);
		Check("fall: spinning", rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x3D00);
		Check("fall: off the map and on again, submitted", rig.Unit.MarkLog == "up down " && rig.Unit.LastLayer == Layer::Ground
			&& LayerArray[2].FindItemIndex(&rig.Unit) != -1);
		Check("fall: still falling, speed kept", rig.Loco.State == JumpjetLocomotionClass::Crashing
			&& rig.Loco.CurrentSpeed == 3.0 && rig.Loco.MaxSpeed == 4.0 && rig.Loco.Crash == 2.5f && rig.Unit.Notices.empty());
		// The spin wraps around.
		rig.Loco.LocomotionFacing.SetCurrent(Dir(0xF000));
		rig.Loco.Process_Crashing();
		Check("fall: the spin wraps", rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x1D00 && rig.Unit.Location.Z == 194);
	}
	{
		// Held by a magnetron: no speed, no spin, and Crash grows by 1 after
		// each step.
		Rig rig(200);
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.CurrentSpeed = 3.0;
		rig.Loco.MaxSpeed = 4.0;
		rig.Loco.LocomotionFacing.SetCurrent(Dir(0x1000));
		rig.Loco.Process_Crashing();
		Check("held: down by 5, no speed, Crash 6", rig.Unit.Location.Z == 195 && rig.Loco.CurrentSpeed == 0.0
			&& rig.Loco.MaxSpeed == 0.0 && rig.Loco.Crash == 6.0f);
		Check("held: no spin", rig.Loco.LocomotionFacing.DesiredFacing.Raw == 0x1000);
		rig.Loco.Process_Crashing();
		Check("held: then by 6, Crash 7", rig.Unit.Location.Z == 189 && rig.Loco.Crash == 7.0f
			&& rig.Loco.State == JumpjetLocomotionClass::Crashing);
	}
	{
		// Over a cell that is not legal: not moved at all.
		Check("illegal: cell (1, 1) is not legal", !MapClass::Instance.CoordinatesLegal(CellStruct{1, 1}));
		Rig rig(200, 1, 1);
		rig.Loco.Process_Crashing();
		Check("illegal: not moved", rig.Unit.Location.Z == 200 && rig.Unit.MarkLog.empty() && rig.Unit.LastLayer == Layer::None);
		// Dead there: gamemd the same, never down (still its house's).
		rig.Unit.Health = 0;
		rig.Loco.Process_Crashing();
		Check("illegal, dead: still up, not gone", rig.Unit.Location.Z == 200 && rig.Unit.UnInits == 0
			&& rig.Loco.State == JumpjetLocomotionClass::Crashing);
		// LIBRARY Delta6 (Phobos 0.5's fix): gone, off the tracker, crashed.
		AircraftTrackerClass::Instance.Add(&rig.Unit);
		Library::Select(Library::Id::Delta6);
		rig.Loco.Process_Crashing();
		Library::Clear();
		Check("illegal, dead, delta6: gone", rig.Unit.UnInits == 1 && rig.Loco.State == JumpjetLocomotionClass::Crashed
			&& rig.Loco.MaxSpeed == 0.0 && rig.Unit.Notices.empty());
		Check("illegal, dead, delta6: off the tracker", !Tracked(&rig.Unit));
	}
	{
		// LIBRARY Delta6: alive (a magnetron's drop) it stays, as gamemd.
		Rig rig(200, 1, 1);
		rig.Unit.Health = 50;
		Library::Select(Library::Id::Delta6);
		rig.Loco.Process_Crashing();
		Library::Clear();
		Check("illegal, alive, delta6: still up", rig.Unit.UnInits == 0 && rig.Loco.State == JumpjetLocomotionClass::Crashing);
	}
}

// --- Down, not manipulated -------------------------------------------------

void TestLanding()
{
	TechnoArrayGuard guard;
	world.Reset();
	HouseClass house;
	FakeUnit other;
	{
		// 2 - 2.5 is -0.5, truncated toward zero: 0, the ground. The crash
		// ends: the cell and the aircraft tracker let go, no speed, state 6,
		// told 0x117C, no longer manipulated.
		Rig rig(2);
		rig.Loco.Crash = 2.5f;
		rig.Loco.MaxSpeed = 4.0;
		world.At(5, 5).Jumpjet = &rig.Unit;
		AircraftTrackerClass::Instance.Add(&rig.Unit);
		CellStruct flight;
		rig.Unit.GetLastFlightMapCoords(&flight);
		Check("landing: tracked over (5, 5)", flight.X == 5 && flight.Y == 5);
		rig.Unit.BeingManipulatedBy = &other;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Loco.Process_Crashing();
		Check("landing: at 0, not -1", rig.Unit.Location.Z == 0);
		Check("landing: ended", rig.Ended());
		rig.Unit.GetLastFlightMapCoords(&flight);
		Check("landing: the cell and the tracker let go", world.At(5, 5).Jumpjet == nullptr && flight.X == 0 && flight.Y == 0);
		Check("landing: nothing booked, no destination", rig.Unit.Destroyers.empty() && rig.Unit.Killers.empty()
			&& rig.Unit.DestinationsSet == 0);
	}
	{
		// Another jumpjet holding the cell keeps it.
		Rig rig(3);
		world.At(5, 5).Jumpjet = &other;
		rig.Loco.Process_Crashing();
		Check("landing: another's cell kept", rig.Ended() && world.At(5, 5).Jumpjet == &other);
		world.At(5, 5).Jumpjet = nullptr;
	}
	{
		// Held by a magnetron, not manipulated: down, and nothing more.
		Rig rig(3);
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Loco.Process_Crashing();
		Check("held landing: still crashing", rig.Unit.Location.Z == -2 && rig.Loco.State == JumpjetLocomotionClass::Crashing
			&& rig.Unit.Notices.empty() && rig.Unit.ChronoWarpedByHouse == &house);
	}
}

// --- Down, manipulated: the ground ------------------------------------------

void TestGround()
{
	TechnoArrayGuard guard;
	world.Reset();
	HouseClass house;
	FakeUnit magnetron;
	{
		// Free clear ground, held: it lets the cell go and descends with no
		// destination; still held and manipulated.
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.BeingManipulatedBy = &magnetron;
		world.At(5, 5).Jumpjet = &rig.Unit;
		rig.Loco.Process_Crashing();
		Check("free, held: descending", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Unit.Notices.empty());
		Check("free, held: the cell let go, no destination", world.At(5, 5).Jumpjet == nullptr && rig.Unit.DestinationsSet == 1
			&& rig.Unit.LastDestinationSet == nullptr && rig.Unit.BeingManipulatedBy == &magnetron);
	}
	{
		// Not held: the same, then the crash ends (state 6 over Descending).
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.BeingManipulatedBy = &magnetron;
		rig.Loco.Process_Crashing();
		Check("free, not held: ended", rig.Ended() && rig.Unit.DestinationsSet == 1);
	}
	{
		// At SpeedPercentage 5.0 or 7.0 off the water the impact is done: the
		// crash ends though held, with no destination set; 6.0 descends.
		for (double speed : {5.0, 7.0, 6.0}) {
			Rig rig(3);
			rig.Unit.IsBeingManipulated = true;
			rig.Unit.IsAttackedByLocomotor = true;
			rig.Unit.SpeedPercentage = speed;
			rig.Loco.Process_Crashing();
			if (speed != 6.0) {
				Check("speed 5 or 7: ended, held", rig.Ended() && rig.Unit.DestinationsSet == 0);
			} else {
				Check("speed 6: descending", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Unit.DestinationsSet == 1);
			}
		}
		// On water speed 5.0 does not count (descends); on a beach it does.
		world.At(5, 5).Land = LandType::Water;
		{
			Rig rig(3);
			rig.Unit.IsBeingManipulated = true;
			rig.Unit.IsAttackedByLocomotor = true;
			rig.Unit.SpeedPercentage = 5.0;
			rig.Loco.Process_Crashing();
			Check("speed 5 on water: descending", rig.Loco.State == JumpjetLocomotionClass::Descending);
		}
		world.At(5, 5).Land = LandType::Beach;
		{
			Rig rig(3);
			rig.Unit.IsBeingManipulated = true;
			rig.Unit.IsAttackedByLocomotor = true;
			rig.Unit.SpeedPercentage = 5.0;
			rig.Loco.Process_Crashing();
			Check("speed 5 on a beach: ended", rig.Ended());
		}
		world.At(5, 5).Land = LandType::Clear;
	}
	{
		// Refused by the cell (slot 107) on dry ground: the impact is done.
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.Blocked = 1;
		rig.Loco.Process_Crashing();
		Check("refused on the ground: ended, no sinking", rig.Ended() && !rig.Unit.IsSinking && rig.Unit.Stuns == 0
			&& rig.Unit.DestinationsSet == 0);
	}
	world.At(5, 5).Land = LandType::Water;
	{
		// Refused on water: it sinks, stunned; its slave manager killed and
		// deleted; the kill booked to the magnetron's owner. Held, the impact
		// is not done: still crashing.
		int deleted = 0;
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.BeingManipulatedBy = &magnetron;
		rig.Unit.Blocked = 1;
		rig.Unit.SlaveManager = new CountedManager(deleted);
		rig.Loco.Process_Crashing();
		Check("sinks: sinking, stunned", rig.Unit.IsSinking && rig.Unit.Stuns == 1);
		Check("sinks: the slave manager gone", deleted == 1 && rig.Unit.SlaveManager == nullptr);
		Check("sinks: destroyed by the magnetron", rig.Unit.Destroyers.size() == 1 && rig.Unit.Destroyers[0] == &magnetron
			&& rig.Unit.Killers.empty());
		Check("sinks: held, still crashing", rig.Loco.State == JumpjetLocomotionClass::Crashing && rig.Unit.Notices.empty()
			&& rig.Unit.BeingManipulatedBy == &magnetron);
	}
	{
		// Warped by a house, not held: that house's kill, and the crash ends.
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Unit.Blocked = 1;
		rig.Loco.Process_Crashing();
		Check("sinks, warped: the house's kill", rig.Unit.Killers.size() == 1 && rig.Unit.Killers[0] == &house
			&& rig.Unit.Destroyers.empty() && rig.Unit.IsSinking);
		Check("sinks, not held: ended", rig.Ended());
	}
	{
		// Neither: nothing booked.
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.Blocked = 1;
		rig.Loco.Process_Crashing();
		Check("sinks, no killer: nothing booked", rig.Unit.IsSinking && rig.Unit.Killers.empty() && rig.Unit.Destroyers.empty());
	}
	{
		// A jumpjet type asks the cell too: wheels cannot cross water, so it
		// sinks though slot 107 lets it; on clear ground it descends.
		Rig rig(3);
		rig.Type.JumpJet = true;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.Process_Crashing();
		Check("jumpjet type on water: sinks", rig.Unit.IsSinking && rig.Loco.State == JumpjetLocomotionClass::Crashing);
		world.At(5, 5).Land = LandType::Clear;
		rig.Unit.IsSinking = false;
		rig.Unit.Location.Z = 3;
		rig.Loco.Process_Crashing();
		Check("jumpjet type on clear ground: descends", !rig.Unit.IsSinking
			&& rig.Loco.State == JumpjetLocomotionClass::Descending);
		world.At(5, 5).Land = LandType::Water;
	}
	{
		// Not a jumpjet type, slot 107 letting it: on water it descends ...
		Rig rig(3);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.Process_Crashing();
		Check("unit on water: descends", !rig.Unit.IsSinking && rig.Loco.State == JumpjetLocomotionClass::Descending);
	}
	{
		// ... while an aircraft is refused (7) where it cannot stand: sinks.
		BasicRig<FakeAircraft> rig(3);
		AircraftTypeClass type;
		rig.Unit.Type = &type;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.Process_Crashing();
		Check("aircraft on water: sinks", rig.Unit.IsSinking && rig.Loco.State == JumpjetLocomotionClass::Crashing);
		rig.Unit.Type = nullptr;
	}
	world.At(5, 5).Land = LandType::Clear;
}

// --- Down, manipulated: what lies under it ----------------------------------

void TestUnder()
{
	TechnoArrayGuard guard;
	world.Reset();
	HouseClass house;
	FakeUnit magnetron;
	CellClass & cell = world.At(5, 5);
	{
		// A vehicle (after the jumpjet itself in the cell's list) breaks the
		// fall: the crash ends though held, nothing hurt, no destination.
		Rig rig(3);
		UnitTypeClass tankType;
		Victim<FakeUnit> tank;
		tank.Type = &tankType;
		cell.FirstObject = &rig.Unit;
		rig.Unit.NextObject = &tank;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.Process_Crashing();
		Check("a vehicle under it: ended, held", rig.Ended() && rig.Unit.DestinationsSet == 0);
		Check("a vehicle under it: unhurt", tank.Log.empty() && tank.DamagesReceived == 0);
		cell.FirstObject = nullptr;
		rig.Unit.NextObject = nullptr;
		tank.Type = nullptr;
	}
	{
		// Infantry is crushed, and everything after it in the list too (a
		// vehicle here): each booked to the magnetron's owner, lifted, in
		// limbo, gone. Then the ground: free, so it descends (held).
		Rig rig(3);
		InfantryTypeClass soldierType;
		UnitTypeClass tankType;
		Victim<FakeInfantry> soldier;
		Victim<FakeUnit> tank;
		soldier.Type = &soldierType;
		tank.Type = &tankType;
		cell.FirstObject = &soldier;
		soldier.NextObject = &tank;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.BeingManipulatedBy = &magnetron;
		rig.Loco.Process_Crashing();
		Check("infantry crushed", soldier.Log == "destroyed up limbo uninit " && soldier.Destroyer == &magnetron);
		Check("the vehicle after it crushed too", tank.Log == "destroyed up limbo uninit " && tank.Destroyer == &magnetron);
		Check("crushed: then descends", rig.Loco.State == JumpjetLocomotionClass::Descending && rig.Unit.DestinationsSet == 1);
		// Warped by a house: that house's kill.
		soldier.Log.clear();
		tank.Log.clear();
		rig.Unit.BeingManipulatedBy = nullptr;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Unit.Location.Z = 3;
		rig.Loco.State = JumpjetLocomotionClass::Crashing;
		rig.Loco.Process_Crashing();
		Check("crushed, warped: the house's kill", soldier.Log == "killed up limbo uninit " && soldier.Killer == &house
			&& tank.Log == "killed up limbo uninit ");
		// Neither: the jumpjet's own.
		soldier.Log.clear();
		rig.Unit.ChronoWarpedByHouse = nullptr;
		rig.Unit.Location.Z = 3;
		cell.FirstObject = &soldier;
		soldier.NextObject = nullptr;
		rig.Loco.Process_Crashing();
		Check("crushed, no killer: the jumpjet's", soldier.Log == "destroyed up limbo uninit " && soldier.Destroyer == &rig.Unit);
		cell.FirstObject = nullptr;
		soldier.Type = nullptr;
		tank.Type = nullptr;
	}
	{
		// Anything else takes its whole health as CrushWarhead damage,
		// defenses ignored, from the magnetron's owner (no house) ...
		Rig rig(3);
		WarheadTypeClass * const warhead = reinterpret_cast<WarheadTypeClass *>(&house);
		WarheadTypeClass * const saved = RulesClass::Instance->CrushWarhead;
		RulesClass::Instance->CrushWarhead = warhead;
		Victim<FakeTerrain> tree;
		tree.Health = 120;
		cell.FirstObject = &tree;
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.BeingManipulatedBy = &magnetron;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Loco.Process_Crashing();
		Check("a tree: crushed by the magnetron", tree.DamagesReceived == 1 && tree.LastDamage == 120 && tree.LastDamageDistance == 0
			&& tree.LastDamageWarhead == warhead && tree.LastDamageAttacker == &magnetron && tree.LastDamageIgnoredDefenses
			&& !tree.LastDamagePreventedEscape && tree.LastDamageHouse == nullptr && tree.Log.empty());
		Check("a tree: then the ground, the crash over", rig.Ended() && rig.Unit.DestinationsSet == 1);
		// ... or from the jumpjet and the house that warped it.
		rig.Unit.Location.Z = 3;
		rig.Loco.State = JumpjetLocomotionClass::Crashing;
		rig.Unit.ChronoWarpedByHouse = &house;
		rig.Loco.Process_Crashing();
		Check("a tree: crushed by the jumpjet", tree.DamagesReceived == 2 && tree.LastDamageAttacker == &rig.Unit
			&& tree.LastDamageHouse == &house);
		cell.FirstObject = nullptr;
		RulesClass::Instance->CrushWarhead = saved;
	}
}

// --- A bridge deck ------------------------------------------------------------

void TestBridge()
{
	world.Reset();
	world.At(6, 6).Flags |= 0x100u;
	int const deck = MapClass::Instance.GetZPos(Middle(6, 6)) + InitialValues::g_abc5dc;
	Check("bridge: the deck 416 up", deck == 416);
	{
		// Through the deck (418 to 413), not manipulated: the crash ends on
		// it.
		Rig rig(deck + 2, 6, 6);
		rig.Loco.Process_Crashing();
		Check("through the deck: ended above the ground", rig.Unit.Location.Z == deck - 3 && rig.Ended());
	}
	{
		// From below it: still falling.
		Rig rig(deck - 1, 6, 6);
		rig.Loco.Process_Crashing();
		Check("below the deck: falling", rig.Loco.State == JumpjetLocomotionClass::Crashing && rig.Unit.Notices.empty());
	}
	{
		// Manipulated and held: the deck's ground (never water) is free, so
		// it descends, on the bridge.
		world.At(6, 6).Land = LandType::Water;
		Rig rig(deck + 2, 6, 6);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Unit.SpeedPercentage = 5.0;
		rig.Unit.Blocked = 0;
		rig.Loco.Process_Crashing();
		Check("onto the deck: on the bridge", rig.Unit.OnBridge && !rig.Unit.IsSinking);
		Check("onto the deck: speed 5 counts (not water): ended", rig.Ended());
		world.At(6, 6).Land = LandType::Clear;
	}
	{
		Rig rig(deck + 2, 6, 6);
		rig.Unit.IsBeingManipulated = true;
		rig.Unit.IsAttackedByLocomotor = true;
		rig.Loco.Process_Crashing();
		Check("onto the deck, held: descending on the bridge", rig.Unit.OnBridge
			&& rig.Loco.State == JumpjetLocomotionClass::Descending);
	}
	world.At(6, 6).Flags &= ~0x100u;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int & bridge = InitialValues::g_abc5dc;
	int const savedBridge = bridge;
	bridge = 416;
	TestFall();
	TestLanding();
	TestGround();
	TestUnder();
	TestBridge();
	bridge = savedBridge;
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
