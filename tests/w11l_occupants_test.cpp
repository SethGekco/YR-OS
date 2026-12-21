// BuildingClass: the garrison leaving or dying, laser fences going up, the
// base-spacing area (wave 11b, lower range).
// VERIFIES 0x4585C0 (BuildingClass::KillOccupants)
// VERIFIES 0x457DE0 (BuildingClass::EjectOccupants (?))
// VERIFIES 0x452DC0 (BuildingClass::BuildLaserFence (?))
// VERIFIES 0x455F10 (BuildingClass::MarkBaseSpacing (?))
//
// Expected values by hand from the disassembly. The muzzle positions of
// KillOccupants are asked of TacticalClass::ApplyMatrix_Pixel (separately
// verified).
#include "w11y_common.h"
#include "w12a_typerules.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "object/pointerexpirednotification.h"
#include "runtime/fixes.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// Frees the animations made since it was built.
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	int Destroyed = DestroyedObjects.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				anim->Limbo(); // off the map and the display first
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
	}
};

// What the occupants and the killer were asked.
struct Log
{
	std::vector<CellStruct> Asked;     // slot 107, the first occupant
	std::vector<CellStruct> Free;      // the cells slot 107 answers 0 for
	bool AskedRightly = true;          // facing -1, level -1, no source, alt
	std::vector<TechnoClass *> Victims; // slot 56 of the killer
	int ScenarioInitAtUnlimbo = -1;
};
Log log;

class Soldier : public FakeInfantry
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		log.Asked.push_back(destination->MapCoords);
		if (static_cast<int>(facing) != -1 || level != -1 || source != nullptr || !alt) {
			log.AskedRightly = false;
		}
		for (CellStruct const & cell : log.Free) {
			if (cell.X == destination->MapCoords.X && cell.Y == destination->MapCoords.Y) {
				return 0;
			}
		}
		return 1;
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		log.ScenarioInitAtUnlimbo = Unsorted::ScenarioInit;
		return FakeInfantry::Unlimbo(coords, facing);
	}
	void Scatter(CoordStruct const & coords, bool ignoreMission, bool ignoreDestination) override
	{
		++Scatters;
		LastScatter = coords;
		LastScatterFlags = ignoreMission && ignoreDestination;
	}
	void RegisterDestruction(TechnoClass * victim) override { log.Victims.push_back(victim); }
	int Scatters = 0;
	CoordStruct LastScatter{0, 0, 0};
	bool LastScatterFlags = false;
};

// A 2 x 3 building on (6, 6) holding `count` soldiers of `owner`.
struct Garrison
{
	explicit Garrison(int count, HouseClass * owner)
	{
		Type.Shape = Foundation::_2x3;
		Type.ThreatPosed = 9;
		Building.Type = &Type;
		Building.Owner = owner;
		Building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
		Building.InLimbo = false;
		Building.Occupants.SetCapacity(10, nullptr);
		for (int i = 0; i < count; ++i) {
			Soldiers[i].Type = &SoldierType;
			Soldiers[i].Owner = owner;
			Building.Occupants.AddItem(&Soldiers[i]);
		}
	}
	BuildingTypeClass Type;
	InfantryTypeClass SoldierType;
	FakeBuilding Building;
	Soldier Soldiers[3];
};

bool SameCell(CellStruct a, int x, int y)
{
	return a.X == x && a.Y == y;
}

