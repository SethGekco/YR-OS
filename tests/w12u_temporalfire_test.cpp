// A temporal weapon fires at a target (wave 12b, upper range).
// VERIFIES 0x71AF20
//
// Expected values by hand from the disassembly. The announcer is seen as in
// w12u_super_test: with a stream and empty queues a requested line waits.
#include "w10a_world.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "audio/audiostream.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "library/library.h"
#include "radar/radareventclass.h"
#include "temporal/temporalclass.h"
#include "unittype/unittypeclass.h"

using namespace W10a;

namespace {

World * theWorld = nullptr;

struct Speech
{
	Speech()
	{
		VoxClass::QueuedInterrupts.InitHead();
		VoxClass::Criticals.InitHead();
		for (AudioListNode & queue : VoxClass::PriorityQueues) {
			queue.InitHead();
		}
		VoxClass::Reserved = nullptr;
		VoxClass::Current = nullptr;
		VoxClass::DisableCount = 0;
		VoxClass::QueuesReady = 1;
		VoxClass::Stream = &stream;
		miner = new VoxClass("EVA_OreMinerUnderAttack");
	}
	void Quiet()
	{
		VoxClass::ClearQueues();
		VoxClass::Current = nullptr;
	}
	bool MinerWaits() const { return miner->State == VoxClass::Waiting; }
	AudioStream stream;
	VoxClass * miner = nullptr;
};

bool NewEvent(int before, int type, short x, short y)
{
	return RadarEventClass::Array.Count == before + 1 && RadarEventClass::Array.Items[before]->Type == type
		&& RadarEventClass::Array.Items[before]->MapCoords.X == x && RadarEventClass::Array.Items[before]->MapCoords.Y == y;
}

void TestUnit(Speech & speech)
{
	theWorld->Reset();
	HouseTypeClass country;
	HouseClass player;
	player.Type = &country;
	player.IsInPlayerControl = true;
	HouseClass::CurrentPlayer = &player;
	FakeTechno owner(AbstractType::Infantry);

	static UnitTypeClass type;
	type.Warpable = true;
	type.Strength = 300;
	type.Harvester = true;
	FakeUnit miner;
	miner.Type = &type;
	miner.Owner = &player;
	miner.TubeIndex = -1;
	miner.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0};
	miner.InLimbo = false;
	miner.IsOnMap = true;
	LentLocomotor minerLegs(miner); // Fire asks a target's destination

	// The owner's own weapon at work lets its target go.
	FakeTechno earlier(AbstractType::Unit);
	TemporalClass ownWeapon(&owner);
	ownWeapon.Target = &earlier;
	earlier.TemporalTargetingMe = &ownWeapon;
	earlier.BeingWarpedOut = true;
	owner.TemporalImUsing = &ownWeapon;

	speech.Quiet();
	int const events = RadarEventClass::Array.Count;
	TemporalClass weapon(&owner);
	weapon.Fire(&miner);
	Check("the owner's weapon let go", ownWeapon.Target == nullptr && !earlier.BeingWarpedOut
		&& earlier.TemporalTargetingMe == nullptr);
	Check("the miner is the weapon's alone", weapon.Target == &miner && miner.TemporalTargetingMe == &weapon
		&& weapon.NextTemporal == nullptr && weapon.PrevTemporal == nullptr);
	Check("warp remaining: Strength 300 times 10", weapon.WarpRemaining == 3000);
	Check("being warped out, marked changed", miner.BeingWarpedOut && miner.Marks == 1
		&& miner.LastMark == MarkType::Change);
	Check("the player's miner: event 4 at its cell", NewEvent(events, 4, 5, 6));
	Check("and the announcer's line", speech.MinerWaits());

	// A second weapon joins in front of the one at work: no new event.
	speech.Quiet();
	TemporalClass helper(&owner);
	helper.WarpRemaining = 7;
	helper.Fire(&miner);
	Check("a helper: in front of the weapon at work", helper.Target == &miner && helper.NextTemporal == &weapon
		&& weapon.PrevTemporal == &helper && helper.PrevTemporal == nullptr && miner.TemporalTargetingMe == &weapon);
	Check("a helper: its warp untouched, no event, no line", helper.WarpRemaining == 7
		&& RadarEventClass::Array.Count == events + 1 && !speech.MinerWaits());
	Check("a helper: marked again", miner.Marks == 2);

