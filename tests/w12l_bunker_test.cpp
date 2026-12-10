// VERIFIES 0x4595C0
// VERIFIES 0x458E50
// VERIFIES 0x43E7B0
// Expected values by hand from the pseudocode and the disassembly: a tank
// bunker throwing its vehicle out (EmptyBunker 0x4595C0), the steps of a
// bunker taking one in (UpdateBunker 0x458E50) and the extra information a
// selected building draws (DrawInfoTipAndSpiedSelection 0x43E7B0, its
// TechnoClass slot 278 a forwarding seam whose handler records the call).
// The facings of state 1 come from a small Python model of the chopped
// arithmetic (/tmp/w12l_tools/facing.py): atan2 gives the float half pi
// (0x7E897C) for a unit straight north or south of the bunker, so south
// gives 32767 (0xFFFE once 0x7FFF is added) and north 0 (0x7FFF). The
// animations are real (BuildingClass::PlayAnim); the lids are what a slot
// holds afterwards. The vehicles are real units whose scatter (slot 93)
// and destination (slot 288) are recorders, their locomotor a motor that
// records the forced track; on the bare 16 x 16 ground a free cell is its
// own nearest free place (NearByLocation).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

AnimTypeClass * typeItems[2];

AnimTypeClass & Named(int index, char const * id)
{
	static AnimTypeClass types[2];
	AnimTypeClass & type = types[index];
	std::strcpy(type.ID, id);
	type.End = 10;
	type.LoopEnd = 8;
	type.LoopCount = 2;
	type.Rate = 3;
	typeItems[index] = &type;
	return type;
}

// ALPHA and BETA lent to AnimTypeClass's array.
struct Types
{
	Types()
		: Alpha(Named(0, "ALPHA")), Beta(Named(1, "BETA")), OldItems(AnimTypeClass::ArrayItems),
		  OldCount(AnimTypeClass::ArrayCount)
	{
		AnimTypeClass::ArrayItems = typeItems;
		AnimTypeClass::ArrayCount = 2;
	}
	~Types()
	{
		AnimTypeClass::ArrayItems = OldItems;
		AnimTypeClass::ArrayCount = OldCount;
	}
	AnimTypeClass & Alpha;
	AnimTypeClass & Beta;
	AnimTypeClass ** OldItems;
	int OldCount;
};

// A bunker whose radio send (slot 157) is a recorder.
class Bunker : public FakeBuilding
{
public:
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(static_cast<int>(command));
		return RadioCommand::AnswerPositive;
	}
	std::vector<int> Sent;
	// Slot 278: records what it was asked (TechnoClass's body, 0x70AA60,
	// is tested in w13a_extrainfo_test).
	void DrawExtraInfo(Point2D const * location, Point2D const * original, RectangleStruct const * bounds) const override
	{
		++ExtraInfoCalls;
		ExtraInfoSelf = this;
		ExtraInfoLocation = *location;
		ExtraInfoOriginal = original;
		ExtraInfoBounds = bounds;
	}
	mutable int ExtraInfoCalls = 0;
	mutable TechnoClass const * ExtraInfoSelf = nullptr;
	mutable Point2D ExtraInfoLocation{};
	mutable Point2D const * ExtraInfoOriginal = nullptr;
	mutable RectangleStruct const * ExtraInfoBounds = nullptr;
};

// A vehicle whose scatter (slot 93) and destination (slot 288) are
// recorded.
struct Car : Vehicle
{
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		ScatteredFrom = coords;
		ScatterFlags = (ignoreMission ? 1 : 0) | (ignoreDestination ? 2 : 0);
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		++DestinationsGiven;
		Given = destination;
		GivenFlag = unknown;
	}
	int Scatters = 0;
	CoordStruct ScatteredFrom{};
	int ScatterFlags = -1;
	int DestinationsGiven = 0;
	AbstractClass * Given = nullptr;
	bool GivenFlag = false;
};

