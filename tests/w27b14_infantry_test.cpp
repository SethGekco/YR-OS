// InfantryClass functions of wave 27, batch b14, on the wave 10a world
// (legal cells: 4 < x + y <= 26, x and y less than 4 apart). Expected
// values by hand from the disassembly:
// - 0x520260 Check_Off_Map, with its cut-off rest 0x520270: a soldier of a
//   team (+0x5D4) that is in the playfield (+0x3D5) tells the team it is
//   leaving the map (+0x82); then a soldier of no team whose mission (slot
//   97) is 5 (Guard) and whose Location (+0x9C) MapClass::CoordinatesLegal
//   (0x568350) refuses is stunned (slot 232) and uninitialised (slot 62),
//   answering true; otherwise false. The mission is asked only without a
//   team.
// - 0x522100 FliesAsJumpjet: false at once when the type (+0x6C0) is not
//   JumpJet (+0xD94); else whether the locomotor (+0x674), asked for
//   IPersist and released, has the jumpjet's class id (0x7E9AC0). A
//   jumpjet type without a locomotor raises a COM error (E_POINTER) in the
//   executable: only the FIX InfantryNullLocomotor build answers false.
// - 0x522540 Is_Deploy_Fire: the type's DeployFire (+0x6AC).
// - 0x522A60 Receive_Notice (the interface at +0x08): code 0x117B for a
//   BalloonHover (+0xD6A) or JumpJet type with a radio link tells the
//   first link NotifyUnloaded (slot 157, 8), then heads for the
//   ArchiveTarget (+0x218) when it is set and not the Destination (+0x5A4)
//   (slot 288 with 1), else aborts its motion (0x4DF0D0) and scatters from
//   the zero position (0xA8F200; slot 93 with 1, 0); true. Code 0x117C
//   for a Crashable (+0xD95) type: its coordinates (slot 18) to a cell
//   (each over 256 toward zero), a height of 0xA8F234 on a bridge head
//   (cell flag 0x100) else 0 (slot 115), the AirDeathFinish sequence (slot
//   342 with 0x24, 1, 0); true. Otherwise false; `value` is not read.
// VERIFIES 0x520260
// VERIFIES 0x520270
// VERIFIES 0x522100
// VERIFIES 0x522540
// VERIFIES 0x522A60
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "locomotion/walklocomotionclass.h"
#include "runtime/fixes.h"
#include "team/teamclass.h"

#include <cstdio>
#include <string>

using namespace W10a;

namespace {

std::string Log;

struct Soldier : FakeInfantry
{
	Mission GetCurrentMission() const override
	{
		Log += "mission;";
		return Asked;
	}
	void Stun() override { Log += "stun;"; }
	void UnInit() override { Log += "uninit;"; }
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Log += command == RadioCommand::NotifyUnloaded ? "unloaded;" : "other-command;";
		return RadioCommand::AnswerPositive;
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Log += unknown ? "dest+;" : "dest-;";
		Headed = destination;
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		Log += "scatter;";
		ScatterFrom = coords;
		ScatterMission = ignoreMission;
		ScatterDestination = ignoreDestination;
	}
	void SetHeight(int height) override
	{
		Log += "height;";
		Height = height;
	}
	bool PlayAnim(Sequence index, bool force, bool randomStartFrame) override
	{
		Log += "anim;";
		Played = index;
		PlayForce = force;
		PlayRandom = randomStartFrame;
		return true;
	}
	CoordStruct * GetCoords(CoordStruct * coords) const override
	{
		Log += "coords;";
		*coords = Where;
		return coords;
	}
	Mission Asked = Mission::Guard;
	AbstractClass * Headed = nullptr;
	CoordStruct ScatterFrom{-1, -1, -1};
	bool ScatterMission = false;
	bool ScatterDestination = true;
	int Height = -1;
	Sequence Played = Sequence::Ready;
	bool PlayForce = false;
	bool PlayRandom = true;
	CoordStruct Where{0, 0, 0};
};

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// --- 0x520260 / 0x520270 ----------------------------------------------------