void Test_KillOccupants()
{
	HouseClass house;
	house.ArrayIndex = 0;
	// No killer: every occupant goes, last first, without a word.
	{
		Garrison garrison(3, &house);
		garrison.Building.FiringOccupantIndex = 2;
		garrison.Building.KillOccupants(nullptr);
		Check("kill, no killer: each one uninitialised", garrison.Soldiers[0].UnInits == 1
			&& garrison.Soldiers[1].UnInits == 1 && garrison.Soldiers[2].UnInits == 1);
		Check("kill, no killer: the firing index back to 0", garrison.Building.FiringOccupantIndex == 0);
		Check("kill, no killer: empty, the capacity kept", garrison.Building.Occupants.Count == 0
			&& garrison.Building.Occupants.Capacity == 10);
		CheckIs("kill, no killer: the threat is the type's again", garrison.Building.ThreatPosed, 9);
	}
	// A killer: each occupant's muzzle shows the killer's assault
	// animation and the killer is credited, last occupant first.
	{
		Cleanup cleanup;
		static AnimTypeClass assault;
		static WeaponTypeClass weapon;
		weapon.AssaultAnim = &assault;
		InfantryTypeClass killerType;
		killerType.Weapon[0].WeaponType = &weapon;
		Soldier killer;
		killer.Type = &killerType;
		Garrison garrison(2, &house);
		garrison.Type.MuzzleFlash[0] = Point2D{10, -4};
		garrison.Type.MuzzleFlash[1] = Point2D{-20, 6};
		log.Victims.clear();
		bool const active = Game::IsActive;
		Game::IsActive = true;
		int const before = AnimClass::Array.Count;
		garrison.Building.KillOccupants(&killer);
		Check("kill: each one uninitialised", garrison.Soldiers[0].UnInits == 1 && garrison.Soldiers[1].UnInits == 1);
		Check("kill: the killer credited, last first", log.Victims.size() == 2 && log.Victims[0] == &garrison.Soldiers[1]
			&& log.Victims[1] == &garrison.Soldiers[0]);
		CheckIs("kill: one animation each", AnimClass::Array.Count - before, 2);
		if (AnimClass::Array.Count - before == 2) {
			AnimClass * const second = AnimClass::Array.Items[before];
			AnimClass * const first = AnimClass::Array.Items[before + 1];
			Check("kill: the assault animation, 200 leptons forward", second->Type == &assault && first->Type == &assault
				&& second->ZAdjust == -200 && first->ZAdjust == -200);
			// Occupant 1 went first: its muzzle plus the building's render
			// position.
			Point2D pixel;
			TacticalClass::Instance->ApplyMatrix_Pixel(&pixel, &garrison.Type.MuzzleFlash[1]);
			CoordStruct render;
			garrison.Building.GetRenderCoords(&render);
			Check("kill: the muzzle of occupant 1", second->Location.X == pixel.X + render.X
				&& second->Location.Y == pixel.Y + render.Y);
		}
		Check("kill: empty", garrison.Building.Occupants.Count == 0 && garrison.Building.Occupants.Capacity == 10);
		weapon.AssaultAnim = nullptr;
		Game::IsActive = active;
	}
}