	// A third goes between the helper and the weapon at work.
	TemporalClass third(&owner);
	third.Fire(&miner);
	Check("a third: between", third.NextTemporal == &weapon && third.PrevTemporal == &helper
		&& helper.NextTemporal == &third && weapon.PrevTemporal == &third);

	// An owner being warped itself does nothing more than the preliminaries.
	TemporalClass blocked(&owner);
	TemporalClass warping(&owner);
	owner.TemporalTargetingMe = &warping;
	owner.TemporalImUsing = nullptr;
	blocked.Fire(&miner);
	Check("an owner being warped: no target", blocked.Target == nullptr && blocked.NextTemporal == nullptr
		&& miner.Marks == 3);
	owner.TemporalTargetingMe = nullptr;

	// Not warpable: nothing.
	type.Warpable = false;
	FakeUnit other;
	other.Type = &type;
	other.Owner = &player;
	TemporalClass refused(&owner);
	refused.Fire(&other);
	Check("not warpable: nothing", refused.Target == nullptr && other.TemporalTargetingMe == nullptr
		&& !other.BeingWarpedOut);
	type.Warpable = true;

	// Not the player's harvester: no event.
	HouseClass stranger;
	stranger.Type = &country;
	FakeUnit theirs;
	theirs.Type = &type;
	theirs.Owner = &stranger;
	theirs.TubeIndex = -1;
	theirs.Location = CoordStruct{12 * 256, 12 * 256, 0};
	LentLocomotor theirLegs(theirs);
	TemporalClass atTheirs(&owner);
	int const before = RadarEventClass::Array.Count;
	atTheirs.Fire(&theirs);
	Check("another house's miner: no event", RadarEventClass::Array.Count == before && theirs.BeingWarpedOut);

	// A Gattling target winds down a step.
	static UnitTypeClass gattling;
	gattling.Warpable = true;
	gattling.IsGattling = true;
	gattling.RateDown = 5;
	FakeUnit spinner;
	spinner.Type = &gattling;
	spinner.Owner = &stranger;
	spinner.GattlingValue = 20;
	LentLocomotor spinnerLegs(spinner);
	TemporalClass atSpinner(&owner);
	atSpinner.Fire(&spinner);
	Check("a Gattling target: 20 - 5", spinner.GattlingValue == 15);

	HouseClass::CurrentPlayer = nullptr;
	for (int i = RadarEventClass::Array.Count - 1; i >= events; --i) {
		RadarEventClass * const event = RadarEventClass::Array.Items[i];
		RadarEventClass::Array.RemoveItem(i);
		delete event;
	}
}

