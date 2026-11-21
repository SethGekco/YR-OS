// UnitClass slots 53, 56 and 151 (wave 19b, upper range), on the wave 10a
// ground. Expected values by hand from the disassembly of 0x7440B0,
// 0x744720 and 0x740B10. Each body is called by its qualified name; the
// base bodies run converted (FootClass::Limbo 0x4DB260, pinned in
// w12a_limbo_test; TechnoClass::RegisterDestruction 0x702D40, w16u_
// technoscore_test; FootClass::Mission_Patrol 0x4D4280, w18l_footpatrol_
// test) with the techno slots FootClass's limbo asks recorded away. The
// flag is seen where HouseClass::DroppedFlag (0x4FBF60) plants it; the tag
// events through a volatile tag whose one trigger waits for a single kind
// (the trigger is destroyed when the kind is raised).
// VERIFIES 0x7440B0
// VERIFIES 0x744720
// VERIFIES 0x740B10
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "trigger/destroyedobjects.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "trigger/teventclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

// The techno slots FootClass's limbo asks, done with nothing.
class Quiet : public FakeUnit
{
public:
	void vt_entry_48C(bool, bool, bool, HouseClass *) override {}
	void DestroyGap() override {}
	int GetThreatValue() const override { return 0; }
	void RadarTrackingStop() override {}
	void StopMoving() override {}
};

HouseClass * houses[2];

void TestLimbo(World & world)
{
	static HouseTypeClass country;
	country.ArrayIndex = 4;
	static HouseClass own;
	static HouseClass flagOwner;
	own.Type = &country;
	own.ArrayIndex = 0;
	flagOwner.Type = &country;
	flagOwner.ArrayIndex = 1;
	houses[0] = &own;
	houses[1] = &flagOwner;
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 2;
	static UnitTypeClass type;
	type.DontScore = true;

	Quiet unit;
	unit.Type = &type;
	unit.Owner = &own;
	unit.InLimbo = false;
	unit.Location = CoordStruct{6 * 256 + 128, 7 * 256 + 128, 0};
	unit.LastMapCoords = CellStruct{6, 7};
	unit.FlagHouseIndex = 1;
	// The flag's home, kept: DroppedFlag is asked not to clear it.
	world.At(9, 9).OverlayTypeIndex = 9;
	flagOwner.OurFlagCoords = CellStruct{9, 9};
	float const savedCost = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = 1.0f; // the Track speed of PlaceFlag's test
	Game::IsActive = true; // ObjectClass's limbo does nothing otherwise
	bool const result = unit.UnitClass::Limbo();
	Check("limbo: FootClass's body took it off", result && unit.InLimbo);
	Check("limbo: the flag dropped where it stood", (world.At(6, 7).Flags & static_cast<unsigned>(CellFlag::FlagPresent)) != 0
		&& world.At(6, 7).WallOwnerIndex == 4 && flagOwner.OurFlagCarrier == &world.At(6, 7));
	Check("limbo: no flag carried any more", unit.FlagHouseIndex == -1);
	Check("limbo: the home kept", world.At(9, 9).OverlayTypeIndex == 9 && flagOwner.OurFlagCoords.X == 9
		&& flagOwner.OurFlagCoords.Y == 9);

	// Already in limbo: FootClass's body says no; nothing more.
	unit.FlagHouseIndex = 1;
	flagOwner.OurFlagCarrier = nullptr;
	Check("in limbo: false", !unit.UnitClass::Limbo());
	Check("in limbo: the flag kept", unit.FlagHouseIndex == 1 && flagOwner.OurFlagCarrier == nullptr);

	// No flag: nothing dropped.
	world.Reset();
	unit.InLimbo = false;
	unit.FlagHouseIndex = -1;
	Check("no flag: true", unit.UnitClass::Limbo() && unit.InLimbo);
	Check("no flag: nothing planted", (world.At(6, 7).Flags & static_cast<unsigned>(CellFlag::FlagPresent)) == 0
		&& flagOwner.OurFlagCarrier == nullptr);

	world.Reset();
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	Game::IsActive = false;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1] = savedCost;
}

// Whether `kill` raises event `kind` at `victim`, the trigger's type
// carried on by a hijacker when `transfer`.
template <typename Kill>
bool Raises(TechnoClass & victim, int kind, bool transfer, Kill kill)
{
	static TagTypeClass tagType;
	tagType.Persistence = 0; // volatile
	TEventClass event;
	event.EventKind = kind;
	event.Value = -1;
	TriggerTypeClass triggerType;
	triggerType.FirstEvent = &event;
	triggerType.MustTransfer = transfer;
	TriggerClass trigger;
	trigger.Type = &triggerType;
	trigger.Enabled = true;
	TagClass tag;
	tag.Type = &tagType;
	tag.FirstTrigger = &trigger;
	tag.InstanceCount = 1;
	victim.AttachedTag = &tag;
	int const destroyed = DestroyedObjects.Count;
	kill();
	bool const raised = trigger.Destroyed;
	victim.AttachedTag = nullptr;
	DestroyedObjects.Count = destroyed;
	triggerType.FirstEvent = nullptr; // its destructor deletes the chain
	return raised;
}

