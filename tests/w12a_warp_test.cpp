// VERIFIES 0x4DF7F0 (FootClass::ChronoWarpTo)
// VERIFIES 0x522FE0 (InfantryClass::ChronoWarpTo)
//
// Wave 12a, foundation: the chrono warp of FootClass's slot 322 and
// InfantryClass's own body of it, once pending seams of HouseClass::
// ChronoWarpForcesTo. Expected values by hand from the disassembly: the
// order of the calls on the object and on its old locomotor, the fields
// set, the reference counts of the teleport locomotor (made with one
// reference, one more asked for IPiggyback and dropped, one taken by the
// object) and of the old locomotor (one more taken by the piggy-back, the
// object's own dropped). The teleport locomotor is the converted
// TeleportLocomotionClass (separately verified), made through the
// platform's class registry; the map is the wave 10a world's.
#include "w10a_world.h"

#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "locomotion/locomotionclass.h"
#include "locomotion/teleportlocomotionclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace W10a;

namespace {

World * world = nullptr;
std::vector<std::string> events;

void Log(char const * format, int a = 0, int b = 0, int c = 0, int d = 0)
{
	char line[96];
	std::snprintf(line, sizeof line, format, a, b, c, d);
	events.emplace_back(line);
}

bool Events(std::vector<std::string> const & expected) { return events == expected; }

// The locomotor the object had: records the three calls the warp makes on it.
struct Old : FakeLocomotion
{
	void OPENYR_SYSTEM_CALL Mark_All_Occupation_Bits(MarkType mark) override { Log("mark %d", static_cast<int>(mark)); }
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override { Log("track %d %d %d %d", track, coord.X, coord.Y, coord.Z); }
	void OPENYR_SYSTEM_CALL Force_Immediate_Destination(CoordStruct coord) override { Log("now %d %d %d", coord.X, coord.Y, coord.Z); }
};

// Records the object's own calls in the same list.
template<class Base>
struct Logged : Base
{
	using Base::Base;
	void UnmarkAllOccupationBits(CoordStruct const & coords) override
	{
		Log("unmark %d %d %d", coords.X, coords.Y, coords.Z);
		Base::UnmarkAllOccupationBits(coords);
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		if (destination == nullptr) {
			Log("dest null");
		} else {
			CellStruct const cell = static_cast<CellClass *>(destination)->MapCoords;
			Log("dest %d %d", cell.X, cell.Y);
		}
		Base::SetDestination(destination, unknown);
	}
};

using Vehicle = Logged<FakeFoot>;
using Soldier = Logged<FakeInfantry>;

// The teleport locomotor as the registry makes it; counts how many were
// made and how many are gone.
int made = 0;
int gone = 0;

struct Tele : TeleportLocomotionClass
{
	~Tele() override { ++gone; }
};

long MakeTele(ClassID const & interfaceId, void ** out)
{
	Tele * const tele = new Tele;
	++made;
	long const result = tele->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete tele;
	}
	return result;
}

// A locomotor without IPiggyback registered under the teleport's id.
struct Plain : FakeLocomotion
{
	~Plain() override { ++gone; }
};

long MakePlain(ClassID const & interfaceId, void ** out)
{
	Plain * const plain = new Plain;
	++made;
	long const result = plain->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete plain;
	}
	return result;
}

ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

void Register(Platform_ComCreator creator)
{
	Platform_ClearComClasses();
	if (creator != nullptr) {
		Platform_RegisterComClass(TeleportID, creator);
	}
	made = 0;
	gone = 0;
	events.clear();
}

Old * OldOf(FootClass & foot)
{
	Old * const old = new Old;
	old->RefCount = 1; // the object's reference
	foot.Locomotor = old;
	return old;
}

bool Same(CoordStruct const & a, CoordStruct const & b) { return a.X == b.X && a.Y == b.Y && a.Z == b.Z; }

// The middle of cell (6, 7).
CoordStruct const There{6 * 256 + 128, 7 * 256 + 128, 0};

