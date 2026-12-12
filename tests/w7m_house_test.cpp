// VERIFIES 0x509400 (HouseClass::AdjustThreats)
// VERIFIES 0x50D440 (HouseClass::RespawnStartingForces)
// VERIFIES 0x4F69D0 (HouseClass::Available_Storage)
// VERIFIES 0x510A30 (HouseClass::AddRef, the entry of the interface at +0x04)
// VERIFIES 0x510A60 (HouseClass::AddRef, the entry of the interface at +0x24)
// VERIFIES 0x510A90 (HouseClass::AddRef, the entry of the interface at +0x28)
// VERIFIES 0x510AE0 (HouseClass::AddRef, the entry of the interface at +0x2C)
// VERIFIES 0x510A40 (HouseClass::Release, the entry of the interface at +0x04)
// VERIFIES 0x510A70 (HouseClass::Release, the entry of the interface at +0x24)
// VERIFIES 0x510AA0 (HouseClass::Release, the entry of the interface at +0x28)
// VERIFIES 0x510AF0 (HouseClass::Release, the entry of the interface at +0x2C)
// VERIFIES 0x5125A0 (HouseTypeClass::QueryInterface)
// VERIFIES 0x5139F0 (HouseTypeClass::AddRef, the entry of the interface at +0x04)
// VERIFIES 0x513A00 (HouseTypeClass::Release, the entry of the interface at +0x04)
// Expected values worked out by hand from the pseudocode: the threat index
// of a cell is x / 4 + 0x83 + (y / 4) * 0x82, a threat counts whole at
// that index, halved beside it and quartered at the corners; a cell's
// coordinates are its centre (x * 256 + 128).
#include "fakes.h"
#include "w12a_typerules.h"

#include "cell/cellclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// in the tree takes a techno out again: each test drops its own.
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

// A map of null cells; Put installs one.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(16)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

// A foot whose threat is the test's.
class ThreatFoot : public FakeFoot
{
public:
	ThreatFoot(AbstractType kind, HouseClass * owner, short x, short y, int threat) : FakeFoot(kind), Threat(threat)
	{
		Owner = owner;
		InLimbo = false;
		IsAlive = true;
		LastMapCoords = CellStruct{x, y};
	}
	int GetThreatValue() const override { return Threat; }
	int Threat;
};

// The same for a techno that is no foot (a building).
class ThreatPost : public FakeTechno
{
public:
	ThreatPost(HouseClass * owner, short x, short y, int threat) : FakeTechno(AbstractType::Building), Threat(threat)
	{
		Owner = owner;
		InLimbo = false;
		IsAlive = true;
		Location = CoordStruct{x * 256 + 128, y * 256 + 128, 0};
	}
	int GetThreatValue() const override { return Threat; }
	int Threat;
};

unsigned Sum(HouseClass const & house)
{
	unsigned total = 0;
	for (auto const & row : house.ThreatPosedEstimates) {
		for (unsigned value : row) {
			total += value;
		}
	}
	return total;
}