void Test_EjectOccupants()
{
	HouseClass house;
	house.ArrayIndex = 0;
	house.IsHumanPlayer = true;
	int const init = Unsorted::ScenarioInit;
	// Nobody inside: nothing asked.
	{
		Garrison garrison(0, &house);
		garrison.Building.FiringOccupantIndex = 1;
		log.Asked.clear();
		garrison.Building.EjectOccupants(false, false);
		Check("eject, empty: nothing asked", log.Asked.empty() && garrison.Building.FiringOccupantIndex == 0);
	}
	// The corner below the footprint (2 x 3 on (6, 6): (8, 9)) is free.
	{
		Garrison garrison(2, &house);
		garrison.Soldiers[0].ShouldGarrisonStructure = true;
		garrison.Soldiers[0].ShouldEnterOccupiable = true;
		log.Asked.clear();
		log.Free = {CellStruct{8, 9}};
		log.AskedRightly = true;
		garrison.Building.EjectOccupants(false, false);
		Check("eject: one cell asked, rightly", log.Asked.size() == 1 && SameCell(log.Asked[0], 8, 9) && log.AskedRightly);
		Check("eject: both out on its centre", garrison.Soldiers[0].Unlimbos == 1 && garrison.Soldiers[1].Unlimbos == 1
			&& garrison.Soldiers[0].LastUnlimboCoords.X == 8 * 256 + 128 && garrison.Soldiers[0].LastUnlimboCoords.Y == 9 * 256 + 128
			&& garrison.Soldiers[0].LastUnlimboFacing == DirType::North);
		CheckIs("eject: unlimboed during scenario setup", log.ScenarioInitAtUnlimbo, init + 1);
		CheckIs("eject: the setup count back", Unsorted::ScenarioInit, init);
		Check("eject: a human's soldier forgets garrisoning", !garrison.Soldiers[0].ShouldGarrisonStructure
			&& !garrison.Soldiers[0].ShouldEnterOccupiable);
		CoordStruct centre;
		garrison.Building.GetCoords(&centre);
		Check("eject: target cleared and scattered from the building's centre", garrison.Soldiers[0].TargetsSet == 1
			&& garrison.Soldiers[0].LastTargetSet == nullptr && garrison.Soldiers[0].Scatters == 1
			&& Same(garrison.Soldiers[0].LastScatter, centre) && garrison.Soldiers[0].LastScatterFlags);
		Check("eject: no hunting", garrison.Soldiers[0].QueuedMission == Mission::None);
		Check("eject: empty, capacity kept", garrison.Building.Occupants.Count == 0 && garrison.Building.Occupants.Capacity == 10);
	}
	// The search order: up the column right of the footprint, along the
	// row below it, along the row above it (its left corner never asked),
	// down the column left of it.
	{
		Garrison garrison(1, &house);
		log.Asked.clear();
		log.Free = {CellStruct{5, 7}};
		garrison.Building.EjectOccupants(true, false);
		int const expected[][2] = {{8, 9}, {8, 8}, {8, 7}, {8, 6}, {8, 5}, {7, 9}, {6, 9}, {5, 9},
			{6, 5}, {7, 5}, {8, 5}, {5, 6}, {5, 7}};
		bool same = log.Asked.size() == sizeof(expected) / sizeof(expected[0]);
		for (std::size_t i = 0; same && i < log.Asked.size(); ++i) {
			same = SameCell(log.Asked[i], expected[i][0], expected[i][1]);
		}
		Check("eject: the search order", same);
		Check("eject: out on (5, 7)", garrison.Soldiers[0].LastUnlimboCoords.X == 5 * 256 + 128
			&& garrison.Soldiers[0].LastUnlimboCoords.Y == 7 * 256 + 128);
		Check("eject, hunting: the hunt queued", garrison.Soldiers[0].QueuedMission == Mission::Hunt);
	}
	// Nowhere to go: killed, unless forced out onto the footprint's far
	// corner.
	{
		Garrison garrison(2, &house);
		log.Asked.clear();
		log.Free.clear();
		garrison.Building.EjectOccupants(false, false);
		CheckIs("eject, nowhere: every cell asked once more or less", static_cast<long long>(log.Asked.size()), 15);
		Check("eject, nowhere: killed", garrison.Soldiers[0].UnInits == 1 && garrison.Soldiers[1].UnInits == 1
			&& garrison.Soldiers[0].Unlimbos == 0);
		Check("eject, nowhere: empty", garrison.Building.Occupants.Count == 0);
	}
	// Library Delta 4 (Phobos 0.4): marked changed once they are out.
	{
		Garrison garrison(1, &house);
		log.Free.clear();
		log.Free.push_back(CellStruct{8, 9});
		int const before = garrison.Building.Marks;
		garrison.Building.EjectOccupants(false, false);
		Check("eject: no library, not marked", garrison.Building.Marks == before);
		Garrison again(1, &house);
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		int const marks = again.Building.Marks;
		again.Building.EjectOccupants(false, false);
		Check("delta4 eject: marked changed", again.Building.Marks == marks + 1
			&& again.Building.LastMark == MarkType::Change && again.Soldiers[0].Unlimbos == 1);
		Library::Clear();
		log.Free.clear();
	}
	// Library Delta 4 (Phobos 0.4): a standing building keeps them; one at
	// no health (being destroyed) still kills them.
	{
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Garrison garrison(2, &house);
		garrison.Building.Health = 100;
		log.Free.clear();
		garrison.Building.EjectOccupants(false, false);
		Check("delta4 eject, nowhere: kept inside", garrison.Soldiers[0].UnInits == 0 && garrison.Soldiers[1].UnInits == 0
			&& garrison.Soldiers[0].Unlimbos == 0 && garrison.Building.Occupants.Count == 2);
		garrison.Building.Health = 0;
		garrison.Building.EjectOccupants(false, false);
		Check("delta4 eject, nowhere, destroyed: killed", garrison.Soldiers[0].UnInits == 1
			&& garrison.Soldiers[1].UnInits == 1 && garrison.Building.Occupants.Count == 0);
		Library::Clear();
	}
	{
		Garrison garrison(2, &house);
		log.Free.clear();
		garrison.Soldiers[1].UnlimboResult = false;
		house.IsHumanPlayer = false;
		garrison.Soldiers[0].ShouldGarrisonStructure = true;
		garrison.Building.EjectOccupants(false, true);
		Check("eject, forced: out on (7, 8)", garrison.Soldiers[0].Unlimbos == 1
			&& garrison.Soldiers[0].LastUnlimboCoords.X == 7 * 256 + 128 && garrison.Soldiers[0].LastUnlimboCoords.Y == 8 * 256 + 128);
		Check("eject, forced: a computer's soldier keeps its orders", garrison.Soldiers[0].ShouldGarrisonStructure);
		Check("eject: one that cannot come out is uninitialised", garrison.Soldiers[1].UnInits == 1
			&& garrison.Soldiers[1].TargetsSet == 0 && garrison.Soldiers[0].UnInits == 0);
	}
	log.Free.clear();
}