// A motor that records the forced track (slot 28) and the switch-on
// (slot 22).
struct TrackMotor : Motor
{
	void OPENYR_SYSTEM_CALL Force_Track(int track, CoordStruct coord) override
	{
		++Tracks;
		LastTrack = track;
		LastCoord = coord;
	}
	bool OPENYR_SYSTEM_CALL Power_On() override
	{
		++PowerOns;
		return Motor::Power_On();
	}
	int Tracks = 0;
	int LastTrack = 0;
	CoordStruct LastCoord{};
	int PowerOns = 0;
};

struct Things
{
	BuildingTypeClass Type;
	UnitTypeClass CarType;
	Car Unit;
	Car Other;
	TrackMotor Loco;
	CellStruct Foundation[3] = {{0, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	TechnoClass * Links[2] = {nullptr, nullptr};
};

void Name(BuildingTypeClass & type, BuildingAnimSlot slot, char const * anim, char const * damaged)
{
	BuildingTypeClass::BuildingAnimData & data = type.BuildingAnim[static_cast<int>(slot)];
	std::strcpy(data.Anim, anim);
	std::strcpy(data.Damaged, damaged);
}

AnimClass *& Slot(BuildingClass & building, BuildingAnimSlot slot)
{
	return building.Anims[static_cast<int>(slot)];
}

// The bunker at (5, 5), healthy; the unit at `where`, unlinked, idle, its
// motor at rest and linked to it; nothing in the cells.
void Ready(Things & t, Bunker & bunker, CoordStruct const & where)
{
	world->Reset();
	world->Rules.ConditionYellow = 0.5;
	world->Rules.BunkerWallsUpSound = -1;
	world->Rules.BunkerWallsDownSound = -1;
	t.Type.Strength = 100;
	t.Type.FoundationData = t.Foundation;
	Name(t.Type, BuildingAnimSlot::Special, "ALPHA", "BETA");
	Name(t.Type, BuildingAnimSlot::SpecialTwo, "BETA", "");
	Name(t.Type, BuildingAnimSlot::SpecialThree, "BETA", "");
	Name(t.Type, BuildingAnimSlot::SpecialFour, "", "");
	bunker.Type = &t.Type;
	Place(bunker, Centre(5, 5));
	bunker.HasPower = true;
	bunker.StuffEnabled = true;
	bunker.TankBunkerState = 0;
	bunker.QueuedMission = Mission::None;
	bunker.BunkerLinkedItem = nullptr;
	// Radio links lent when the constructor gave none.
	if (bunker.RadioLinks.Items == nullptr) {
		t.Links[0] = t.Links[1] = nullptr;
		bunker.RadioLinks.Items = t.Links;
		bunker.RadioLinks.Capacity = 2;
	}
	t.CarType.SpeedType = 2;
	t.CarType.Strength = 100;
	for (Car * car : {&t.Unit, &t.Other}) {
		car->Type = &t.CarType;
		car->Locomotor = nullptr;
		car->BunkerLinkedItem = nullptr;
		car->Destination = nullptr;
		car->QueuedMission = Mission::None;
		car->CurrentMission = Mission::Sleep;
		car->Scatters = 0;
		car->DestinationsGiven = 0;
		car->Given = nullptr;
		car->Group = 3;
		car->SpeedPercentage = 0.25;
		car->PrimaryFacing = FacingClass(4);
		car->NextObject = nullptr;
	}
	t.Unit.Locomotor = &t.Loco;
	t.Loco.Moving = false;
	t.Loco.Tracks = 0;
	t.Loco.PowerOns = 0;
	t.Loco.Link_To_Object(&t.Unit);
	Place(t.Unit, where);
	Place(t.Other, Centre(6, 5));
}

void Finish(Things & t, Bunker & bunker, int anims, int destroyed)
{
	if (bunker.RadioLinks.Items == t.Links) {
		bunker.RadioLinks.Items = nullptr;
		bunker.RadioLinks.Capacity = 0;
	}
	for (AnimClass *& anim : bunker.Anims) {
		anim = nullptr;
	}
	DropAnims(anims, destroyed);
	Retire(bunker);
}

void TestEmptyBunker(Things & t)
{
	Types types;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	// Nobody inside: the walls go, the lids open anyway, state 0, guard.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(4, 6));
		bunker.BuildingClass::PlayAnim("ALPHA", BuildingAnimSlot::Special, false, false, 0);
		AnimClass * const wall = Slot(bunker, BuildingAnimSlot::Special);
		bunker.TankBunkerState = 4;
		bunker.BuildingClass::EmptyBunker();
		// (The wall's memory may serve the lid made next, so the object
		// listeners cannot tell it went.)
		Check("empty: the wall gone", wall != nullptr && Slot(bunker, BuildingAnimSlot::Special) == nullptr);
		AnimClass * const lid = Slot(bunker, BuildingAnimSlot::SpecialThree);
		Check("empty: the lid opens with nobody inside", lid != nullptr && lid->Type == &types.Beta);
		Check("empty: no fourth lid", Slot(bunker, BuildingAnimSlot::SpecialFour) == nullptr);
		Check("empty: state 0, guard, no message", bunker.TankBunkerState == 0
			&& bunker.QueuedMission == Mission::Guard && bunker.Sent.empty());
		Finish(t, bunker, anims, destroyed);
	}

	// Something not a unit inside: the lids, nothing more.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(4, 6));
		FakeTechno soldier(AbstractType::Infantry);
		bunker.BunkerLinkedItem = &soldier;
		bunker.TankBunkerState = 6;
		bunker.BuildingClass::EmptyBunker();
		Check("empty, infantry: the lid opens", Slot(bunker, BuildingAnimSlot::SpecialThree) != nullptr);
		Check("empty, infantry: still linked, state kept", bunker.BunkerLinkedItem == &soldier
			&& bunker.TankBunkerState == 6 && bunker.QueuedMission == Mission::None && bunker.Sent.empty());
		Finish(t, bunker, anims, destroyed);
	}