void TestAdjustThreats()
{
	TechnoArrayGuard guard;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0; // a campaign game
	auto house = std::make_unique<HouseClass>();
	auto ally = std::make_unique<HouseClass>();
	auto enemy = std::make_unique<HouseClass>();
	house->ArrayIndex = 0;
	ally->ArrayIndex = 1;
	enemy->ArrayIndex = 2;
	house->Allies = 1u << 1;
	unsigned * const flat = &house->ThreatPosedEstimates[0][0];
	flat[5] = 77; // left over: cleared

	{
		TechnoArrayGuard inner;
		house->AdjustThreats();
		Check("AdjustThreats: no technos, the array is cleared", Sum(*house) == 0);
	}

	// Cell (8, 12): 2 + 131 + 3 * 130 = 523. Cell (40, 20): 10 + 131 + 5 * 130 = 791.
	ThreatFoot allied(AbstractType::Unit, ally.get(), 8, 12, 8);
	ThreatFoot own(AbstractType::Infantry, house.get(), 8, 12, 100);
	ThreatFoot nowhere(AbstractType::Aircraft, enemy.get(), 0, 0, 100);
	ThreatFoot limbo(AbstractType::Unit, enemy.get(), 8, 12, 100);
	limbo.InLimbo = true;
	ThreatFoot dead(AbstractType::Unit, enemy.get(), 8, 12, 100);
	dead.IsAlive = false;
	ThreatFoot harmless(AbstractType::Unit, enemy.get(), 8, 12, 0);
	ThreatFoot negative(AbstractType::Unit, enemy.get(), 8, 12, -4);
	ThreatPost post(house.get(), 40, 20, 4);

	flat[5] = 77;
	house->AdjustThreats();
	// A computer house counts its allies' units: 8 + 4 * 4 + 4 * 2 = 32 for
	// the unit, 4 + 4 * 2 + 4 * 1 = 16 for its own building.
	Check("AdjustThreats: a unit of another house", flat[523] == 8 && flat[522] == 4 && flat[524] == 4 && flat[393] == 4 && flat[653] == 4
		&& flat[392] == 2 && flat[394] == 2 && flat[652] == 2 && flat[654] == 2);
	Check("AdjustThreats: its own building counts", flat[791] == 4 && flat[790] == 2 && flat[792] == 2 && flat[661] == 2 && flat[921] == 2
		&& flat[660] == 1 && flat[662] == 1 && flat[920] == 1 && flat[922] == 1);
	Check("AdjustThreats: nothing else (own foot, no cell yet, limbo, dead, no threat)", Sum(*house) == 48 && flat[5] == 0);

	// A house a human controls leaves its allies' units out, not its
	// enemies'. Cell (20, 4): 5 + 131 + 1 * 130 = 266.
	house->IsHumanPlayer = true;
	ThreatFoot foe(AbstractType::Infantry, enemy.get(), 20, 4, 2);
	house->AdjustThreats();
	Check("AdjustThreats: human, the ally's unit is left out", flat[523] == 0 && flat[791] == 4);
	// 2 + 4 * (2 >> 1) + 4 * (2 >> 2) = 6.
	Check("AdjustThreats: human, the enemy's unit counts", flat[266] == 2 && flat[265] == 1 && flat[267] == 1 && flat[136] == 1 && flat[396] == 1
		&& flat[135] == 0 && Sum(*house) == 16 + 6);

	// In a campaign the player-control flag makes the house human too; in
	// any other game only IsHumanPlayer does.
	house->IsHumanPlayer = false;
	house->IsInPlayerControl = true;
	house->AdjustThreats();
	Check("AdjustThreats: campaign, in player control", flat[523] == 0 && Sum(*house) == 22);
	SessionClass::Instance.GameMode = 3;
	house->AdjustThreats();
	Check("AdjustThreats: skirmish, in player control is not human", flat[523] == 8 && Sum(*house) == 22 + 32);
	SessionClass::Instance.GameMode = savedMode;
}

int sequence = 0;

// A type whose kind and product are the test's.
class MakerType : public InfantryTypeClass
{
public:
	AbstractType WhatAmI() const override { return Kind; }
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		Order = ++sequence;
		LastOwner = owner;
		return Product;
	}
	AbstractType Kind = AbstractType::InfantryType;
	int Asked = 0;
	int Order = 0;
	HouseClass * LastOwner = nullptr;
	ObjectClass * Product = nullptr;
};

void TestRespawnStartingForces()
{
	TechnoArrayGuard guard;
	Board board;
	board.Put(5, 6);
	board.Put(7, 8);
	auto house = std::make_unique<HouseClass>();

	FakeTechno placed;
	placed.ForceCreateResult = true;
	FakeTechno refused;
	refused.ForceCreateResult = false;
	FakeTechno unasked;
	FakeObject plain; // no techno: never placed

	MakerType first;
	first.Kind = AbstractType::UnitType;
	first.Product = &placed;
	MakerType second;
	second.Kind = AbstractType::BuildingType;
	second.Product = &refused;
	MakerType other;
	other.Kind = AbstractType::HouseType; // no techno type: not asked
	other.Product = &unasked;
	MakerType objects;
	objects.Kind = AbstractType::AircraftType;
	objects.Product = &plain;
	MakerType empty;
	empty.Kind = AbstractType::InfantryType;
	empty.Product = nullptr;

	house->AddStartingUnit(&first, CellStruct{5, 6});
	house->AddStartingUnit(&second, CellStruct{7, 8});
	if constexpr (Fixes::Enabled) {
		// (The executable calls ForceCreate through null for these: a type
		// of another kind, an object that is no techno, nothing made.)
		house->AddStartingUnit(&other, CellStruct{5, 6});
		house->AddStartingUnit(&objects, CellStruct{5, 6});
		house->AddStartingUnit(&empty, CellStruct{9, 9}); // a cell the map does not have
	}
	sequence = 0;
	house->RespawnStartingForces();

	if constexpr (Fixes::Enabled) {
		Check("RespawnStartingForces: last entry first (fix)", empty.Order == 1 && objects.Order == 2 && second.Order == 3
			&& first.Order == 4 && other.Asked == 0);
	} else {
		Check("RespawnStartingForces: last entry first", second.Order == 1 && first.Order == 2);
	}
	Check("RespawnStartingForces: made for this house", first.LastOwner == house.get() && second.LastOwner == house.get());
	// The centre of cell (5, 6) on the ground: 5 * 256 + 128, 6 * 256 + 128.
	Check("RespawnStartingForces: placed at the centre of its cell", placed.ForceCreates == 1 && placed.LastForceCreate.X == 1408
		&& placed.LastForceCreate.Y == 1664 && placed.LastForceCreate.Z == 0 && placed.UnInits == 0);
	Check("RespawnStartingForces: one that cannot be placed goes away", refused.ForceCreates == 1 && refused.LastForceCreate.X == 1920
		&& refused.LastForceCreate.Y == 2176 && refused.UnInits == 1);
	if constexpr (Fixes::Enabled) {
		Check("RespawnStartingForces: a type of another kind makes nothing (fix)", unasked.ForceCreates == 0
			&& unasked.UnInits == 0);
	}
	Check("RespawnStartingForces: the entries stay", house->StartingUnits.Count == (Fixes::Enabled ? 5 : 2));
	house->ClearStartingUnits();
}