// Laser fences.
HouseClass * const Ours = reinterpret_cast<HouseClass *>(0x1000); // only compared

struct Standing : FakeBuilding
{
	Standing(BuildingTypeClass * type, int x, int y, unsigned short facing = 0)
	{
		Type = type;
		Owner = Ours;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
		InLimbo = false;
		IsAlive = true;
		PrimaryFacing.SetCurrent(DirStruct{facing, 0});
		Cell = &world.At(x, y);
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}
	~Standing()
	{
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
		NextObject = nullptr;
		Retire(*this); // the destructor is real (tests/fakes.h)
	}
	CellClass * Cell;
};

struct Fence
{
	std::vector<CoordStruct> At;
	std::vector<DirType> Facings;
	std::vector<HouseClass *> Owners;
	int FailAt = -1;
	bool Place = false; // a section put down stands on its cell
	int Deleted = 0;
	int NoneAt = -1; // the CreateObject call answered null (only with the fixes)
};
Fence fence;

class Section : public FakeBuilding
{
public:
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		fence.At.push_back(coords);
		fence.Facings.push_back(facing);
		if (static_cast<int>(fence.At.size()) - 1 == fence.FailAt) {
			return false;
		}
		if (fence.Place) {
			Location = coords;
			InLimbo = false;
			IsAlive = true;
			PrimaryFacing.SetCurrent(DirStruct{static_cast<unsigned short>(static_cast<unsigned>(facing) << 8), 0});
			Cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
			NextObject = Cell->FirstObject;
			Cell->FirstObject = this;
		}
		return true;
	}
	~Section() override;
	CellClass * Cell = nullptr;
};

// The sections made and not deleted yet.
std::vector<Section *> made;

Section::~Section()
{
	++fence.Deleted;
	if (Cell != nullptr) {
		for (ObjectClass ** link = &Cell->FirstObject; *link != nullptr; link = &(*link)->NextObject) {
			if (*link == this) {
				*link = NextObject;
				break;
			}
		}
	}
	made.erase(std::remove(made.begin(), made.end(), this), made.end());
	Retire(*this); // the destructor is real (tests/fakes.h)
}

class SectionType : public BuildingTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		fence.Owners.push_back(owner);
		if (static_cast<int>(fence.Owners.size()) - 1 == fence.NoneAt) {
			return nullptr;
		}
		Section * const section = new Section;
		section->Type = this;
		section->Owner = owner;
		made.push_back(section);
		return section;
	}
};

void Forget_Sections()
{
	std::vector<Section *> const left = made;
	for (Section * section : left) {
		delete section;
	}
	fence = Fence{};
}