	// A unit inside: pushed out south-west and sent to the cell south-west
	// of the bunker's, (4, 6); the bunker forgets it and guards.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		bunker.BunkerLinkedItem = &t.Unit;
		t.Unit.BunkerLinkedItem = &bunker;
		bunker.TankBunkerState = 6;
		bunker.BuildingClass::EmptyBunker();
		Check("empty, unit: unlinked both ways", bunker.BunkerLinkedItem == nullptr && t.Unit.BunkerLinkedItem == nullptr);
		Check("empty, unit: switched on and tracked south-west", t.Loco.PowerOns == 1 && t.Loco.Tracks == 1
			&& t.Loco.LastTrack == 0x47 && t.Loco.LastCoord.X == 5 * 256 && t.Loco.LastCoord.Y == 6 * 256
			&& t.Loco.LastCoord.Z == 0);
		Check("empty, unit: full speed", t.Unit.SpeedPercentage == 1.0);
		Check("empty, unit: off to (4, 6)", t.Unit.DestinationsGiven == 1 && t.Unit.Given == &world->At(4, 6)
			&& t.Unit.GivenFlag && t.Unit.QueuedMission == Mission::Move);
		Check("empty, unit: state 0, guard, NotifyUnlink", bunker.TankBunkerState == 0
			&& bunker.QueuedMission == Mission::Guard && bunker.Sent.size() == 1
			&& bunker.Sent[0] == static_cast<int>(RadioCommand::NotifyUnlink));
		Finish(t, bunker, anims, destroyed);
	}

	// Without a locomotor the executable raises a COM error (E_POINTER);
	// under FIX EmptyBunkerNoLocomotor the unit is not pushed but still
	// sent off.
	if constexpr (Fixes::Enabled) {
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		t.Unit.Locomotor = nullptr;
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.BuildingClass::EmptyBunker();
		Check("empty, no locomotor: no track, still sent", t.Loco.Tracks == 0 && t.Unit.DestinationsGiven == 1
			&& t.Unit.QueuedMission == Mission::Move && bunker.BunkerLinkedItem == nullptr);
		Finish(t, bunker, anims, destroyed);
	}
}