// Library Delta 4 (Phobos 0.4): an open-topped transport starting to be
// warped has its passengers' temporal weapons let go, and lets go of what
// its own locomotor warhead holds; Delta 3 leaves both.
void TestOpenTopped()
{
	theWorld->Reset();
	HouseTypeClass country;
	HouseClass house;
	house.Type = &country;
	FakeTechno owner(AbstractType::Infantry);
	static UnitTypeClass carrier;
	carrier.Warpable = true;
	carrier.Strength = 200;
	carrier.OpenTopped = true;
	static UnitTypeClass riderType;
	riderType.Strength = 100;
	for (Library::Id const id : {Library::Id::Delta3, Library::Id::Delta4}) {
		Library::Clear();
		Library::Select(id);
		FakeUnit transport;
		transport.Type = &carrier;
		transport.Owner = &house;
		transport.TubeIndex = -1;
		transport.Location = CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0};
		transport.InLimbo = false;
		transport.IsOnMap = true;
		LentLocomotor legs(transport);
		FakeUnit rider;
		rider.Type = &riderType;
		rider.Owner = &house;
		transport.Passengers.AddPassenger(&rider);
		FakeTechno victim(AbstractType::Unit);
		TemporalClass riderWeapon(&rider);
		riderWeapon.Target = &victim;
		victim.TemporalTargetingMe = &riderWeapon;
		victim.BeingWarpedOut = true;
		rider.TemporalImUsing = &riderWeapon;
		// Its own locomotor warhead holding something.
		FakeFoot held(AbstractType::Unit);
		transport.LocomotorTarget = &held;
		held.LocomotorSource = &transport;
		held.IsAttackedByLocomotor = true;
		TemporalClass freezer(&owner);
		freezer.Fire(&transport);
		bool const delta4 = id == Library::Id::Delta4;
		Check(delta4 ? "delta4 warped: its locomotor hold lets go" : "delta3 warped: its locomotor hold stays",
			delta4 ? transport.LocomotorTarget == nullptr && held.LocomotorSource == nullptr && held.IsLetGoByLocomotor
				   : transport.LocomotorTarget == &held && held.LocomotorSource == &transport);
		transport.LocomotorTarget = nullptr;
		held.LocomotorSource = nullptr;
		Check(delta4 ? "delta4 open-topped warped: the passenger's weapon lets go"
					 : "delta3 open-topped warped: the passenger's weapon warps on",
			transport.BeingWarpedOut && (delta4 ? riderWeapon.Target == nullptr && !victim.BeingWarpedOut
												: riderWeapon.Target == &victim && victim.BeingWarpedOut));
		riderWeapon.Target = nullptr;
		victim.TemporalTargetingMe = nullptr;
		rider.TemporalImUsing = nullptr;
		freezer.Target = nullptr;
		transport.TemporalTargetingMe = nullptr;
		transport.Passengers.FirstPassenger = nullptr;
		transport.Passengers.NumPassengers = 0;
		rider.NextObject = nullptr;
	}
	Library::Clear();
}

void TestBuilding()
{
	theWorld->Reset();
	HouseTypeClass country;
	HouseClass player;
	player.Type = &country;
	player.IsInPlayerControl = true;
	HouseClass::CurrentPlayer = &player;
	FakeTechno owner(AbstractType::Infantry);

	BuildingTypeClass type;
	type.Warpable = true;
	type.Strength = 1000;
	FakeBuilding base;
	base.Type = &type;
	base.Owner = &player;
	base.HasPower = true;
	base.InLimbo = false;
	base.IsOnMap = true;
	base.Location = CoordStruct{3 * 256 + 128, 3 * 256 + 128, 0};

	int const events = RadarEventClass::Array.Count;
	TemporalClass weapon(&owner);
	weapon.Fire(&base);
	Check("a building: warp 10000", weapon.Target == &base && weapon.WarpRemaining == 10000
		&& base.TemporalTargetingMe == &weapon);
	Check("a building: the house told it is under attack (event 3)", RadarEventClass::Array.Count == events + 1
		&& RadarEventClass::Array.Items[events]->Type == 3);
	Check("a building: power and tech tree rechecked", player.RecheckPower && player.RecheckTechTree);
	Check("a building: switched off, warped, marked", !base.HasPower && base.BeingWarpedOut && base.Marks == 1);

	// Insignificant: the house hears nothing.
	type.Insignificant = true;
	FakeBuilding wall;
	wall.Type = &type;
	wall.Owner = &player;
	wall.InLimbo = false;
	wall.IsOnMap = true;
	wall.Location = CoordStruct{12 * 256, 3 * 256, 0};
	TemporalClass atWall(&owner);
	atWall.Fire(&wall);
	Check("insignificant: no event", RadarEventClass::Array.Count == events + 1 && wall.BeingWarpedOut);

	HouseClass::CurrentPlayer = nullptr;
	for (int i = RadarEventClass::Array.Count - 1; i >= events; --i) {
		RadarEventClass * const event = RadarEventClass::Array.Items[i];
		RadarEventClass::Array.RemoveItem(i);
		delete event;
	}
	Retire(base);
	Retire(wall);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	theWorld = &world;
	static Speech speech;
	TestUnit(speech);
	TestOpenTopped();
	TestBuilding();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