void TestOffMap(InfantryTypeClass & type)
{
	Soldier & soldier = *new Soldier; // never deleted
	soldier.Type = &type;
	TeamClass team;

	// A team, in the playfield: the team told; the second part skipped
	// (no mission asked) even off the map on guard.
	soldier.Team = &team;
	soldier.IsInPlayfield = true;
	soldier.Location = Centre(0, 0);
	Log.clear();
	Check("off map, a team in the playfield: false", !soldier.InfantryClass::Check_Off_Map());
	Check("off map, a team in the playfield: leaving, nothing else", team.IsLeavingMap && Log.empty());

	// A team, not in the playfield: nothing.
	team.IsLeavingMap = false;
	soldier.IsInPlayfield = false;
	Log.clear();
	Check("off map, a team outside: false, nothing", !soldier.InfantryClass::Check_Off_Map() && !team.IsLeavingMap
		&& Log.empty());

	// No team, on guard, off the map: stunned, uninitialised, true.
	soldier.Team = nullptr;
	soldier.IsInPlayfield = true;
	Log.clear();
	Check("off map, guarding: true", soldier.InfantryClass::Check_Off_Map());
	Check("off map, guarding: the mission asked, stunned, gone", Log == "mission;stun;uninit;");

	// On the map: false.
	soldier.Location = Centre(5, 5);
	Log.clear();
	Check("on the map, guarding: false", !soldier.InfantryClass::Check_Off_Map() && Log == "mission;");
	// (8, 4) is outside the diamond (x and y 4 apart).
	soldier.Location = Centre(8, 4);
	Log.clear();
	Check("(8, 4), guarding: true", soldier.InfantryClass::Check_Off_Map() && Log == "mission;stun;uninit;");
	// Toward zero: -255 leptons is cell 0, off the map.
	soldier.Location = CoordStruct{-255, 5 * 256, 0};
	Log.clear();
	Check("(-255, 1280): cell (0, 5), legal? 0 + 5 > 4 and 5 apart: no", soldier.InfantryClass::Check_Off_Map()
		&& Log == "mission;stun;uninit;");
	soldier.Location = CoordStruct{3 * 256 + 255, 2 * 256, 0};
	Log.clear();
	Check("cell (3, 2): 3 + 2 > 4, legal: false", !soldier.InfantryClass::Check_Off_Map() && Log == "mission;");

	// Another mission: false, off the map or not.
	soldier.Location = Centre(0, 0);
	for (Mission other : {Mission::Sleep, Mission::Move, Mission::Attack, Mission::Hunt, Mission::None}) {
		soldier.Asked = other;
		Log.clear();
		Check("off map, not guarding: false", !soldier.InfantryClass::Check_Off_Map() && Log == "mission;");
	}
	soldier.Asked = Mission::Guard;
	// Not in the playfield and no team: the second part alone.
	soldier.IsInPlayfield = false;
	Log.clear();
	Check("off map, outside, no team: true", soldier.InfantryClass::Check_Off_Map() && Log == "mission;stun;uninit;");
}

// --- 0x522100, 0x522540 -----------------------------------------------------

void TestLocomotorAndDeploy(InfantryTypeClass & type)
{
	Soldier & soldier = *new Soldier; // never deleted
	soldier.Type = &type;
	JumpjetLocomotionClass * const jumpjet = new JumpjetLocomotionClass;
	jumpjet->RefCount = 1;
	WalkLocomotionClass * const walker = new WalkLocomotionClass;
	walker->RefCount = 1;

	type.JumpJet = false;
	soldier.Locomotor = jumpjet;
	Check("jumpjet: not a JumpJet type, false", !soldier.InfantryClass::FliesAsJumpjet() && jumpjet->RefCount == 1);
	soldier.Locomotor = nullptr;
	Check("jumpjet: not a JumpJet type, no locomotor asked", !soldier.InfantryClass::FliesAsJumpjet());

	type.JumpJet = true;
	soldier.Locomotor = jumpjet;
	Check("jumpjet: the jumpjet locomotor, true", soldier.InfantryClass::FliesAsJumpjet());
	Check("jumpjet: the query released", jumpjet->RefCount == 1 && soldier.Locomotor == jumpjet);
	soldier.Locomotor = walker;
	Check("jumpjet: a walker, false", !soldier.InfantryClass::FliesAsJumpjet() && walker->RefCount == 1);
	if constexpr (Fixes::Enabled) {
		soldier.Locomotor = nullptr;
		Check("jumpjet: no locomotor, false (FIX InfantryNullLocomotor)", !soldier.InfantryClass::FliesAsJumpjet());
	}
	soldier.Locomotor = nullptr;
	type.JumpJet = false;
	walker->Release();
	jumpjet->Release();

	type.DeployFire = true;
	Check("deploy fire: true", soldier.InfantryClass::Is_Deploy_Fire());
	type.DeployFire = false;
	Check("deploy fire: false", !soldier.InfantryClass::Is_Deploy_Fire());
}

// --- 0x522A60 ---------------------------------------------------------------