void TestUpdateBunker(Things & t)
{
	Types types;
	int const anims = AnimClass::Array.Count;
	int const destroyed = DestroyedObjects.Count;

	// No link at all: back to 0, guard.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		bunker.TankBunkerState = 3;
		bunker.BuildingClass::UpdateBunker();
		Check("update: no link: state 0, guard", bunker.TankBunkerState == 0 && bunker.QueuedMission == Mission::Guard);
		Finish(t, bunker, anims, destroyed);
	}

	// A link that is no unit: the same.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		FakeTechno soldier(AbstractType::Infantry);
		bunker.BunkerLinkedItem = &soldier;
		bunker.TankBunkerState = 2;
		bunker.BuildingClass::UpdateBunker();
		Check("update: infantry: state 0, guard", bunker.TankBunkerState == 0 && bunker.QueuedMission == Mission::Guard);
		Finish(t, bunker, anims, destroyed);
	}

	// State 0, the unit on the bunker's cell at rest: the other vehicle on
	// the foundation scatters from the bunker; state 1.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		bunker.BunkerLinkedItem = &t.Unit;
		world->At(5, 5).FirstObject = &bunker;
		world->At(6, 5).FirstObject = &t.Other;
		Game::IsActive = true; // CellClass::GetBuilding answers only then
		t.Loco.Moving = true;
		bunker.BuildingClass::UpdateBunker();
		Check("update 0: still moving: nothing", bunker.TankBunkerState == 0 && t.Other.Scatters == 0);
		t.Loco.Moving = false;
		bunker.BuildingClass::UpdateBunker();
		Check("update 0: the other one scatters from the bunker", t.Other.Scatters == 1
			&& t.Other.ScatteredFrom.X == 5 * 256 + 128 && t.Other.ScatteredFrom.Y == 5 * 256 + 128
			&& t.Other.ScatterFlags == 1);
		Check("update 0: the unit and the bunker do not", t.Unit.Scatters == 0 && bunker.TankBunkerState == 1);
		Game::IsActive = false;
		Finish(t, bunker, anims, destroyed);
	}

	// State 0, the unit elsewhere: nothing.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		bunker.BunkerLinkedItem = &t.Unit;
		world->At(5, 5).FirstObject = &bunker;
		world->At(6, 5).FirstObject = &t.Other;
		Game::IsActive = true;
		bunker.BuildingClass::UpdateBunker();
		Game::IsActive = false;
		Check("update 0: the unit not on the bunker: nothing", bunker.TankBunkerState == 0 && t.Other.Scatters == 0);
		Finish(t, bunker, anims, destroyed);
	}

	// State 1: waits while another vehicle is on the foundation; then the
	// unit (the first radio link here) turns to face the bunker.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		bunker.RadioLinks.Items[0] = &t.Unit;
		bunker.TankBunkerState = 1;
		world->At(6, 5).FirstObject = &t.Other;
		bunker.BuildingClass::UpdateBunker();
		Check("update 1: occupied: waits", bunker.TankBunkerState == 1 && Desired(t.Unit.PrimaryFacing) == 0);
		t.Other.Destination = &world->At(9, 9);
		bunker.BuildingClass::UpdateBunker();
		Check("update 1: occupied by a moving one: waits too", bunker.TankBunkerState == 1
			&& Desired(t.Unit.PrimaryFacing) == 0);
		world->At(6, 5).FirstObject = nullptr;
		bunker.BuildingClass::UpdateBunker();
		Check("update 1: south of the bunker: faces 0xFFFE", bunker.TankBunkerState == 2
			&& Desired(t.Unit.PrimaryFacing) == 0xFFFE);
		bunker.RadioLinks.Items[0] = nullptr;
		Finish(t, bunker, anims, destroyed);
	}
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 3));
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.TankBunkerState = 1;
		bunker.BuildingClass::UpdateBunker();
		Check("update 1: north of the bunker: faces 0x7FFF", bunker.TankBunkerState == 2
			&& Desired(t.Unit.PrimaryFacing) == 0x7FFF);
		Finish(t, bunker, anims, destroyed);
	}

	// State 2: once turned, the track of the facing's eighth, to the centre.
	struct Case
	{
		unsigned short Facing;
		int Track;
	};
	for (Case const c : {Case{0x2000, 0x43}, Case{0x6000, 0x44}, Case{0xE000, 0x46}, Case{0x0000, 0x45},
			 Case{0xA000, 0x45}, Case{0x1F80, 0x43}}) {
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.TankBunkerState = 2;
		t.Unit.PrimaryFacing.SetCurrent(Dir(c.Facing));
		bunker.BuildingClass::UpdateBunker();
		char what[64];
		std::snprintf(what, sizeof what, "update 2: facing 0x%04X: track 0x%X", c.Facing, c.Track);
		Check(what, t.Loco.Tracks == 1 && t.Loco.LastTrack == c.Track && t.Loco.LastCoord.X == 5 * 256 + 128
			&& t.Loco.LastCoord.Y == 5 * 256 + 128 && t.Unit.SpeedPercentage == 1.0 && bunker.TankBunkerState == 3);
		Finish(t, bunker, anims, destroyed);
	}
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 7));
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.TankBunkerState = 2;
		t.Unit.PrimaryFacing.SetCurrent(Dir(0));
		t.Unit.PrimaryFacing.SetDesired(Dir(0x4000));
		bunker.BuildingClass::UpdateBunker();
		Check("update 2: still turning: nothing", t.Loco.Tracks == 0 && bunker.TankBunkerState == 2);
		Finish(t, bunker, anims, destroyed);
	}

	// State 3: at rest on the bunker, the unit turns south.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.TankBunkerState = 3;
		world->At(5, 5).FirstObject = &bunker;
		Game::IsActive = true;
		bunker.BuildingClass::UpdateBunker();
		Check("update 3: turns south", bunker.TankBunkerState == 4 && Desired(t.Unit.PrimaryFacing) == 0x8000);
		Game::IsActive = false;
		Finish(t, bunker, anims, destroyed);
	}

	// State 4: once turned, the lids close (Damaged names at
	// ConditionYellow); state 5.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		bunker.Health = 50;
		bunker.BunkerLinkedItem = &t.Unit;
		bunker.TankBunkerState = 4;
		bunker.BuildingClass::UpdateBunker();
		AnimClass * const lid = Slot(bunker, BuildingAnimSlot::Special);
		AnimClass * const lidTwo = Slot(bunker, BuildingAnimSlot::SpecialTwo);
		Check("update 4: the damaged lid, no second one", lid != nullptr && lid->Type == &types.Beta && lidTwo == nullptr
			&& bunker.TankBunkerState == 5);
		Finish(t, bunker, anims, destroyed);
	}

	// State 5: linked both ways, out of its group, guarding; state 6, after
	// which nothing happens.
	{
		Bunker bunker;
		Ready(t, bunker, Centre(5, 5));
		bunker.RadioLinks.Items[0] = &t.Unit;
		bunker.TankBunkerState = 5;
		bunker.BuildingClass::UpdateBunker();
		Check("update 5: linked both ways", bunker.BunkerLinkedItem == &t.Unit && t.Unit.BunkerLinkedItem == &bunker);
		// Guard queued with start: it became the current mission at once.
		Check("update 5: out of its group, guarding, state 6", t.Unit.Group == -1
			&& t.Unit.CurrentMission == Mission::Guard && bunker.TankBunkerState == 6);
		t.Unit.QueuedMission = Mission::None;
		bunker.BuildingClass::UpdateBunker();
		Check("update 6: nothing", bunker.TankBunkerState == 6 && t.Unit.QueuedMission == Mission::None);
		bunker.RadioLinks.Items[0] = nullptr;
		Finish(t, bunker, anims, destroyed);
	}
}

