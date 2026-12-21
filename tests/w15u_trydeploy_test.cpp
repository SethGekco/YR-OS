// A vehicle deploying into a building (wave 15b, upper range): the
// refusals and the turn of UnitClass::TryToDeploy, UnitClass::Mission_Hunt
// for a vehicle that deploys, and SlaveManagerClass::Deploy, on the wave
// 10a world. Expected values by hand from the disassembly. The vehicle is
// a FakeUnit whose deploy question (slot 197), marks (slot 73), first-link
// send (slot 157) and idle action (slot 286) are recorded; its locomotor
// records its occupation marks and turns. The building type answers the
// placement question (slot 42) as the test says and records the cells.
// Not exercised: the building made and placed (GameNew<BuildingClass> and
// BuildingClass::Unlimbo onward), and the EVA line for the player (no
// voice is listed in the test world, so it plays nothing either way).
// VERIFIES 0x7393C0
// VERIFIES 0x73EFC0
// VERIFIES 0x6B0D10
#include "w12n_common.h"

#include "buildingtype/buildingtypeclass.h"
#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "mission/missioncontrolclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "spawn/slavemanagerclass.h"
#include "unittype/unittypeclass.h"

#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// The building the vehicle deploys into: placeable where the test says.
struct Yard : BuildingTypeClass
{
	bool CanPlaceHere(CellStruct * cell, HouseClass * owner) const override
	{
		Asked.push_back(*cell);
		LastOwner = owner;
		return Place;
	}
	bool Place = false;
	mutable std::vector<CellStruct> Asked;
	mutable HouseClass * LastOwner = reinterpret_cast<HouseClass *>(1);
};

// Its locomotor: moving as the test says; the marks ('u', 'd') and turns
// recorded.
struct Wheels : FakeLocomotion
{
	bool OPENYR_SYSTEM_CALL Is_Moving() override { return Moving; }
	bool OPENYR_SYSTEM_CALL Is_Moving_Now() override { return MovingNow; }
	void OPENYR_SYSTEM_CALL Do_Turn(DirStruct facing) override { Turns.push_back(facing.Raw); }
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override { (*Log) += mark == MarkType::Up ? 'u' : 'd'; }
	bool Moving = false;
	bool MovingNow = false;
	std::vector<unsigned> Turns;
	std::string * Log = nullptr;
};

// The vehicle: its marks ('U', 'D') into the same log.
struct Deployer : FakeUnit
{
	bool CanDeploySlashUnload() const override { return CanDeploy; }
	bool Mark(MarkType mark) override
	{
		Log += mark == MarkType::Up ? 'U' : 'D';
		return true;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(command);
		return RadioCommand::AnswerPositive;
	}
	bool UpdateIdleAction() override
	{
		++Idles;
		return false;
	}
	bool CanDeploy = true;
	std::string Log;
	std::vector<RadioCommand> Sent;
	int Idles = 0;
};

struct Slave : FakeInfantry
{
	void Guard() override { ++Guards; }
	int Guards = 0;
};

bool Same(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

void TestSlaveDeploy()
{
	Slave a;
	Slave b;
	SlaveControl n0;
	SlaveControl n1;
	SlaveControl n2;
	n0.Slave = &a;
	n0.State = SlaveControl::Harvesting;
	n1.Slave = &b;
	n1.State = SlaveControl::Dead;
	n2.Slave = nullptr;
	SlaveManagerClass manager{};
	manager.SlaveNodes.AddItem(&n0);
	manager.SlaveNodes.AddItem(&n1);
	manager.SlaveNodes.AddItem(&n2);
	// Only from rest.
	manager.State = SlaveManagerClass::Working;
	manager.LastScanFrame = 5;
	manager.Deploy();
	Check("slave deploy: working already, nothing", manager.State == SlaveManagerClass::Working
		&& manager.LastScanFrame == 5 && a.Guards == 0);
	manager.State = SlaveManagerClass::Ready;
	manager.Deploy();
	Check("slave deploy: working, no more scans", manager.State == SlaveManagerClass::Working
		&& manager.LastScanFrame == 0x7FFFFFFF);
	Check("slave deploy: the live slave guards, not the dead one", a.Guards == 1 && b.Guards == 0);
	manager.SlaveNodes.Clear();
}

} // namespace