void TestNotice(World & theWorld, InfantryTypeClass & type)
{
	theWorld.Reset();
	Soldier & soldier = *new Soldier; // never deleted
	soldier.Type = &type;
	Soldier & other = *new Soldier; // never deleted
	other.Type = &type;
	Soldier & target = *new Soldier; // never deleted
	target.Type = &type;
	type.JumpJet = false;
	type.BalloonHover = false;
	type.Crashable = false;

	Log.clear();
	Check("notice: nothing applies, false", !soldier.InfantryClass::Receive_Notice(0x117B, 0)
		&& !soldier.InfantryClass::Receive_Notice(0x117C, 0) && !soldier.InfantryClass::Receive_Notice(7, 1)
		&& Log.empty());

	// A jumpjet without a link: false.
	type.JumpJet = true;
	Check("notice: jumpjet, no link, false", !soldier.InfantryClass::Receive_Notice(0x117B, 0) && Log.empty());

	// With a link, an ArchiveTarget other than the Destination: heads there.
	soldier.RadioLinks.Items[0] = &other;
	soldier.ArchiveTarget = &target;
	soldier.Destination = &other;
	soldier.unknown_5A0 = &other;
	Check("notice: jumpjet, true", soldier.InfantryClass::Receive_Notice(0x117B, 5));
	Check("notice: jumpjet, told, heads for the archive target", Log == "unloaded;dest+;" && soldier.Headed == &target
		&& soldier.unknown_5A0 == &other);
	// Another code: false.
	Log.clear();
	Check("notice: jumpjet, 0x117C, false", !soldier.InfantryClass::Receive_Notice(0x117C, 0) && Log.empty());

	// The ArchiveTarget is the Destination: the motion aborted, scatters
	// from the zero position.
	Log.clear();
	soldier.Destination = &target;
	Check("notice: at the archive target, true", soldier.InfantryClass::Receive_Notice(0x117B, 0));
	Check("notice: at the archive target, aborted, scatters", Log == "unloaded;scatter;"
		&& soldier.Destination == nullptr && soldier.unknown_5A0 == nullptr && soldier.ScatterFrom.X == 0
		&& soldier.ScatterFrom.Y == 0 && soldier.ScatterFrom.Z == 0 && soldier.ScatterMission
		&& !soldier.ScatterDestination);

	// No ArchiveTarget: the same.
	Log.clear();
	soldier.ArchiveTarget = nullptr;
	soldier.Destination = &other;
	Check("notice: no archive target, scatters", soldier.InfantryClass::Receive_Notice(0x117B, -3)
		&& Log == "unloaded;scatter;" && soldier.Destination == nullptr);

	// BalloonHover alone takes the same path.
	Log.clear();
	type.JumpJet = false;
	type.BalloonHover = true;
	Check("notice: balloon, scatters", soldier.InfantryClass::Receive_Notice(0x117B, 0) && Log == "unloaded;scatter;");

	// A link and a Crashable type: 0x117B is the first case; without the
	// link it falls through to the second, which wants 0x117C.
	type.Crashable = true;
	Log.clear();
	soldier.RadioLinks.Items[0] = nullptr;
	Check("notice: balloon, no link, 0x117B: false", !soldier.InfantryClass::Receive_Notice(0x117B, 0) && Log.empty());

	// 0x117C, Crashable: on the ground at a cell without a bridge head.
	int const savedBridge = InitialValues::g_a8f234;
	InitialValues::g_a8f234 = 123;
	soldier.Where = CoordStruct{5 * 256 + 255, 6 * 256, 900};
	Log.clear();
	Check("crash: true", soldier.InfantryClass::Receive_Notice(0x117C, 0));
	Check("crash: coordinates, height 0, the air death's end", Log == "coords;height;anim;" && soldier.Height == 0
		&& soldier.Played == Sequence::AirDeathFinish && soldier.PlayForce && !soldier.PlayRandom);
	// A bridge head at (5, 6): the bridge's height.
	theWorld.At(5, 6).Flags = 0x100;
	Log.clear();
	Check("crash on a bridge head: the bridge's height", soldier.InfantryClass::Receive_Notice(0x117C, 0)
		&& Log == "coords;height;anim;" && soldier.Height == 123);
	// The neighbour (6, 6) has none: the coordinate is cut, not rounded.
	theWorld.At(5, 6).Flags = 0;
	theWorld.At(6, 6).Flags = 0x100;
	Log.clear();
	soldier.InfantryClass::Receive_Notice(0x117C, 0);
	Check("crash: (1535, 1536) is cell (5, 6)", soldier.Height == 0);
	// Other flag bits are not the bridge head.
	theWorld.At(5, 6).Flags = 0xFEFF;
	soldier.InfantryClass::Receive_Notice(0x117C, 0);
	Check("crash: other flags, height 0", soldier.Height == 0);
	theWorld.At(5, 6).Flags = 0;
	theWorld.At(6, 6).Flags = 0;
	// Negative coordinates divide toward zero: (-200, 6 * 256) is cell
	// (0, 6); a bridge head there.
	theWorld.At(0, 6).Flags = 0x100;
	soldier.Where = CoordStruct{-200, 6 * 256 + 3, 0};
	soldier.InfantryClass::Receive_Notice(0x117C, 0);
	Check("crash: -200 is cell 0", soldier.Height == 123);
	theWorld.At(0, 6).Flags = 0;
	InitialValues::g_a8f234 = savedBridge;
	// Crashable but another code: false.
	Log.clear();
	Check("crash: another code, false", !soldier.InfantryClass::Receive_Notice(0x117D, 0) && Log.empty());

	type.BalloonHover = false;
	type.Crashable = false;
	soldier.ArchiveTarget = nullptr;
	soldier.Destination = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	InfantryTypeClass * const type = new InfantryTypeClass; // never deleted
	TestOffMap(*type);
	TestLocomotorAndDeploy(*type);
	TestNotice(theWorld, *type);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