void Test_Vehicle()
{
	Register(MakeTele);
	Vehicle tank(AbstractType::Unit);
	Old * const old = OldOf(tank);
	tank.FrozenStill = false;
	Check("vehicle: warped", tank.ChronoWarpTo(There));
	Check("vehicle: the old locomotor lets go and is stopped on no track, the cells let go, the destination set, cleared, set",
		Events({"mark 0", "track -1 1664 1920 0", "unmark 1664 1920 0", "dest 6 7", "dest null", "dest 6 7"}));
	Check("vehicle: frozen, immobilized, the destination kept", tank.FrozenStill && tank.IsImmobilized
		&& Same(tank.ChronoDestCoords, There) && tank.LastDestinationSet == &world->At(6, 7));
	Tele * const tele = static_cast<Tele *>(static_cast<TeleportLocomotionClass *>(tank.Locomotor));
	Check("vehicle: one teleport locomotor, the object's, linked to it", made == 1 && gone == 0
		&& tele->Owner == &tank && tele->LinkedTo == &tank && tele->RefCount == 1);
	Check("vehicle: the old locomotor underneath it, one reference (the piggy-back's)", tele->Piggybackee == old
		&& old->RefCount == 1);

	// Immobilized now: a second warp is refused before anything.
	events.clear();
	Check("vehicle: a second warp refused", !tank.ChronoWarpTo(There) && events.empty() && made == 1);
}

void Test_BridgeHead()
{
	Register(MakeTele);
	world->At(6, 7).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Vehicle tank(AbstractType::Unit);
	OldOf(tank);
	Check("bridge head: warped", tank.ChronoWarpTo(There));
	// Raised by the bridge height, 416, before the old locomotor is told.
	Check("bridge head: the raised coordinates throughout", Events({"mark 0", "track -1 1664 1920 416",
		"unmark 1664 1920 416", "dest 6 7", "dest null", "dest 6 7"}) && Same(tank.ChronoDestCoords, CoordStruct{1664, 1920, 416}));
	world->At(6, 7).Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
}

void Test_NotAUnit()
{
	// Neither unit nor infantry (an aircraft shares the body): the old
	// locomotor is not told, the object is not frozen; without a locomotor
	// the piggy-back is begun on nothing (E_POINTER, not looked at).
	Register(MakeTele);
	Vehicle plane(AbstractType::Aircraft);
	plane.FrozenStill = false;
	Check("aircraft: warped without a locomotor", plane.ChronoWarpTo(There));
	Check("aircraft: only the destinations", Events({"dest 6 7", "dest null", "dest 6 7"}) && !plane.FrozenStill
		&& plane.IsImmobilized && Same(plane.ChronoDestCoords, There));
	TeleportLocomotionClass * const tele = static_cast<TeleportLocomotionClass *>(plane.Locomotor);
	Check("aircraft: the teleport locomotor, nothing underneath", made == 1 && tele != nullptr && tele->Piggybackee == nullptr
		&& tele->RefCount == 1);
}

void Test_Refusals()
{
	Register(MakeTele);
	auto refused = [](char const * what, void (*set)(Vehicle &)) {
		Vehicle tank(AbstractType::Unit);
		Old * const old = OldOf(tank);
		set(tank);
		events.clear();
		bool const warped = tank.ChronoWarpTo(There);
		Check(what, !warped && events.empty() && made == 0 && tank.Locomotor == old && !Same(tank.ChronoDestCoords, There));
	};
	refused("refused: in the air", [](Vehicle & tank) {
		tank.IsOnMap = true;
		tank.Height = 2 * Unsorted::LevelHeight;
	});
	refused("refused: iron-curtained", [](Vehicle & tank) { tank.IronCurtainTimer.Start(10); });
	refused("refused: immobilized", [](Vehicle & tank) { tank.IsImmobilized = true; });
	refused("refused: being warped out", [](Vehicle & tank) { tank.BeingWarpedOut = true; });
	refused("refused: warping in", [](Vehicle & tank) { tank.WarpingOut = true; });
	// Just below the air: warped.
	Vehicle low(AbstractType::Unit);
	OldOf(low);
	low.IsOnMap = true;
	low.Height = 2 * Unsorted::LevelHeight - 1;
	Check("not refused: just below the air", low.ChronoWarpTo(There) && made == 1);
}