void Test_BuildLaserFence()
{
	static BuildingTypeClass postType;
	postType.LaserFencePost = true;
	postType.GuardRange = 4 * 256;
	static BuildingTypeClass plainType;
	static SectionType sectionType;
	sectionType.LaserFence = true;
	BuildingTypeClass * types[2] = {&plainType, &sectionType};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 2);
	int const init = Unsorted::ScenarioInit;
	Unsorted::ScenarioInit = 0;
	bool const active = Game::IsActive;
	Game::IsActive = true; // CellClass::GetBuilding answers nothing otherwise

	Standing a(&postType, 5, 5);
	Standing b(&postType, 8, 5);
	world.At(6, 5).OverlayTypeIndex = 0x7E;
	world.At(6, 5).OverlayData = 0x30;
	world.At(8, 5).OverlayTypeIndex = 0x7E;
	world.At(8, 5).OverlayData = 0x30;
	a.BuildLaserFence(2);
	Check("fence: two sections made for the owner", fence.Owners.size() == 2 && fence.Owners[0] == Ours);
	Check("fence: placed on the cells between, facing east", fence.At.size() == 2
		&& Same(fence.At[0], CoordStruct{6 * 256 + 128, 5 * 256 + 128, 0}) && Same(fence.At[1], CoordStruct{7 * 256 + 128, 5 * 256 + 128, 0})
		&& fence.Facings[0] == static_cast<DirType>(0x40) && fence.Facings[1] == static_cast<DirType>(0x40));
	Check("fence: the veins under it go", world.At(6, 5).OverlayTypeIndex == -1);
	Check("fence: not under the far post", world.At(8, 5).OverlayTypeIndex == 0x7E);
	Check("fence: nothing deleted", fence.Deleted == 0);
	Forget_Sections();
	world.At(8, 5).OverlayTypeIndex = -1;
	world.At(8, 5).OverlayData = 0;

	// North-south: from b toward a is west (6), which faces east as well;
	// north (0) and south (4) face north.
	b.BuildLaserFence(6);
	Check("fence, west: east facing", fence.Facings.size() == 2 && fence.Facings[0] == static_cast<DirType>(0x40)
		&& Same(fence.At[0], CoordStruct{7 * 256 + 128, 5 * 256 + 128, 0}));
	Forget_Sections();
	{
		Standing c(&postType, 5, 7);
		a.BuildLaserFence(4);
		Check("fence, south: one section facing north", fence.Facings.size() == 1 && fence.Facings[0] == DirType::North
			&& Same(fence.At[0], CoordStruct{5 * 256 + 128, 6 * 256 + 128, 0}));
		Forget_Sections();
	}

	// Nothing: during scenario setup, from a building that is no post, to a
	// post being sold, or with no fence type at all.
	Unsorted::ScenarioInit = 1;
	a.BuildLaserFence(2);
	Check("fence: not during setup", fence.Owners.empty());
	Unsorted::ScenarioInit = 0;
	postType.LaserFencePost = false;
	a.BuildLaserFence(2);
	postType.LaserFencePost = true;
	Check("fence: not from a building that is no post", fence.Owners.empty());
	b.CurrentMission = Mission::Selling;
	a.BuildLaserFence(2);
	Check("fence: not to a post being sold", fence.Owners.empty());
	b.CurrentMission = Mission::None;
	sectionType.LaserFence = false;
	a.BuildLaserFence(2);
	Check("fence: not without a fence type", fence.Owners.empty());
	sectionType.LaserFence = true;
	a.BuildLaserFence(6);
	Check("fence: nothing toward no post", fence.Owners.empty());

	// A section that cannot be placed is deleted and the fence comes down
	// again (RemoveLaserFence: the owner's sections along the way are
	// uninitialised).
	{
		int const destroyed = DestroyedObjects.Count;
		fence.FailAt = 1;
		fence.Place = true;
		a.BuildLaserFence(2);
		Check("fence, a failure: two tried, the second deleted", fence.At.size() == 2 && fence.Deleted == 1);
		CheckIs("fence, a failure: one section left", static_cast<long long>(made.size()), 1);
		Check("fence, a failure: the fence comes down", made.size() == 1 && made[0]->UnInits == 1);
		DestroyedObjects.Count = destroyed;
		Forget_Sections();
	}
	if constexpr (Fixes::Enabled) {
		// Fixed (LaserFenceSectionNotMade): a section CreateObject did not
		// make counts as one that could not be placed.
		int const destroyed = DestroyedObjects.Count;
		fence.NoneAt = 1;
		fence.Place = true;
		a.BuildLaserFence(2);
		Check("fence, none made (fixed): two asked for, one placed, nothing deleted", fence.Owners.size() == 2
			&& fence.At.size() == 1 && fence.Deleted == 0);
		Check("fence, none made (fixed): the fence comes down", made.size() == 1 && made[0]->UnInits == 1);
		DestroyedObjects.Count = destroyed;
		Forget_Sections();
	}
	Unsorted::ScenarioInit = init;
	Game::IsActive = active;
}