void TestStorageAndCounts()
{
	auto house = std::make_unique<HouseClass>();
	house->TotalStorage = 1000;
	Check("Available_Storage: nothing held", house->Available_Storage() == 1000);
	house->OwnedTiberium.AddAmount(100.75f, 0);
	house->OwnedTiberium.AddAmount(50.5f, 2);
	// GetTotalAmount (0x6C9650) truncates its running total after every
	// kind: 100.75 gives 100, 50.5 more gives 150.
	Check("Available_Storage: the ore held is truncated kind by kind", house->Available_Storage() == 850);
	house->TotalStorage = 100;
	Check("Available_Storage: over the capacity", house->Available_Storage() == -50);
	// One object stands for all the interface pointers: each of the four
	// interface entries is this function.
	Check("HouseClass::AddRef: never counted", house->AddRef() == 1 && house->AddRef() == 1);
	Check("HouseClass::Release: never counted", house->Release() == 1 && house->Release() == 1);
}

class CountedCountry : public HouseTypeClass
{
public:
	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		++Refs;
		return HouseTypeClass::AddRef();
	}
	int Refs = 0;
};

void TestCountryInterfaces()
{
	static CountedCountry country;
	ClassID const unknown{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	ClassID const persist{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	ClassID const stream{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	ClassID const rtti{0x170DAC82u, 0x12E4, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	ClassID const locomotion{0x070F3290u, 0x9841, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	ClassID nearly = rtti;
	nearly.Data4[7] = 0xB4;

	Check("QueryInterface: no place for the answer", country.QueryInterface(unknown, nullptr) == static_cast<long>(0x80004003u) && country.Refs == 0);
	void * out = &country;
	Check("QueryInterface: IUnknown", country.QueryInterface(unknown, &out) == 0 && out == &country && country.Refs == 1);
	out = nullptr;
	Check("QueryInterface: IPersist", country.QueryInterface(persist, &out) == 0 && out == &country && country.Refs == 2);
	out = nullptr;
	Check("QueryInterface: IPersistStream", country.QueryInterface(stream, &out) == 0 && out == &country && country.Refs == 3);
	out = nullptr;
	Check("QueryInterface: IRTTITypeInfo, the interface at +0x04", country.QueryInterface(rtti, &out) == 0
		&& out == static_cast<IRTTITypeInfo *>(&country) && country.Refs == 4);
	out = &country;
	Check("QueryInterface: an interface it does not have", country.QueryInterface(locomotion, &out) == static_cast<long>(0x80004002u)
		&& out == nullptr && country.Refs == 4);
	out = &country;
	Check("QueryInterface: one byte off", country.QueryInterface(nearly, &out) == static_cast<long>(0x80004002u) && out == nullptr);
	HouseTypeClass & plain = country;
	Check("HouseTypeClass::AddRef and Release: never counted", plain.HouseTypeClass::AddRef() == 1 && plain.HouseTypeClass::Release() == 1);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestAdjustThreats();
	TestRespawnStartingForces();
	TestStorageAndCounts();
	TestCountryInterfaces();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures != 0;
}