void TestRegisterDestruction()
{
	static HouseTypeClass country;
	static HouseClass victims;
	static HouseClass killers;
	victims.Type = &country;
	killers.Type = &country;
	killers.ArrayIndex = 1;
	static UnitTypeClass type;
	type.DontScore = true; // TechnoClass's body stops after its events
	FakeUnit tank;
	tank.Type = &type;
	tank.Owner = &victims;
	tank.IsAlive = true;
	FakeUnit hunter;
	hunter.Type = &type;
	hunter.Owner = &killers;

	auto die = [&](TechnoClass * by) { return [&tank, by] { tank.UnitClass::RegisterDestruction(by); }; };
	Check("a culprit: 7", Raises(tank, 7, false, die(&hunter)));
	Check("a culprit: 0x30", Raises(tank, 0x30, false, die(&hunter)));
	Check("a culprit: 0x1D", Raises(tank, 0x1D, false, die(&hunter)));
	Check("a culprit: TechnoClass's 6 too", Raises(tank, 6, false, die(&hunter)));
	Check("no culprit: no 7", !Raises(tank, 7, false, die(nullptr)));
	Check("no culprit: 0x30", Raises(tank, 0x30, false, die(nullptr)));
	Check("no culprit: 0x1D", Raises(tank, 0x1D, false, die(nullptr)));

	// IsAlive is not asked here (TechnoClass's body asks it for its own).
	tank.IsAlive = false;
	Check("dead already: 0x30 all the same", Raises(tank, 0x30, false, die(&hunter)));
	Check("dead already: TechnoClass's 6 not", !Raises(tank, 6, false, die(&hunter)));
	tank.IsAlive = true;

	// A hijacker inside and a tag to carry on: none of the three.
	tank.HijackerInfantryType = 2;
	Check("hijacked, carried on: no 7", !Raises(tank, 7, true, die(&hunter)));
	Check("hijacked, carried on: no 0x30", !Raises(tank, 0x30, true, die(&hunter)));
	Check("hijacked, carried on: TechnoClass's 6 still", Raises(tank, 6, true, die(&hunter)));
	Check("hijacked, not carried on: 0x1D", Raises(tank, 0x1D, false, die(&hunter)));
	tank.HijackerInfantryType = -1;
	Check("carried on, no hijacker: 7", Raises(tank, 7, true, die(&hunter)));

	// No tag: TechnoClass's body alone (nothing to see, nothing breaks).
	tank.AttachedTag = nullptr;
	tank.UnitClass::RegisterDestruction(&hunter);
	Check("no tag: fine", tank.AttachedTag == nullptr);
}

void TestPatrol()
{
	static UnitTypeClass type;
	type.DeployTime = 0.5;
	FakeUnit truck;
	truck.Type = &type;
	static CellClass somewhere;
	// Step 3 with a destination: FootClass's patrol restarts at step 0
	// and answers 1.
	auto ready = [&] {
		truck.MissionStatus = 3;
		truck.Destination = &somewhere;
		truck.IsHarvesting = true;
	};

	ready();
	truck.UnloadTimer = TransitionTimer();
	CheckIs("idle timer: FootClass's answer", truck.UnitClass::Mission_Patrol(), 1);
	Check("idle timer: harvesting stops, step 0", !truck.IsHarvesting && truck.MissionStatus == 0);
	Check("idle timer: left alone", truck.UnloadTimer.AreStates00() && truck.UnloadTimer.Rate2 == 0);

	// A timer heading for 11: started again toward 10 for the DeployTime
	// (0.5 * 900 frames).
	ready();
	truck.UnloadTimer = TransitionTimer();
	truck.UnloadTimer.StartTimer11(2.0);
	CheckIs("running timer: FootClass's answer", truck.UnitClass::Mission_Patrol(), 1);
	Check("running timer: toward 10, DeployTime", truck.UnloadTimer.AreStates10() && truck.UnloadTimer.Rate2 == 450);
	Check("running timer: harvesting stops", !truck.IsHarvesting);
	truck.Destination = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	TestLimbo(world);
	TestRegisterDestruction();
	TestPatrol();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