// The building's slot 278 recorder, from no call on.
struct ExtraInfo
{
	explicit ExtraInfo(Bunker & building)
		: Calls((building.ExtraInfoCalls = 0, building.ExtraInfoCalls))
		, Self(building.ExtraInfoSelf)
		, Location(building.ExtraInfoLocation)
		, Original(building.ExtraInfoOriginal)
		, Bounds(building.ExtraInfoBounds)
	{
	}
	int & Calls;
	TechnoClass const *& Self;
	Point2D & Location;
	Point2D const *& Original;
	RectangleStruct const *& Bounds;
};

void TestInfoTip(Things & t)
{
	HouseTypeClass * const ownerType = new HouseTypeClass();
	HouseTypeClass * const playerType = new HouseTypeClass();
	ownerType->ArrayIndex = 2;
	playerType->ArrayIndex = 33; // the bit of 33 & 31 = 1
	HouseClass * const owner = new HouseClass();
	HouseClass * const player = new HouseClass();
	owner->ArrayIndex = 3;
	player->ArrayIndex = 4;
	owner->Type = ownerType;
	player->Type = playerType;
	owner->IsHumanPlayer = false;
	owner->IsInPlayerControl = false;
	HouseClass::CurrentPlayer = player;
	Point2D const where{100, 50};
	RectangleStruct const bounds{0, 0, 640, 400};

	Bunker building;
	Ready(t, building, Centre(5, 5));
	building.Owner = owner;
	building.Factory = nullptr;

	// Not selected: nothing.
	{
		ExtraInfo info(building);
		building.IsSelected = false;
		building.DisplayProductionTo = 0xFFFFFFFFu;
		building.BuildingClass::DrawInfoTipAndSpiedSelection(&where, &bounds);
		Check("tip: not selected: nothing", info.Calls == 0);
	}
	// Selected, neither allied nor spied: nothing.
	{
		ExtraInfo info(building);
		building.IsSelected = true;
		building.DisplayProductionTo = 0x1u;
		building.BuildingClass::DrawInfoTipAndSpiedSelection(&where, &bounds);
		Check("tip: a stranger's, not spied: nothing", info.Calls == 0);
	}
	// Selected and spied by the player (bit 33 & 31): the extra information
	// ten pixels left and down; no factory, no picture.
	{
		ExtraInfo info(building);
		building.DisplayProductionTo = 0x2u;
		building.BuildingClass::DrawInfoTipAndSpiedSelection(&where, &bounds);
		Check("tip: spied: the extra information", info.Calls == 1 && info.Self == &building && info.Location.X == 90
			&& info.Location.Y == 60 && info.Original == &where && info.Bounds == &bounds);
	}
	// The player's own: the extra information though not spied.
	{
		ExtraInfo info(building);
		building.Owner = player;
		building.DisplayProductionTo = 0;
		building.BuildingClass::DrawInfoTipAndSpiedSelection(&where, &bounds);
		Check("tip: allied: the extra information", info.Calls == 1 && info.Location.X == 90);
	}
	HouseClass::CurrentPlayer = nullptr;
	building.IsSelected = false;
	Finish(t, building, AnimClass::Array.Count, DestroyedObjects.Count);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	Things * const things = new Things;
	TestEmptyBunker(*things);
	TestUpdateBunker(*things);
	TestInfoTip(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