void Test_ComFailures()
{
	// FIX FootWarpNoTeleport: the executable raises a COM error for each
	// of these; the fix refuses with nothing changed, whatever was made
	// released.
	if constexpr (Fixes::Enabled) {
		Register(nullptr);
		Vehicle tank(AbstractType::Unit);
		Old * const old = OldOf(tank);
		tank.FrozenStill = false;
		Check("no class registered: refused, nothing changed", !tank.ChronoWarpTo(There) && events.empty()
			&& tank.Locomotor == old && old->RefCount == 1 && !tank.IsImmobilized && !tank.FrozenStill);

		Register(MakePlain);
		Check("no IPiggyback: refused, nothing changed, the locomotor made released", !tank.ChronoWarpTo(There)
			&& events.empty() && made == 1 && gone == 1 && tank.Locomotor == old && !tank.IsImmobilized);

		Register(MakeTele);
		Vehicle bare(AbstractType::Unit);
		Check("a unit without a locomotor: refused, the teleport locomotor released", !bare.ChronoWarpTo(There)
			&& events.empty() && made == 1 && gone == 1 && bare.Locomotor == nullptr && !bare.IsImmobilized);
	}
}

void Test_Infantry()
{
	Register(MakeTele);
	world->At(6, 7).Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	Soldier soldier;
	Old * const old = OldOf(soldier);
	soldier.Location = CoordStruct{300, 400, 5};
	soldier.FrozenStill = false;
	Check("infantry: warped", soldier.ChronoWarpTo(There));
	// The old locomotor lets go, the sub-cell let go and the destination
	// set at the coordinates as given, the locomotor sent there at once;
	// the destination set again (the same cell) after the bridge head
	// raised them; the teleport locomotor lets go of the cells at the
	// soldier's own position (its Head_To_Coord).
	Check("infantry: the order of the calls", Events({"mark 0", "unmark 1664 1920 0", "dest 6 7", "now 1664 1920 0",
		"dest 6 7", "unmark 300 400 5"}));
	Check("infantry: frozen, immobilized, the raised destination kept", soldier.FrozenStill && soldier.IsImmobilized
		&& Same(soldier.ChronoDestCoords, CoordStruct{1664, 1920, 416}));
	Tele * const tele = static_cast<Tele *>(static_cast<TeleportLocomotionClass *>(soldier.Locomotor));
	Check("infantry: the teleport locomotor, the old one underneath", made == 1 && tele->LinkedTo == &soldier
		&& tele->RefCount == 1 && tele->Piggybackee == old && old->RefCount == 1);
	world->At(6, 7).Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);

	// Refused for an immobilized soldier before anything.
	events.clear();
	Check("infantry: a second warp refused", !soldier.ChronoWarpTo(There) && events.empty());

	// The executable raises COM errors without a locomotor and without
	// the teleport class; FIX InfantryNullLocomotor refuses before
	// anything, FIX InfantryWarpNoTeleport leaves the first half done.
	if constexpr (Fixes::Enabled) {
		Soldier bare;
		events.clear();
		Check("infantry without a locomotor: refused, nothing changed (fix)", !bare.ChronoWarpTo(There)
			&& events.empty() && !bare.IsImmobilized);
		Register(nullptr);
		Soldier stranded;
		Old * const kept = OldOf(stranded);
		stranded.FrozenStill = false;
		Check("infantry, no class registered: false (fix)", !stranded.ChronoWarpTo(There));
		Check("infantry, no class registered: the first half done (fix)", Events({"mark 0", "unmark 1664 1920 0",
			"dest 6 7", "now 1664 1920 0"}) && stranded.FrozenStill && !stranded.IsImmobilized
			&& stranded.Locomotor == kept);
	}
}

} // namespace

int main()
{
	static World theWorld;
	world = &theWorld;
	Test_Vehicle();
	Test_BridgeHead();
	Test_NotAUnit();
	Test_Refusals();
	Test_ComFailures();
	Test_Infantry();
	Platform_ClearComClasses();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