int main()
{
	world = new World; // never freed, as the other tests on this world
	TestSlaveDeploy();

	static HouseClass house;
	house.IsHumanPlayer = true;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	static UnitTypeClass type;
	type.StupidHunt = true;
	static Yard yard;
	yard.Shape = Foundation::_2x2;
	yard.DeployFacing = 96;
	type.DeploysInto = &yard;
	Deployer unit;
	unit.Type = &type;
	unit.Owner = &house;
	Place(unit, Centre(5, 5));
	unit.PrimaryFacing.SetCurrent(Dir(0x4000)); // 64 of 256
	Wheels wheels;
	wheels.Log = &unit.Log;
	unit.Locomotor = &wheels;

	auto reset = [&] {
		unit.Log.clear();
		unit.Sent.clear();
		wheels.Turns.clear();
		yard.Asked.clear();
		unit.IsDeploying = true;
		unit.QueuedMission = Mission::None;
	};

	// The refusals before anything is marked.
	reset();
	unit.CanDeploy = false;
	Check("cannot deploy: false, not deploying", !unit.TryToDeploy() && !unit.IsDeploying && unit.Log.empty());
	unit.CanDeploy = true;
	reset();
	unit.Destination = &world->At(7, 7);
	Check("a destination: false, left deploying", !unit.TryToDeploy() && unit.IsDeploying && unit.Log.empty());
	unit.Destination = nullptr;
	// No locomotor: a COM error in the executable (FIX
	// UnitDeployNoLocomotor).
	if constexpr (Fixes::Enabled) {
		reset();
		unit.Locomotor = nullptr;
		Check("no locomotor: false", !unit.TryToDeploy() && unit.IsDeploying && unit.Log.empty());
		unit.Locomotor = &wheels;
	}
	reset();
	wheels.Moving = true;
	Check("moving: false", !unit.TryToDeploy() && unit.IsDeploying && unit.Log.empty());
	wheels.Moving = false;
	reset();
	type.DeploysInto = nullptr;
	Check("nothing to deploy into: false", !unit.TryToDeploy() && unit.IsDeploying && unit.Log.empty());
	type.DeploysInto = &yard;

	// No room: off the cells while asked, back on, not deploying, told to
	// guard. A 2x2 building at the vehicle's cell; a 3x3 one up and left.
	reset();
	Check("no room: false", !unit.TryToDeploy());
	Check("no room: the cell asked, no owner", yard.Asked.size() == 1 && Same(yard.Asked[0], 5, 5) && yard.LastOwner == nullptr);
	Check("no room: marked up and down", unit.Log == "UudD");
	Check("no room: not deploying, guard queued", !unit.IsDeploying && unit.QueuedMission == Mission::Guard
		&& unit.Sent.empty() && wheels.Turns.empty());
	reset();
	yard.Shape = Foundation::_3x3;
	Check("no room, wider than two: up and left", !unit.TryToDeploy() && yard.Asked.size() == 1 && Same(yard.Asked[0], 4, 4));
	yard.Shape = Foundation::_2x2;
	// A computer's vehicle: the place is flushed (nothing stands there).
	house.IsHumanPlayer = false;
	reset();
	Check("no room, computer: false, not deploying", !unit.TryToDeploy() && !unit.IsDeploying && unit.Log == "UudD");
	house.IsHumanPlayer = true;

	// Room, but facing 64 against the building's 96: the locomotor turns
	// it (raw 96 << 8), the first link is let go, deploying, true.
	yard.Place = true;
	reset();
	unit.IsDeploying = false;
	Check("turn: true, deploying", unit.TryToDeploy() && unit.IsDeploying);
	Check("turn: marked up and down once", unit.Log == "UudD");
	Check("turn: to 96", wheels.Turns.size() == 1 && wheels.Turns[0] == 0x6000);
	Check("turn: the link let go", unit.Sent.size() == 1 && unit.Sent[0] == RadioCommand::NotifyUnlink);
	// Already turning: not told again.
	reset();
	wheels.MovingNow = true;
	Check("turning: true, no new turn", unit.TryToDeploy() && wheels.Turns.empty() && unit.Sent.size() == 1);
	wheels.MovingNow = false;
	// The facing rounds to the nearest of 256: raw 0x5F7F is 95.
	reset();
	unit.PrimaryFacing.SetCurrent(Dir(0x5F7F));
	Check("raw 0x5F7F: 95, turned", unit.TryToDeploy() && wheels.Turns.size() == 1);
	unit.PrimaryFacing.SetCurrent(Dir(0x4000));

	// Mission_Hunt. The hunt's rate 0.5: 450 frames plus 0 to 2.
	MissionControlClass & hunt = MissionControlClass::Array[static_cast<int>(Mission::Hunt)];
	double const savedRate = hunt.Rate;
	hunt.Rate = 0.5;
	unit.CurrentMission = Mission::Hunt;
	auto inRange = [](int delay) { return delay >= 450 && delay <= 452; };
	// Nothing to deploy into: the foot's hunt (a stupid hunter of a human
	// house: its idle action).
	type.DeploysInto = nullptr;
	reset();
	unit.MissionStatus = 0;
	int delay = unit.Mission_Hunt();
	Check("hunt, no building: the foot's", inRange(delay) && unit.Idles == 1 && unit.Log.empty() && unit.MissionStatus == 0);
	type.DeploysInto = &yard;
	// A human's vehicle: finds the clear spot (the place one up and left
	// is free) and deploys: the turn; status 1.
	reset();
	unit.IsDeploying = false;
	delay = unit.Mission_Hunt();
	Check("hunt, human: deploys", inRange(delay) && unit.MissionStatus == 1 && unit.IsDeploying && wheels.Turns.size() == 1);
	Check("hunt, human: the spot then the place asked", yard.Asked.size() == 2 && Same(yard.Asked[0], 4, 4)
		&& Same(yard.Asked[1], 5, 5) && unit.Log == "UDUudD");
	// Status 1: waits while deploying, back to 0 when it is not.
	reset();
	delay = unit.Mission_Hunt();
	Check("hunt, deploying: waits", inRange(delay) && unit.MissionStatus == 1 && unit.Log.empty());
	unit.IsDeploying = false;
	delay = unit.Mission_Hunt();
	Check("hunt, done deploying: status 0", inRange(delay) && unit.MissionStatus == 0 && unit.Log.empty());
	// No clear spot (the place up and left, then the 36 spots around):
	// status stays 0, nothing deploys.
	yard.Place = false;
	reset();
	unit.IsDeploying = false;
	delay = unit.Mission_Hunt();
	Check("hunt, no spot: status 0", inRange(delay) && unit.MissionStatus == 0 && wheels.Turns.empty()
		&& unit.Log == "UD" && yard.Asked.size() == 37);
	yard.Place = true;
	// A computer's vehicle with no target and a building that is not a
	// construction yard: the foot's hunt (no base centre: nothing more).
	house.IsHumanPlayer = false;
	reset();
	int const idles = unit.Idles;
	delay = unit.Mission_Hunt();
	Check("hunt, computer, no target: the foot's", inRange(delay) && unit.MissionStatus == 0 && unit.Log.empty()
		&& unit.Idles == idles && unit.QueuedMission == Mission::None);
	// With a target: deploys.
	unit.Target = &world->At(9, 9);
	reset();
	unit.IsDeploying = false;
	delay = unit.Mission_Hunt();
	Check("hunt, computer, a target: deploys", inRange(delay) && unit.MissionStatus == 1 && wheels.Turns.size() == 1);
	unit.Target = nullptr;
	unit.MissionStatus = 0;
	// No target, but a construction yard (BuildConst): deploys.
	world->Rules.BuildConst.AddItem(&yard);
	reset();
	unit.IsDeploying = false;
	delay = unit.Mission_Hunt();
	Check("hunt, computer, a construction yard: deploys", inRange(delay) && unit.MissionStatus == 1 && wheels.Turns.size() == 1);
	unit.MissionStatus = 0;
	// LIBRARY Delta6 [AI] AIAutoDeployMCV=no (Phobos 0.5): while its house
	// has a construction yard, the foot's hunt; with none, it deploys.
	{
		CCINIClass ini;
		ini.WriteString("AI", "AIAutoDeployMCV", "no");
		Library::Clear();
		Library::Select(Library::Id::Delta6);
		Library::Read_General(&ini);
		static FakeBuilding yardOwned;
		BuildingClass * const owned = &yardOwned;
		house.ConYards.AddItem(owned);
		reset();
		unit.IsDeploying = false;
		delay = unit.Mission_Hunt();
		Check("delta6 AIAutoDeployMCV=no, a yard owned: the foot's hunt", inRange(delay) && unit.MissionStatus == 0
			&& wheels.Turns.empty() && unit.Log.empty() && yard.Asked.empty());
		house.IsHumanPlayer = true;
		reset();
		unit.IsDeploying = false;
		delay = unit.Mission_Hunt();
		Check("delta6 AIAutoDeployMCV=no, a human's: deploys", inRange(delay) && unit.MissionStatus == 1 && wheels.Turns.size() == 1);
		unit.MissionStatus = 0;
		house.IsHumanPlayer = false;
		house.ConYards.Clear();
		reset();
		unit.IsDeploying = false;
		delay = unit.Mission_Hunt();
		Check("delta6 AIAutoDeployMCV=no, no yard: deploys", inRange(delay) && unit.MissionStatus == 1 && wheels.Turns.size() == 1);
		unit.MissionStatus = 0;
		house.ConYards.AddItem(owned);
		Library::Clear();
		Library::Select(Library::Id::Delta5);
		Library::Read_General(&ini);
		reset();
		unit.IsDeploying = false;
		delay = unit.Mission_Hunt();
		Check("delta5 AIAutoDeployMCV=no: not read, deploys", inRange(delay) && unit.MissionStatus == 1 && wheels.Turns.size() == 1);
		unit.MissionStatus = 0;
		house.ConYards.Clear();
		Library::Clear();
	}
	world->Rules.BuildConst.Clear();
	house.IsHumanPlayer = true;

	hunt.Rate = savedRate;
	unit.Locomotor = nullptr;
	unit.CurrentMission = Mission::None;
	SessionClass::Instance.GameMode = savedMode;
	HouseClass::CurrentPlayer = savedPlayer;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