void Test_MarkBaseSpacing()
{
	HouseClass house;
	house.ArrayIndex = 3;
	BuildingTypeClass type;
	type.Shape = Foundation::_2x2;
	FakeBuilding building;
	building.Type = &type;
	building.Owner = &house;
	building.Location = CoordStruct{6 * 256 + 128, 6 * 256 + 128, 0};
	int const spacing = world.Rules.AIBaseSpacing;
	world.Rules.AIBaseSpacing = 1;
	DynamicVectorClass<CellStruct> & rim = house.Base.Cells_24;
	rim.AddItem(CellStruct{6, 6}); // inside: leaves
	rim.AddItem(CellStruct{5, 5}); // on the rim: stays, once
	building.MarkBaseSpacing(false);
	// The area is (5, 5) to (8, 8).
	bool area = true;
	for (int y = 3; y <= 10; ++y) {
		for (int x = 3; x <= 10; ++x) {
			bool const inside = x >= 5 && x <= 8 && y >= 5 && y <= 8;
			area = area && ((world.At(x, y).BaseSpacerOfHouses == (1u << 3)) == inside)
				&& (inside || world.At(x, y).BaseSpacerOfHouses == 0);
		}
	}
	Check("spacing: the house's bit on the area", area);
	Check("spacing: the base rectangle", house.Base.BaseAreaX == 5 && house.Base.BaseAreaY == 5
		&& house.Base.BaseAreaWidth == 4 && house.Base.BaseAreaHeight == 4);
	// The rim: the area's twelve border cells.
	bool rimRight = rim.Count == 12 && rim.FindItemIndex(CellStruct{6, 6}) == -1;
	for (int y = 5; y <= 8; ++y) {
		for (int x = 5; x <= 8; ++x) {
			bool const border = x == 5 || x == 8 || y == 5 || y == 8;
			rimRight = rimRight && ((rim.FindItemIndex(CellStruct{static_cast<short>(x), static_cast<short>(y)}) != -1) == border);
		}
	}
	Check("spacing: the rim list", rimRight);
	Check("spacing: (5, 5) kept first", rim.Count > 0 && SameCell(rim.Items[0], 5, 5));

	// A second building to the lower left: the rectangle grows; cells only,
	// the rim list is left alone.
	building.Location = CoordStruct{3 * 256 + 128, 8 * 256 + 128, 0};
	building.MarkBaseSpacing(true);
	Check("spacing: the rectangle grows left and down", house.Base.BaseAreaX == 2 && house.Base.BaseAreaY == 5
		&& house.Base.BaseAreaWidth == 7 && house.Base.BaseAreaHeight == 6);
	Check("spacing: its cells marked", world.At(2, 7).BaseSpacerOfHouses == (1u << 3) && world.At(5, 10).BaseSpacerOfHouses == (1u << 3));
	CheckIs("spacing: cells only, the rim untouched", rim.Count, 12);

	// The house index's low five bits pick the bit.
	house.ArrayIndex = 33;
	building.Location = CoordStruct{10 * 256 + 128, 10 * 256 + 128, 0};
	building.MarkBaseSpacing(true);
	Check("spacing: house 33 marks bit 1", (world.At(11, 11).BaseSpacerOfHouses & 2u) != 0);

	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world.At(x, y).BaseSpacerOfHouses = 0;
		}
	}
	rim.Clear();
	world.Rules.AIBaseSpacing = spacing;
}


// Library Delta 6 (Phobos 0.5) [WarheadType] PreventOccupantEscape=,
// PreventCrewEscape=: Begin_Dying kills a garrison's occupants (the
// attacker credited) and holds the building for Crew_Prevented.
void Test_PreventEscape()
{
	HouseClass house;
	house.ArrayIndex = 0;
	WarheadTypeClass & keep = *new WarheadTypeClass("W11LKEEP"); // kept
	WarheadTypeClass & loud = *new WarheadTypeClass("W11LLOUD"); // kept
	WarheadTypeClass & crew = *new WarheadTypeClass("W11LCREW"); // kept
	CCINIClass ini;
	ini.WriteString("W11LKEEP", "PreventOccupantEscape", "yes");
	ini.WriteString("W11LLOUD", "PreventOccupantEscape", "no");
	ini.WriteString("W11LCREW", "PreventCrewEscape", "yes");
	auto read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		for (WarheadTypeClass * warhead : {&keep, &loud, &crew}) {
			Library::Read_Warhead_Type(warhead, &ini);
		}
	};
	using namespace Library::Delta6;
	Soldier killer;
	killer.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno);
	read(Library::Id::Delta5);
	{
		Garrison garrison(2, &house);
		Check("delta5: no kind kept in", !Escape_Prevented(&keep, EscapeOccupant));
		Begin_Dying(&garrison.Building, &keep, &killer);
		Check("delta5: the occupants stay to come out", garrison.Building.Occupants.Count == 2
			&& garrison.Soldiers[0].UnInits == 0);
		End_Dying(&garrison.Building);
	}
	read(Library::Id::Delta6);
	Check("delta6: the kinds as given", Escape_Prevented(&keep, EscapeOccupant) && !Escape_Prevented(&keep, EscapeCrew)
		&& !Escape_Prevented(&loud, EscapeOccupant) && Escape_Prevented(&crew, EscapeCrew)
		&& !Escape_Prevented(&crew, EscapePassenger) && !Escape_Prevented(nullptr, EscapeCrew));
	{
		Garrison garrison(2, &house);
		Begin_Dying(&garrison.Building, &loud, &killer);
		Check("=no: the occupants stay", garrison.Building.Occupants.Count == 2);
		End_Dying(&garrison.Building);
		log.Victims.clear();
		Begin_Dying(&garrison.Building, &keep, &killer);
		Check("=yes: each one uninitialised, the list empty", garrison.Soldiers[0].UnInits == 1
			&& garrison.Soldiers[1].UnInits == 1 && garrison.Building.Occupants.Count == 0);
		Check("=yes: each one's destruction by the attacker", log.Victims.size() == 2 && log.Victims[0] == &killer
			&& log.Victims[1] == &killer);
		Check("occupants only: no crew held", !Crew_Prevented(&garrison.Building));
		End_Dying(&garrison.Building);
		Begin_Dying(&garrison.Building, &crew, nullptr);
		Check("PreventCrewEscape: the building held", Crew_Prevented(&garrison.Building));
		End_Dying(&garrison.Building);
		Check("after: let go", !Crew_Prevented(&garrison.Building));
	}
	log.Victims.clear();
	Library::Clear();
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World theWorld;
	worldPointer = &theWorld;
	static OverlayTypeClass overlays[0x80];
	static OverlayTypeClass * overlayItems[0x80];
	for (int i = 0; i < 0x80; ++i) {
		overlays[i].ArrayIndex = i;
		overlays[i].Land = LandType::Clear;
		overlays[i].NoUseTileLandType = true;
		overlayItems[i] = &overlays[i];
	}
	overlays[0x7E].IsVeins = true;
	LentArray<OverlayTypeClass *> lentOverlays(OverlayTypeClass::Array, overlayItems, 0x80);

	Test_KillOccupants();
	Test_PreventEscape();
	Test_EjectOccupants();
	Test_BuildLaserFence();
	Test_MarkBaseSpacing();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}


