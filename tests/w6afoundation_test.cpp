// The foundation pass before wave 6: the small callees and house functions
// the next ranges build on. Expected values are worked out by hand from the
// pseudocode and the disassembly, except two that come from a small Python
// model of the x87 arithmetic (float products formed exactly and stored as
// floats rounding toward zero; products truncated by _ftol): the bit
// patterns CalculateCostMultipliers must produce and the credit values of
// TakeMoney under an income multiplier. Both are marked where they are used.
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "base/baseclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "runtime/storageclass.h"
#include "runtime/vectorclass.h"
#include "session/sessionclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"
#include "w12a_typerules.h"

#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Bits(float value)
{
	unsigned bits;
	std::memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// VERIFIES 0x4779E0 (DynamicVectorClass<int>'s copy constructor)
void TestVectorCopy()
{
	DynamicVectorClass<int> source;
	source.CapacityIncrement = 7;
	source.AddItem(3);
	source.AddItem(5);
	for (int i = 2; i < source.Capacity; ++i) {
		source.Items[i] = 100 + i;
	}
	DynamicVectorClass<int> copy(source);
	Check("copy: storage of its own", copy.Items != nullptr && copy.Items != source.Items && copy.IsAllocated);
	Check("copy: capacity, count and increment are the other's",
		source.Capacity == 7 && copy.Capacity == 7 && copy.Count == 2 && copy.CapacityIncrement == 7);
	// The whole capacity is copied, not only the counted items.
	Check("copy: every item of the capacity", copy.Items[0] == 3 && copy.Items[1] == 5 && copy.Items[2] == 102 && copy.Items[6] == 106);
	copy.Items[0] = 9;
	Check("copy: the original is untouched", source.Items[0] == 3);

	DynamicVectorClass<int> empty;
	empty.CapacityIncrement = 4;
	DynamicVectorClass<int> none(empty);
	Check("copy of an empty vector: no storage", none.Items == nullptr && none.Capacity == 0 && !none.IsAllocated
		&& none.Count == 0 && none.CapacityIncrement == 4);
}

// VERIFIES 0x41CF80 (ObjectTypeClass slot 27)
// VERIFIES 0x5FEA30 (OverlayTypeClass slot 27)
// VERIFIES 0x459E50 (TechnoClass::Crash, slot 247)
void TestSmallSlots()
{
	CoordStruct source{100, 200, 300};
	// (BuildingTypeClass has its own slot 27 since wave 11a, 0x464A70: the
	// base body is called by name.)
	BuildingTypeClass building;
	CoordStruct dest{1, 2, 3};
	Check("slot 27: the base body copies the position and answers dest",
		building.ObjectTypeClass::vt_entry_6C(&dest, &source) == &dest && dest == source);
	OverlayTypeClass overlay;
	ObjectTypeClass const & overlaySlot = overlay;
	CoordStruct overlayDest{};
	Check("slot 27: OverlayTypeClass's body does the same",
		overlaySlot.vt_entry_6C(&overlayDest, &source) == &overlayDest && overlayDest == source);
	CoordStruct qualified{};
	Check("slot 27: ObjectTypeClass's own body, called by name",
		overlay.ObjectTypeClass::vt_entry_6C(&qualified, &source) == &qualified && qualified == source);
	Check("slot 27: the source is left alone", source == (CoordStruct{100, 200, 300}));

	FakeTechno techno(AbstractType::Unit);
	FakeObject killer;
	Check("Crash: TechnoClass's answer is false", !techno.TechnoClass::Crash(&killer));
	TechnoClass & slot = techno;
	Check("Crash through the slot", !slot.Crash(&killer) && techno.Crashes == 1 && techno.LastCrashKiller == &killer);
}

// VERIFIES 0x6C9820 (StorageClass::FirstUsedSlot)
void TestFirstUsedSlot()
{
	StorageClass storage;
	Check("nothing held: -1", storage.FirstUsedSlot() == -1);
	storage.Tiberiums[1] = -1.0f;
	storage.Tiberiums[2] = 0.5f;
	storage.Tiberiums[3] = 2.0f;
	Check("zero and negative amounts are passed over", storage.FirstUsedSlot() == 2);
	storage.Tiberiums[0] = 1.0f;
	Check("the first one counts", storage.FirstUsedSlot() == 0);
	// fcomp, test ah,0x41: an unordered compare is "not above".
	storage.Tiberiums[0] = std::numeric_limits<float>::quiet_NaN();
	storage.Tiberiums[2] = 0.0f;
	Check("a NaN amount is passed over", storage.FirstUsedSlot() == 3);
	storage.Tiberiums[3] = 0.0f;
	Check("only a NaN and a negative: -1", storage.FirstUsedSlot() == -1);
}

// VERIFIES 0x49FAE0 (CounterClass::GetItemCount)
// VERIFIES 0x49FB40 (CounterClass::Clear)
void TestCounter()
{
	CounterClass counter;
	Check("a fresh counter has no storage", counter.Capacity == 0 && counter.Total == 0);
	Check("an index beyond the storage: 0, grown to index + 10", counter.GetItemCount(3) == 0 && counter.Capacity == 13);
	bool zeroed = true;
	for (int i = 0; i < counter.Capacity; ++i) {
		zeroed = zeroed && counter.Items[i] == 0;
	}
	Check("the new counts start at zero", zeroed);
	counter.Items[3] = 7;
	counter.Items[12] = 4;
	Check("a count within the storage", counter.GetItemCount(3) == 7 && counter.Capacity == 13);
	Check("the last index does not grow it", counter.GetItemCount(12) == 4 && counter.Capacity == 13);
	Check("one past the end grows again", counter.GetItemCount(13) == 0 && counter.Capacity == 23);
	zeroed = true;
	for (int i = 13; i < counter.Capacity; ++i) {
		zeroed = zeroed && counter.Items[i] == 0;
	}
	Check("old counts kept, new ones zero", zeroed && counter.Items[3] == 7 && counter.Items[12] == 4);
	Check("GetItemCount does not touch the total", counter.Total == 0);

	counter.Total = 11;
	int * const items = counter.Items;
	VectorClass<int> & base = counter;
	base.Clear(); // slot 3
	zeroed = true;
	for (int i = 0; i < counter.Capacity; ++i) {
		zeroed = zeroed && counter.Items[i] == 0;
	}
	Check("Clear: counts and total zero, the storage kept",
		zeroed && counter.Total == 0 && counter.Capacity == 23 && counter.Items == items);
}

// VERIFIES 0x459840 (BuildingClass::GetSecretProduction)
// VERIFIES 0x4CA160 (FactoryClass::GetObject)
void TestSmallGetters()
{
	BuildingTypeClass labType;
	FakeBuilding lab;
	lab.Type = &labType;
	Check("no secret anywhere: null", lab.GetSecretProduction() == nullptr);
	UnitTypeClass chosen;
	lab.SecretProduction = &chosen;
	Check("the building's own pick", lab.GetSecretProduction() == &chosen);
	BuildingTypeClass secretBuilding;
	labType.SecretBuilding = &secretBuilding;
	Check("the type's building comes before it", lab.GetSecretProduction() == &secretBuilding);
	UnitTypeClass secretUnit;
	labType.SecretUnit = &secretUnit;
	Check("the type's vehicle before the building", lab.GetSecretProduction() == &secretUnit);
	InfantryTypeClass secretInfantry;
	labType.SecretInfantry = &secretInfantry;
	Check("the type's infantry before all", lab.GetSecretProduction() == &secretInfantry);

	FactoryClass factory;
	Check("a factory without an object", factory.GetObject() == nullptr);
	FakeTechno product(AbstractType::Unit);
	factory.Object = &product;
	Check("the object in production", factory.GetObject() == &product);
}

// VERIFIES 0x4F9790 (HouseClass::TakeMoney)
void TestTakeMoney()
{
	TiberiumClass ore;
	ore.Value = 25;
	TiberiumClass gems;
	gems.Value = 50;
	TiberiumClass * kinds[4] = {&ore, &gems, &ore, &gems};
	TiberiumClass ** const oldKinds = TiberiumClass::Array.Items;
	TiberiumClass::Array.Items = kinds;
	HouseTypeClass country; // IncomeMult 1.0
	BuildingTypeClass siloType;
	siloType.SiloDamage = true;
	BuildingTypeClass plainType;

	{
		// The balance pays first.
		auto house = std::make_unique<HouseClass>();
		house->Type = &country;
		FakeBuilding refinery;
		refinery.Type = &plainType;
		refinery.Tiberium.Tiberiums[0] = 5.0f;
		house->Buildings.AddItem(&refinery);
		house->OwnedTiberium.Tiberiums[0] = 5.0f;
		house->Balance = 100;
		house->TakeMoney(40);
		Check("from the balance", house->Balance == 60 && house->CreditsSpent == 40);
		house->TakeMoney(-10);
		Check("a negative amount gives and uncounts", house->Balance == 70 && house->CreditsSpent == 30);
		house->TakeMoney(70);
		Check("exactly the balance", house->Balance == 0 && house->CreditsSpent == 100);
		Check("no ore sold while the balance covers it",
			refinery.Tiberium.Tiberiums[0] == 5.0f && house->OwnedTiberium.Tiberiums[0] == 5.0f);
		house->Buildings.RemoveItem(0);
	}
	{
		// Too little and no ore: what there is.
		auto house = std::make_unique<HouseClass>();
		house->Type = &country;
		house->Balance = 30;
		house->TakeMoney(100);
		Check("too little: all of it, counted as spent", house->Balance == 0 && house->CreditsSpent == 30);
	}
	{
		// Balance 10, 70 asked: 60 to find in ore worth 25 a unit. The
		// first building's 2 units give 50; one unit of the next gives 25,
		// 15 too much, which goes back into the balance. A null entry is
		// skipped and so is a building whose total truncates to nothing.
		auto house = std::make_unique<HouseClass>();
		house->Type = &country;
		FakeBuilding first;
		first.Type = &siloType;
		first.InLimbo = false;
		first.IsOnMap = true;
		first.Tiberium.Tiberiums[0] = 2.0f;
		FakeBuilding crumbs;
		crumbs.Type = &plainType;
		crumbs.Tiberium.Tiberiums[0] = 0.75f;
		FakeBuilding second;
		second.Type = &plainType;
		second.Tiberium.Tiberiums[0] = 3.0f;
		FakeBuilding untouched;
		untouched.Type = &plainType;
		untouched.Tiberium.Tiberiums[0] = 4.0f;
		house->Buildings.AddItem(&first);
		house->Buildings.AddItem(nullptr);
		house->Buildings.AddItem(&crumbs);
		house->Buildings.AddItem(&second);
		house->Buildings.AddItem(&untouched);
		house->TotalStorage = 2000;
		house->OwnedTiberium.Tiberiums[0] = 1000.0f; // silo level 3 (2.5 + 0.5)
		house->Balance = 10;
		house->CreditsSpent = 5;
		house->TakeMoney(70);
		Check("ore sold building by building, unit by unit",
			first.Tiberium.Tiberiums[0] == 0.0f && second.Tiberium.Tiberiums[0] == 2.0f);
		Check("crumbs and later buildings are left", crumbs.Tiberium.Tiberiums[0] == 0.75f && untouched.Tiberium.Tiberiums[0] == 4.0f);
		Check("the house's own count loses the same", house->OwnedTiberium.Tiberiums[0] == 997.0f);
		Check("the change goes back into the balance", house->Balance == 15);
		Check("exactly the amount is counted as spent", house->CreditsSpent == 75);
		// 997 / 2000 * 5 + 0.5 = 2.99 -> level 2, from level 3.
		Check("the silos are redrawn for the new level", first.Marks == 1 && first.LastMark == MarkType::Change);
		while (house->Buildings.Count > 0) {
			house->Buildings.RemoveItem(house->Buildings.Count - 1);
		}
		Retire(first); // the destructor is real (tests/fakes.h)
	}
	{
		// The amount met exactly: the selling stops at once.
		auto house = std::make_unique<HouseClass>();
		house->Type = &country;
		FakeBuilding first;
		first.Type = &plainType;
		first.Tiberium.Tiberiums[0] = 2.0f;
		FakeBuilding second;
		second.Type = &plainType;
		second.Tiberium.Tiberiums[0] = 2.0f;
		house->Buildings.AddItem(&first);
		house->Buildings.AddItem(&second);
		house->OwnedTiberium.Tiberiums[0] = 4.0f;
		house->TakeMoney(25);
		Check("one unit pays 25", first.Tiberium.Tiberiums[0] == 1.0f && second.Tiberium.Tiberiums[0] == 2.0f
			&& house->Balance == 0 && house->CreditsSpent == 25 && house->OwnedTiberium.Tiberiums[0] == 3.0f);
		house->TakeMoney(50);
		Check("the rest of one building and one unit of the next", first.Tiberium.Tiberiums[0] == 0.0f
			&& second.Tiberium.Tiberiums[0] == 1.0f && house->Balance == 0 && house->CreditsSpent == 75);
		house->TakeMoney(1000);
		Check("more than everything: all sold, only its worth counted", second.Tiberium.Tiberiums[0] == 0.0f
			&& house->OwnedTiberium.Tiberiums[0] == 0.0f && house->Balance == 0 && house->CreditsSpent == 100);
		house->Buildings.RemoveItem(1);
		house->Buildings.RemoveItem(0);
	}
	{
		// An income multiplier and a part unit (values from the Python
		// model): 50 * 1.25 * 1 = 62.5 -> 62, then the half unit left,
		// 50 * 1.25 * 0.5 = 31.25 -> 31.
		HouseTypeClass rich;
		rich.IncomeMult = 1.25f;
		auto house = std::make_unique<HouseClass>();
		house->Type = &rich;
		FakeBuilding refinery;
		refinery.Type = &plainType;
		refinery.Tiberium.Tiberiums[1] = 1.5f;
		house->Buildings.AddItem(&refinery);
		house->OwnedTiberium.Tiberiums[1] = 1.5f;
		house->TakeMoney(1000);
		Check("each unit's worth is truncated on its own", house->CreditsSpent == 93 && house->Balance == 0);
		Check("the part unit is removed whole from both", refinery.Tiberium.Tiberiums[1] == 0.0f
			&& house->OwnedTiberium.Tiberiums[1] == 0.0f);
		house->Buildings.RemoveItem(0);
	}
	{
		// The house's own total decides whether anything is sold; it
		// truncates 0.5 to nothing.
		auto house = std::make_unique<HouseClass>();
		house->Type = &country;
		FakeBuilding refinery;
		refinery.Type = &plainType;
		refinery.Tiberium.Tiberiums[0] = 5.0f;
		house->Buildings.AddItem(&refinery);
		house->OwnedTiberium.Tiberiums[0] = 0.5f;
		house->TakeMoney(50);
		Check("a house total of nothing sells nothing", refinery.Tiberium.Tiberiums[0] == 5.0f
			&& house->CreditsSpent == 0 && house->Balance == 0);
		house->Buildings.RemoveItem(0);
	}
	TiberiumClass::Array.Items = oldKinds;
}

// VERIFIES 0x42F180 (BaseClass::ComputeCRC)
void TestBaseCRC()
{
	BaseClass base;
	BaseNodeClass a;
	a.BuildingTypeIndex = 7;
	a.MapCoords = CellStruct{3, 4};
	a.Placed = true;
	a.Attempts = 2;
	BaseNodeClass b;
	b.BuildingTypeIndex = -1;
	b.MapCoords = CellStruct{-5, 600};
	base.BaseNodes.AddItem(a);
	base.BaseNodes.AddItem(b);

	// The count, then per node the type index (int) and the cell (two
	// shorts).
	CRCEngine want;
	want(2);
	want(7);
	want(static_cast<short>(3));
	want(static_cast<short>(4));
	want(-1);
	want(static_cast<short>(-5));
	want(static_cast<short>(600));
	CRCEngine got;
	base.ComputeCRC(got);
	Check("the node list", got() == want());

	base.BaseNodes.Items[0].Placed = false;
	base.BaseNodes.Items[0].Attempts = 9;
	CRCEngine again;
	base.ComputeCRC(again);
	Check("Placed and Attempts are not part of it", again() == want());

	base.BaseNodes.Items[1].MapCoords.Y = 601;
	CRCEngine moved;
	base.ComputeCRC(moved);
	Check("a cell is", moved() != want());

	BaseClass none;
	CRCEngine empty;
	none.ComputeCRC(empty);
	CRCEngine zero;
	zero(0);
	Check("no nodes: the count alone", empty() == zero());
}

// Feeds what HouseClass::ComputeCRC is expected to feed for the house of
// TestHouseCRC, in the order of the disassembly; `swapYards` feeds the
// construction yards before the shipyards (the order of the fields) to show
// that the order matters.
unsigned WantedHouseCRC(int repairLeft, bool swapYards)
{
	CRCEngine want;
	want(77);   // UniqueID
	want(true); // Dirty
	want(2);    // AIDifficulty
	want(5);    // the country's ArrayIndex
	want(1.5);
	want(1.25);
	want(0.75);
	want(2.0);
	want(0.5);
	want(1.125);
	want(3.0);
	want(0.02);
	want(0.03);
	want(true);  // IsHumanPlayer
	want(false); // Production
	want(true);  // AutocreateAllowed
	want(true);  // AITriggersActive
	want(false); // Defeated
	want(4);     // IQLevel2
	want(3);     // AIMode
	want(6);     // AllowWinBlocks
	want(repairLeft);
	want(7);     // AlertTimer, never started
	want(0);     // BorrowedTime, run out
	want(11);
	want(12);
	want(13);
	want(14);
	want(1500);
	want(2000);
	want(1); // airpads
	want(2); // barracks
	want(3); // war factories
	if (swapYards) {
		want(8);
		want(9);
	} else {
		want(9); // shipyards
		want(8); // construction yards
	}
	want(10); // ore purifiers
	want(300);
	want(250);
	want(true); // MapIsClear
	want(2);    // WhoLastHurtMe
	want(3);    // EnemyHouseIndex
	want(1);    // the base: one node
	want(21);
	want(static_cast<short>(30));
	want(static_cast<short>(31));
	return want();
}

// VERIFIES 0x502D60 (HouseClass::ComputeCRC)
void TestHouseCRC()
{
	int const oldFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;
	HouseTypeClass country;
	country.ArrayIndex = 5;
	country.TypeIndex = 40; // not this one
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->UniqueID = 77;
	house->Dirty = true;
	house->ArrayIndex = 50; // not part of it
	house->AIDifficulty = 2;
	house->FirepowerMultiplier = 1.5;
	house->GroundspeedMultiplier = 1.25;
	house->AirspeedMultiplier = 0.75;
	house->ArmorMultiplier = 2.0;
	house->ROFMultiplier = 0.5;
	house->CostMultiplier = 1.125;
	house->BuildTimeMultiplier = 3.0;
	house->RepairDelay = 0.02;
	house->BuildDelay = 0.03;
	house->IsHumanPlayer = true;
	house->Production = false;
	house->AutocreateAllowed = true;
	house->AITriggersActive = true;
	house->Defeated = false;
	house->IQLevel2 = 4;
	house->AIMode = 3;
	house->AllowWinBlocks = 6;
	house->RepairTimer.StartTime = 90; // 10 of 30 frames gone: 20 left
	house->RepairTimer.TimeLeft = 30;
	house->AlertTimer.StartTime = -1;  // not started: 7
	house->AlertTimer.TimeLeft = 7;
	house->BorrowedTime.StartTime = 10; // 90 of 50 frames gone: 0
	house->BorrowedTime.TimeLeft = 50;
	house->OwnedUnits = 11;
	house->OwnedBuildings = 12;
	house->OwnedInfantry = 13;
	house->OwnedAircraft = 14;
	house->Balance = 1500;
	house->TotalStorage = 2000;
	house->NumAirpads = 1;
	house->NumBarracks = 2;
	house->NumWarFactories = 3;
	house->NumConYards = 8;
	house->NumShipyards = 9;
	house->NumOrePurifiers = 10;
	house->PowerOutput = 300;
	house->PowerDrain = 250;
	house->MapIsClear = true;
	house->WhoLastHurtMe = 2;
	house->EnemyHouseIndex = 3;
	BaseNodeClass node;
	node.BuildingTypeIndex = 21;
	node.MapCoords = CellStruct{30, 31};
	house->Base.BaseNodes.AddItem(node);

	AbstractClass const & slot = *house;
	CRCEngine got;
	slot.ComputeCRC(got); // slot 13
	Check("every field in the executable's order", got() == WantedHouseCRC(20, false));
	Check("the shipyards before the construction yards", got() != WantedHouseCRC(20, true));

	Unsorted::CurrentFrame = 110;
	CRCEngine later;
	house->ComputeCRC(later);
	Check("the timers go in as frames left", later() == WantedHouseCRC(10, false));
	Unsorted::CurrentFrame = 200;
	CRCEngine late;
	house->ComputeCRC(late);
	Check("a timer that has run out is 0", late() == WantedHouseCRC(0, false));

	Unsorted::CurrentFrame = 100;
	house->CreditsSpent = 999;
	house->Buildings.AddItem(nullptr);
	CRCEngine same;
	house->ComputeCRC(same);
	Check("other fields are not part of it", same() == WantedHouseCRC(20, false));
	house->Buildings.RemoveItem(0);
	Unsorted::CurrentFrame = oldFrame;
}

class LayerLocomotor : public FakeLocomotion
{
public:
	Layer OPENYR_SYSTEM_CALL In_Which_Layer() override
	{
		++Asked;
		return Answer;
	}
	Layer Answer = Layer::Air;
	int Asked = 0;
};

// VERIFIES 0x4DB7E0 (FootClass::InWhichLayer)
// VERIFIES 0x41ADC0 (AircraftClass::InWhichLayer)
void TestInWhichLayer()
{
	LayerLocomotor locomotor;
	{
		FakeFoot foot;
		ObjectClass const & slot = foot;
		if constexpr (Fixes::Enabled) {
			// FIX FootLayerNoLocomotor: the executable raises E_POINTER.
			Check("a foot without a locomotor: ground", slot.InWhichLayer() == Layer::Ground);
		}
		foot.Locomotor = &locomotor;
		Check("a foot asks its locomotor", slot.InWhichLayer() == Layer::Air && locomotor.Asked == 1);
		locomotor.Answer = Layer::Top;
		Check("whatever it answers", slot.InWhichLayer() == Layer::Top && locomotor.Asked == 2);
		locomotor.Answer = Layer::Underground;
		Check("underground too", foot.FootClass::InWhichLayer() == Layer::Underground);
		foot.Locomotor = nullptr;
	}
	{
		FakeUnit unit;
		FakeInfantry infantry;
		ObjectClass const & unitSlot = unit;
		ObjectClass const & infantrySlot = infantry;
		locomotor.Answer = Layer::Surface;
		unit.Locomotor = &locomotor;
		infantry.Locomotor = &locomotor;
		Check("units and infantry use the foot's body",
			unitSlot.InWhichLayer() == Layer::Surface && infantrySlot.InWhichLayer() == Layer::Surface);
		unit.Locomotor = nullptr;
		infantry.Locomotor = nullptr;
	}
	{
		FakeAircraft aircraft;
		ObjectClass const & slot = aircraft;
		if constexpr (Fixes::Enabled) {
			// FIX AircraftLayerNoLocomotor: the executable raises E_POINTER.
			Check("an aircraft without a locomotor: ground", slot.InWhichLayer() == Layer::Ground);
		}
		locomotor.Answer = Layer::Top;
		locomotor.Asked = 0;
		aircraft.Locomotor = &locomotor;
		Check("an aircraft asks its locomotor", slot.InWhichLayer() == Layer::Top && locomotor.Asked == 1);
		locomotor.Answer = Layer::Air;
		Check("AircraftClass's own body, called by name", aircraft.AircraftClass::InWhichLayer() == Layer::Air);
		aircraft.Locomotor = nullptr;
	}
}

class OwnedBuilding : public FakeBuilding
{
public:
	int GetOwningHouseIndex() const override { return HouseIndex; } // slot 14
	int HouseIndex = -1;
};

// VERIFIES 0x47D210 (CellClass::SetWallOwner)
void TestSetWallOwner()
{
	OverlayTypeClass oreType;
	OverlayTypeClass wallType;
	wallType.Wall = true;
	OverlayTypeClass::Array.AddItem(&oreType);  // index 0
	OverlayTypeClass::Array.AddItem(&wallType); // index 1
	HouseTypeClass wallCountry; // WallOwner on, as the constructor leaves it
	HouseTypeClass otherCountry;
	otherCountry.WallOwner = false;
	auto wallHouse = std::make_unique<HouseClass>();
	wallHouse->Type = &wallCountry;
	auto otherHouse = std::make_unique<HouseClass>();
	otherHouse->Type = &otherCountry;
	BuildingTypeClass type; // one cell: its coordinates are its Location

	// The cell's centre is (2688, 2688, 0).
	CellClass cell;
	cell.MapCoords = CellStruct{10, 10};
	auto const place = [&](OwnedBuilding & building, int dx, int dy, int index, HouseClass * owner) {
		building.Type = &type;
		building.Owner = owner;
		building.IsAlive = true;
		building.IsOnMap = true;
		building.Location = CoordStruct{2688 + dx, 2688 + dy, 0};
		building.HouseIndex = index;
	};
	OwnedBuilding far;
	place(far, 1000, 0, 1, wallHouse.get());
	OwnedBuilding near;
	place(near, 0, 500, 2, wallHouse.get());
	OwnedBuilding asNear;
	place(asNear, -500, 0, 3, wallHouse.get());
	OwnedBuilding dead;
	place(dead, 100, 0, 4, wallHouse.get());
	dead.IsAlive = false;
	OwnedBuilding offMap;
	place(offMap, 0, 100, 5, wallHouse.get());
	offMap.IsOnMap = false;
	OwnedBuilding notAWallOwner;
	place(notAWallOwner, 0, -100, 6, otherHouse.get());

	int const before = BuildingClass::Array.Count;
	Check("no buildings in the game yet", before == 0);

	cell.OverlayTypeIndex = 1;
	cell.WallOwnerIndex = 9;
	cell.SetWallOwner();
	Check("a wall with no building anywhere: no owner", cell.WallOwnerIndex == -1);

	BuildingClass::Array.AddItem(&far);
	BuildingClass::Array.AddItem(&dead);
	BuildingClass::Array.AddItem(&offMap);
	BuildingClass::Array.AddItem(&notAWallOwner);
	cell.WallOwnerIndex = 9;
	cell.SetWallOwner();
	Check("only a live building on the map of a WallOwner country counts", cell.WallOwnerIndex == 1);
	BuildingClass::Array.AddItem(&near);
	BuildingClass::Array.AddItem(&asNear);
	cell.SetWallOwner();
	Check("the nearest building's house; of two as near, the first", cell.WallOwnerIndex == 2);

	cell.OverlayTypeIndex = 0;
	cell.WallOwnerIndex = 9;
	cell.SetWallOwner();
	Check("an overlay that is not a wall: untouched", cell.WallOwnerIndex == 9);
	cell.OverlayTypeIndex = -1;
	cell.SetWallOwner();
	Check("no overlay: untouched", cell.WallOwnerIndex == 9);

	// Only buildings that qualify may lack what the others need: the
	// tests are in the order alive, on the map, country.
	cell.OverlayTypeIndex = 1;
	otherCountry.WallOwner = true;
	cell.SetWallOwner();
	Check("the country's WallOwner decides", cell.WallOwnerIndex == 6);

	while (BuildingClass::Array.Count > before) {
		BuildingClass::Array.RemoveItem(BuildingClass::Array.Count - 1);
	}
	OverlayTypeClass::Array.Clear();
}

// VERIFIES 0x70FEE0 (TechnoClass::ReleaseLocomotor)
void TestReleaseLocomotor()
{
	auto owner = std::make_unique<HouseClass>();
	unsigned char const footFlag = static_cast<unsigned char>(AbstractFlag::Foot);
	FakeFoot marker;
	{
		FakeTechno magnetron(AbstractType::Unit);
		magnetron.LastTargetSet = &marker;
		magnetron.ReleaseLocomotor(true);
		Check("nothing held: nothing happens, no target change", magnetron.TargetsSet == 0 && magnetron.LastTargetSet == &marker);
	}
	{
		// Still in the air: it falls.
		FakeTechno magnetron(AbstractType::Unit);
		magnetron.Owner = owner.get();
		FakeFoot target;
		target.AbstractFlags |= footFlag;
		target.Height = 100;
		target.LocomotorSource = &marker;
		magnetron.LocomotorTarget = &target;
		magnetron.LastTargetSet = &marker;
		magnetron.ReleaseLocomotor(true);
		Check("airborne: no longer held", target.LocomotorSource == nullptr && magnetron.LocomotorTarget == nullptr);
		Check("airborne: crashing, manipulated by the releaser for its house",
			target.IsCrashing && target.IsBeingManipulated && target.BeingManipulatedBy == &magnetron
			&& target.ChronoWarpedByHouse == owner.get());
		Check("airborne: stunned, destination cleared once", target.Stuns == 1 && target.DestinationsSet == 1
			&& target.LastDestinationSet == nullptr && !target.IsLetGoByLocomotor);
		Check("airborne: the releaser's target cleared", magnetron.TargetsSet == 1 && magnetron.LastTargetSet == nullptr);
	}
	{
		FakeTechno magnetron(AbstractType::Unit);
		FakeFoot target;
		target.AbstractFlags |= footFlag;
		target.Height = 1;
		magnetron.LocomotorTarget = &target;
		magnetron.ReleaseLocomotor(false);
		Check("airborne, target kept", target.IsCrashing && target.Stuns == 1 && magnetron.LocomotorTarget == nullptr
			&& magnetron.TargetsSet == 0);
	}
	{
		// On the ground: let go.
		FakeTechno magnetron(AbstractType::Unit);
		magnetron.Owner = owner.get();
		FakeFoot target;
		target.AbstractFlags |= footFlag;
		target.Height = 0;
		target.LocomotorSource = &marker;
		magnetron.LocomotorTarget = &target;
		magnetron.LastTargetSet = &marker;
		magnetron.ReleaseLocomotor(true);
		Check("grounded: let go, the destination cleared twice", target.IsLetGoByLocomotor && target.DestinationsSet == 2
			&& target.LastDestinationSet == nullptr);
		Check("grounded: not crashing, not stunned, not manipulated", !target.IsCrashing && target.Stuns == 0
			&& !target.IsBeingManipulated && target.BeingManipulatedBy == nullptr && target.ChronoWarpedByHouse == nullptr);
		Check("grounded: no longer held, target cleared", target.LocomotorSource == nullptr
			&& magnetron.LocomotorTarget == nullptr && magnetron.TargetsSet == 1 && magnetron.LastTargetSet == nullptr);
	}
	{
		FakeTechno magnetron(AbstractType::Unit);
		FakeFoot target;
		target.AbstractFlags |= footFlag;
		target.Height = -5; // below the ground counts as on it
		magnetron.LocomotorTarget = &target;
		magnetron.ReleaseLocomotor(false);
		Check("grounded, target kept", target.IsLetGoByLocomotor && magnetron.LocomotorTarget == nullptr && magnetron.TargetsSet == 0);
	}
	{
		// Without the Foot flag the cast fails: only the link is undone.
		FakeTechno magnetron(AbstractType::Unit);
		FakeFoot target;
		target.AbstractFlags &= static_cast<unsigned char>(~footFlag);
		target.Height = 100;
		target.LocomotorSource = &marker;
		magnetron.LocomotorTarget = &target;
		magnetron.ReleaseLocomotor(true);
		Check("not a foot: only unlinked", target.LocomotorSource == nullptr && magnetron.LocomotorTarget == nullptr
			&& !target.IsCrashing && !target.IsLetGoByLocomotor && target.Stuns == 0 && target.DestinationsSet == 0
			&& magnetron.TargetsSet == 1);
	}
}

// VERIFIES 0x50BF60 (HouseClass::CalculateCostMultipliers)
void TestCostMultipliers()
{
	auto house = std::make_unique<HouseClass>();
	float const infantry[3] = {0.75f, 0.5f, 1.0f};
	float const units[3] = {0.9f, 0.9f, 0.9f};
	float const aircraft[3] = {0.8f, 0.7f, 1.1f};
	float const buildings[3] = {1.25f, 0.5f, 2.0f};
	float const defenses[3] = {0.3f, 0.3f, 0.3f};
	BuildingTypeClass types[3];
	FakeBuilding plants[3];
	for (int i = 0; i < 3; ++i) {
		types[i].InfantryCostBonus = infantry[i];
		types[i].UnitsCostBonus = units[i];
		types[i].AircraftCostBonus = aircraft[i];
		types[i].BuildingsCostBonus = buildings[i];
		types[i].DefensesCostBonus = defenses[i];
		plants[i].Type = &types[i];
		house->FactoryPlants.AddItem(&plants[i]);
	}
	house->CalculateCostMultipliers();
	// Bit patterns from the Python model: every product is stored as a
	// float rounding toward zero before the next plant multiplies it.
	// Rounding to nearest would give 0x3F1DB22D for the aircraft and
	// 0x3CDD2F1C for the defenses.
	Check("infantry: 0.75 * 0.5 = 0.375", Bits(house->CostInfantryMult) == 0x3EC00000u);
	Check("units: 0.9 three times", Bits(house->CostUnitsMult) == 0x3F3A9FBDu);
	Check("aircraft: 0.8 * 0.7 * 1.1, chopped", Bits(house->CostAircraftMult) == 0x3F1DB22Cu);
	Check("buildings: 1.25 * 0.5 * 2 = 1.25", Bits(house->CostBuildingsMult) == 0x3FA00000u);
	Check("defenses: 0.3 three times, chopped", Bits(house->CostDefensesMult) == 0x3CDD2F1Bu);

	while (house->FactoryPlants.Count > 1) {
		house->FactoryPlants.RemoveItem(house->FactoryPlants.Count - 1);
	}
	house->CalculateCostMultipliers();
	Check("one plant: its bonuses", house->CostInfantryMult == 0.75f && house->CostUnitsMult == 0.9f
		&& house->CostAircraftMult == 0.8f && house->CostBuildingsMult == 1.25f && house->CostDefensesMult == 0.3f);
	house->FactoryPlants.RemoveItem(0);
	house->CalculateCostMultipliers();
	Check("no plants: all back to 1", house->CostInfantryMult == 1.0f && house->CostUnitsMult == 1.0f
		&& house->CostAircraftMult == 1.0f && house->CostBuildingsMult == 1.0f && house->CostDefensesMult == 1.0f);
}

// VERIFIES 0x5051E0 (HouseClass::FirstBuildableFromArray)
void TestFirstBuildable()
{
	HouseTypeClass america;
	std::strcpy(america.ID, "Americans");
	america.ArrayIndex = 0;
	america.SideIndex = 0;
	HouseTypeClass russia;
	std::strcpy(russia.ID, "Russians");
	russia.ArrayIndex = 5;
	russia.SideIndex = 1;
	HouseTypeClass child;
	std::strcpy(child.ID, "Child");
	child.ArrayIndex = 9;
	child.SideIndex = 1;
	std::strcpy(child.ParentCountry, "Russians");
	HouseTypeClass * countries[] = {&america, &russia, &child};
	HouseTypeClass::ArrayItems = countries;
	HouseTypeClass::ArrayCount = 3;
	static RulesClass rules;
	RulesClass * const oldRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	bool const oldAllowed = Unsorted::SWAllowed;
	Unsorted::SWAllowed = false;

	auto house = std::make_unique<HouseClass>();
	house->Type = &child;
	static SuperWeaponTypeClass nukeType{};
	nukeType.DisableableFromShell = true;
	static SuperWeaponTypeClass radarType{};
	radarType.DisableableFromShell = false;
	static SuperClass nuke{};
	nuke.Type = &nukeType;
	static SuperClass radar{};
	radar.Type = &radarType;
	house->Supers.AddItem(&nuke);  // super 0
	house->Supers.AddItem(&radar); // super 1

	// A type everything lets through: owned by the parent country (bit
	// 5), no house lists (all bits set), any side, no superweapon.
	auto const open = [](BuildingTypeClass & type) {
		type.OwnerFlags = 1u << 5;
		type.RequiredHouses = 0xFFFFFFFFu;
		type.ForbiddenHouses = 0xFFFFFFFFu;
		type.AIBasePlanningSide = -1;
		type.SuperWeapon = -1;
	};
	BuildingTypeClass notOwned;
	open(notOwned);
	notOwned.OwnerFlags = 1u << 9; // the country's own bit; the parent's decides
	BuildingTypeClass notRequired;
	open(notRequired);
	notRequired.RequiredHouses = 1u << 5; // the parent's bit; the country's own decides
	BuildingTypeClass forbidden;
	open(forbidden);
	forbidden.ForbiddenHouses = 1u << 9;
	BuildingTypeClass otherSide;
	open(otherSide);
	otherSide.AIBasePlanningSide = 0;
	BuildingTypeClass silo;
	open(silo);
	silo.SuperWeapon = 0; // the nuke: may be switched off
	BuildingTypeClass plain;
	open(plain);
	DynamicVectorClass<BuildingTypeClass *> types;
	types.AddItem(&notOwned);
	types.AddItem(&notRequired);
	types.AddItem(&forbidden);
	types.AddItem(&otherSide);
	types.AddItem(&silo);
	types.AddItem(&plain);

	Check("the first type that passes every test", house->FirstBuildableFromArray(types) == &plain);

	notOwned.OwnerFlags = (1u << 9) | (1u << 5);
	Check("the parent country's owner bit", house->FirstBuildableFromArray(types) == &notOwned);
	notOwned.OwnerFlags = 1u << 9;

	notRequired.RequiredHouses = (1u << 5) | (1u << 9);
	Check("RequiredHouses with the country's own bit", house->FirstBuildableFromArray(types) == &notRequired);
	notRequired.RequiredHouses = 1u << 5;

	forbidden.ForbiddenHouses = 1u << 5;
	Check("ForbiddenHouses with only the parent's bit", house->FirstBuildableFromArray(types) == &forbidden);
	forbidden.ForbiddenHouses = 1u << 9;

	otherSide.AIBasePlanningSide = 1;
	Check("the country's side", house->FirstBuildableFromArray(types) == &otherSide);
	otherSide.AIBasePlanningSide = 0;

	Unsorted::SWAllowed = true;
	Check("superweapons allowed: its building passes", house->FirstBuildableFromArray(types) == &silo);
	Unsorted::SWAllowed = false;

	rules.BuildTech.AddItem(&silo);
	Check("a BuildTech building passes without them", house->FirstBuildableFromArray(types) == &silo);
	rules.BuildTech.RemoveItem(rules.BuildTech.Count - 1);
	Check("and not once it is off the list", house->FirstBuildableFromArray(types) == &plain);

	silo.SuperWeapon = 1; // the radar: cannot be switched off
	Check("a superweapon the option does not cover", house->FirstBuildableFromArray(types) == &silo);
	silo.SuperWeapon = 0;

	types.RemoveItem(types.Count - 1);
	Check("nothing passes: null", house->FirstBuildableFromArray(types) == nullptr);
	DynamicVectorClass<BuildingTypeClass *> empty;
	Check("an empty list: null", house->FirstBuildableFromArray(empty) == nullptr);

	// The superweapons are the test's statics: off the list before the
	// house's destructor (0x4F7140) deletes what it holds.
	house->Supers.Clear();
	Unsorted::SWAllowed = oldAllowed;
	RulesClass::Instance = oldRules;
	HouseTypeClass::ArrayItems = nullptr;
	HouseTypeClass::ArrayCount = 0;
}

// Expected values by hand from the disassembly of 0x4F7870.
// VERIFIES 0x4F7870 (HouseClass::CanBuild)
// VERIFIES 0x524D60 (InfantryTypeClass::GetArrayIndex)
// VERIFIES 0x748180 (UnitTypeClass::GetArrayIndex)
void TestCanBuild()
{
	CanBuildResult const yes = CanBuildResult::Buildable;
	CanBuildResult const no = CanBuildResult::Unbuildable;
	CanBuildResult const notNow = CanBuildResult::TemporarilyUnbuildable;
	Check("the three answers are 1, 0 and -1",
		static_cast<int>(yes) == 1 && static_cast<int>(no) == 0 && static_cast<int>(notNow) == -1);

	static RulesClass rules;
	RulesClass * const oldRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	bool const oldAllowed = Unsorted::SWAllowed;
	Unsorted::SWAllowed = true;
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 5; // a skirmish
	int const oldFactories = FactoryClass::Array.Count;
	int const oldUnits = UnitClass::Array.Count;

	BuildingTypeClass power;    // building type 0
	BuildingTypeClass barracks; // 1
	BuildingTypeClass plug;     // 2, an upgrade
	std::strcpy(plug.PowersUpBuilding, "GAPOWR");
	BuildingTypeClass refinery; // 3
	BuildingTypeClass silo;     // 4, with a superweapon
	BuildingTypeClass * buildingTypes[] = {&power, &barracks, &plug, &refinery, &silo};
	for (int i = 0; i < 5; ++i) {
		buildingTypes[i]->ArrayIndex = i;
	}
	BuildingTypeClass ** const oldItems = BuildingTypeClass::ArrayItems;
	int const oldCount = BuildingTypeClass::ArrayCount;
	BuildingTypeClass::ArrayItems = buildingTypes;
	BuildingTypeClass::ArrayCount = 5;

	HouseTypeClass country;
	country.ArrayIndex = 3;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->IsHumanPlayer = true;
	auto rival = std::make_unique<HouseClass>();
	rival->Type = &country;
	Check("a fresh house has tech level 1", house->TechLevel == 1);

	// A count in one of the house's counters.
	auto const set = [](CounterClass & counter, int index, int value) {
		counter.GetItemCount(index); // grows it
		counter.Items[index] = value;
	};
	// A type nothing stands against: any country, tech level 1, no limit.
	auto const open = [](TechnoTypeClass & type) {
		type.Unbuildable = false;
		type.TechLevel = 1;
		type.RequiredHouses = 0xFFFFFFFFu;
		type.ForbiddenHouses = 0xFFFFFFFFu;
		type.BuildLimit = 0x7FFFFFFF;
	};

	{
		// The slots the counts are read under.
		InfantryTypeClass infantry;
		UnitTypeClass unit;
		AbstractClass const & first = infantry;
		AbstractClass const & second = unit;
		Check("fresh types: no index yet", first.GetArrayIndex() == -1 && second.GetArrayIndex() == -1);
		infantry.ArrayIndex = 6;
		unit.ArrayIndex = 4;
		Check("the types' own index", first.GetArrayIndex() == 6 && second.GetArrayIndex() == 4);
	}

	// --- The BuildLimit alone (buildLimitOnly) ---

	UnitTypeClass tank;
	open(tank);
	tank.ArrayIndex = 4;
	tank.BuildLimit = 2;
	// None of these is looked at with buildLimitOnly.
	tank.Unbuildable = true;
	tank.TechLevel = -1;
	tank.RequiredHouses = 0;
	// The other kinds' counters at the same index are not the vehicle's.
	set(house->OwnedBuildingTypes, 4, 9);
	set(house->OwnedInfantryTypes, 4, 9);
	set(house->OwnedAircraftTypes, 4, 9);
	set(house->FactoryProducedBuildingTypes, 4, 9);
	set(house->FactoryProducedInfantryTypes, 4, 9);
	set(house->FactoryProducedAircraftTypes, 4, 9);
	Check("limit only: none owned", house->CanBuild(&tank, true, false) == yes);
	set(house->OwnedUnitTypes, 4, 1);
	Check("below the limit", house->CanBuild(&tank, true, true) == yes);
	set(house->OwnedUnitTypes, 4, 2);
	Check("at the limit: not for now", house->CanBuild(&tank, true, false) == notNow);
	Check("no factory at all", house->CanBuild(&tank, true, true) == notNow);

	UnitTypeClass otherTank;
	FakeUnit product;
	product.Type = &tank;
	FactoryClass factory;
	factory.Owner = rival.get();
	factory.Object = &product;
	FactoryClass idle;
	idle.Owner = house.get();
	// (Both joined FactoryClass::Array when they were made, and leave it
	// when they go.)
	Check("another house's factory does not count", house->CanBuild(&tank, true, true) == notNow);
	factory.Owner = house.get();
	Check("its own factory is making one", house->CanBuild(&tank, true, true) == yes);
	Check("which counts only when asked for", house->CanBuild(&tank, true, false) == notNow);
	product.Type = &otherTank;
	Check("a factory making another type", house->CanBuild(&tank, true, true) == notNow);
	product.Type = &tank;
	factory.Object = nullptr;
	Check("idle factories", house->CanBuild(&tank, true, true) == notNow);
	factory.Object = &product;
	set(house->OwnedUnitTypes, 4, 5);
	Check("over the limit a vehicle in production still passes", house->CanBuild(&tank, true, true) == yes);

	// A limit of zero or below: what the factories ever made, against
	// its magnitude; the owned count (5) no longer matters.
	tank.BuildLimit = -2;
	set(house->FactoryProducedUnitTypes, 4, 1);
	Check("limit -2, one made", house->CanBuild(&tank, true, false) == yes);
	set(house->FactoryProducedUnitTypes, 4, 2);
	Check("limit -2, two made: never again", house->CanBuild(&tank, true, true) == no);
	tank.BuildLimit = 0;
	set(house->FactoryProducedUnitTypes, 4, 0);
	Check("limit 0: never", house->CanBuild(&tank, true, false) == no);
	tank.BuildLimit = std::numeric_limits<int>::min();
	Check("the lowest limit is its own magnitude: never", house->CanBuild(&tank, true, false) == no);

	// A building and an aircraft under their own counters.
	open(barracks);
	barracks.BuildLimit = 1;
	set(house->OwnedUnitTypes, 1, 9);
	set(house->OwnedAircraftTypes, 1, 9);
	Check("a building: none owned", house->CanBuild(&barracks, true, false) == yes);
	set(house->OwnedBuildingTypes, 1, 1);
	Check("a building at its limit", house->CanBuild(&barracks, true, false) == notNow);
	barracks.BuildLimit = -1;
	set(house->FactoryProducedUnitTypes, 1, 9);
	Check("a building, limit -1, none made", house->CanBuild(&barracks, true, false) == yes);
	set(house->FactoryProducedBuildingTypes, 1, 1);
	Check("a building, limit -1, one made", house->CanBuild(&barracks, true, false) == no);
	set(house->FactoryProducedUnitTypes, 1, 0);

	AircraftTypeClass jet;
	open(jet);
	jet.ArrayIndex = 2;
	jet.BuildLimit = 1;
	set(house->OwnedUnitTypes, 2, 9);
	set(house->OwnedBuildingTypes, 2, 9);
	Check("an aircraft: none owned", house->CanBuild(&jet, true, false) == yes);
	set(house->OwnedAircraftTypes, 2, 1);
	Check("an aircraft at its limit", house->CanBuild(&jet, true, false) == notNow);
	jet.BuildLimit = -1;
	Check("an aircraft, limit -1, none made", house->CanBuild(&jet, true, false) == yes);
	set(house->FactoryProducedAircraftTypes, 2, 1);
	Check("an aircraft, limit -1, one made", house->CanBuild(&jet, true, false) == no);
	set(house->OwnedUnitTypes, 2, 0);

	// Infantry: the same counts, plus the hijackers sitting in vehicles.
	InfantryTypeClass thief;
	open(thief);
	thief.ArrayIndex = 6;
	thief.BuildLimit = 2;
	set(house->OwnedUnitTypes, 6, 9);
	set(house->OwnedInfantryTypes, 6, 1);
	FakeUnit stolen;
	stolen.Owner = house.get();
	stolen.HijackerInfantryType = 6;
	FakeUnit rivals;
	rivals.Owner = rival.get();
	rivals.HijackerInfantryType = 6;
	FakeUnit plain;
	plain.Owner = house.get();
	plain.HijackerInfantryType = -1;
	UnitClass::Array.AddItem(&rivals);
	UnitClass::Array.AddItem(&stolen);
	UnitClass::Array.AddItem(&plain);
	Check("infantry below its limit; vehicles are not asked", house->CanBuild(&thief, true, false) == yes);
	thief.VehicleThief = true;
	// 1 owned + 1 in its own vehicle = 2, the limit.
	Check("a VehicleThief counts the one in the house's vehicle", house->CanBuild(&thief, true, false) == notNow);
	Check("no factory is training one", house->CanBuild(&thief, true, true) == notNow);
	FakeInfantry trainee;
	trainee.Type = &thief;
	factory.Object = &trainee;
	Check("at the limit with one in training", house->CanBuild(&thief, true, true) == yes);
	set(house->OwnedInfantryTypes, 6, 2);
	// 3 against a limit of 2: unlike the other kinds, infantry over the
	// limit is not helped by production.
	Check("infantry over the limit: not even in training", house->CanBuild(&thief, true, true) == notNow);
	thief.VehicleThief = false;
	Check("without the hijacker it is at the limit again", house->CanBuild(&thief, true, true) == yes);
	thief.BuildLimit = -1;
	Check("infantry, limit -1, none made", house->CanBuild(&thief, true, false) == yes);
	set(house->FactoryProducedInfantryTypes, 6, 1);
	Check("infantry, limit -1, one made", house->CanBuild(&thief, true, false) == no);
	factory.Object = &product;
	UnitClass::Array.RemoveItem(UnitClass::Array.Count - 1);
	UnitClass::Array.RemoveItem(UnitClass::Array.Count - 1);
	UnitClass::Array.RemoveItem(UnitClass::Array.Count - 1);

	// --- The requirements ---

	open(tank);
	set(house->OwnedUnitTypes, 4, 0);
	set(house->FactoryProducedUnitTypes, 4, 0);
	Check("nothing stands against it", house->CanBuild(&tank, false, false) == yes);
	tank.Unbuildable = true;
	Check("Unbuildable", house->CanBuild(&tank, false, false) == no);
	tank.Unbuildable = false;

	tank.TechLevel = -1;
	Check("tech level -1", house->CanBuild(&tank, false, false) == no);
	tank.TechLevel = 2;
	Check("above the house's tech level", house->CanBuild(&tank, false, false) == no);
	house->TechLevel = 2;
	Check("at the house's tech level", house->CanBuild(&tank, false, false) == yes);
	house->TechLevel = 1;
	tank.TechLevel = 1;

	tank.RequiresStolenAlliedTech = true;
	house->Side1TechInfiltrated = true;
	house->Side2TechInfiltrated = true;
	Check("stolen Allied tech wanted", house->CanBuild(&tank, false, false) == no);
	house->Side0TechInfiltrated = true;
	Check("and had", house->CanBuild(&tank, false, false) == yes);
	tank.RequiresStolenSovietTech = true;
	house->Side1TechInfiltrated = false;
	Check("stolen Soviet tech wanted", house->CanBuild(&tank, false, false) == no);
	house->Side1TechInfiltrated = true;
	tank.RequiresStolenThirdTech = true;
	house->Side2TechInfiltrated = false;
	Check("stolen third-side tech wanted", house->CanBuild(&tank, false, false) == no);
	house->Side2TechInfiltrated = true;
	Check("all three had", house->CanBuild(&tank, false, false) == yes);
	tank.RequiresStolenAlliedTech = false;
	tank.RequiresStolenSovietTech = false;
	tank.RequiresStolenThirdTech = false;

	// The country's bit (index 3).
	tank.RequiredHouses = 1u << 3;
	Check("RequiredHouses with the country", house->CanBuild(&tank, false, false) == yes);
	tank.RequiredHouses = 1u << 4;
	Check("RequiredHouses without it", house->CanBuild(&tank, false, false) == no);
	house->InfantryAltOwner = 1u << 4;
	house->AircraftAltOwner = 1u << 4;
	house->BuildingAltOwner = 1u << 4;
	Check("the other kinds' alternate owners do not help a vehicle", house->CanBuild(&tank, false, false) == no);
	house->UnitAltOwner = 1u << 4;
	Check("the vehicles' alternate owner does", house->CanBuild(&tank, false, false) == yes);
	house->UnitAltOwner = 0;
	open(thief);
	thief.RequiredHouses = 1u << 4;
	set(house->OwnedInfantryTypes, 6, 0);
	Check("the infantry's alternate owner, for infantry", house->CanBuild(&thief, false, false) == yes);
	house->InfantryAltOwner = 0;
	Check("and without it", house->CanBuild(&thief, false, false) == no);
	open(jet);
	jet.RequiredHouses = 1u << 4;
	Check("the aircraft's alternate owner", house->CanBuild(&jet, false, false) == yes);
	house->AircraftAltOwner = 0;
	Check("and without it", house->CanBuild(&jet, false, false) == no);
	open(barracks);
	barracks.RequiredHouses = 1u << 4;
	set(house->OwnedBuildingTypes, 1, 0);
	Check("the buildings' alternate owner", house->CanBuild(&barracks, false, false) == yes);
	house->BuildingAltOwner = 0;
	Check("and without it", house->CanBuild(&barracks, false, false) == no);
	open(barracks);
	tank.RequiredHouses = 0;
	Check("no country at all", house->CanBuild(&tank, false, false) == no);
	tank.RequiredHouses = 1u << 3;
	country.ArrayIndex = 35;
	Check("only five bits of the index count: country 35 has bit 3", house->CanBuild(&tank, false, false) == yes);
	country.ArrayIndex = 3;
	tank.RequiredHouses = 0xFFFFFFFFu;

	tank.ForbiddenHouses = 1u << 3;
	Check("ForbiddenHouses with the country", house->CanBuild(&tank, false, false) == no);
	tank.ForbiddenHouses = 1u << 4;
	Check("ForbiddenHouses with another", house->CanBuild(&tank, false, false) == yes);
	tank.ForbiddenHouses = 0;
	Check("no forbidden country", house->CanBuild(&tank, false, false) == yes);
	tank.ForbiddenHouses = 0xFFFFFFFFu;
	Check("every bit set means none", house->CanBuild(&tank, false, false) == yes);

	// Superweapons switched off.
	static SuperWeaponTypeClass nukeType{};
	nukeType.DisableableFromShell = true;
	static SuperClass nuke{};
	nuke.Type = &nukeType;
	house->Supers.AddItem(&nuke); // super 0
	open(silo);
	silo.SuperWeapon = 0;
	Check("superweapons allowed: its building passes", house->CanBuild(&silo, false, false) == yes);
	Unsorted::SWAllowed = false;
	Check("switched off: it does not", house->CanBuild(&silo, false, false) == no);
	rules.BuildTech.AddItem(&silo);
	Check("unless it is one of BuildTech", house->CanBuild(&silo, false, false) == yes);
	rules.BuildTech.RemoveItem(rules.BuildTech.Count - 1);
	nukeType.DisableableFromShell = false;
	Check("or the option does not cover its superweapon", house->CanBuild(&silo, false, false) == yes);
	nukeType.DisableableFromShell = true;
	silo.SuperWeapon = -1;
	Check("a building without one", house->CanBuild(&silo, false, false) == yes);
	silo.SuperWeapon = 0;
	Check("limit only: the option is not asked", house->CanBuild(&silo, true, false) == yes);
	Unsorted::SWAllowed = true;

	// An ordinary prerequisite: the barracks (building type 1).
	tank.Prerequisite.AddItem(1);
	Check("the prerequisite is not there", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveBuildingTypes, 1, 1);
	Check("an active one", house->CanBuild(&tank, false, false) == yes);
	set(house->ActiveBuildingTypes, 1, -1);
	Check("only a count of exactly zero fails", house->CanBuild(&tank, false, false) == yes);
	set(house->ActiveBuildingTypes, 1, 0);

	// A house no human controls is asked neither for prerequisites nor
	// for the limit.
	house->IsHumanPlayer = false;
	house->IsInPlayerControl = true; // counts in a campaign only
	tank.BuildLimit = 0;
	Check("a computer house: prerequisites and limit skipped", house->CanBuild(&tank, false, false) == yes);
	tank.TechLevel = 2;
	Check("but not the tech level", house->CanBuild(&tank, false, false) == no);
	tank.TechLevel = 1;
	Check("limit only: the same house is held to it", house->CanBuild(&tank, true, false) == no);
	tank.BuildLimit = 0x7FFFFFFF;
	SessionClass::Instance.GameMode = 0; // a campaign
	Check("in a campaign the player's house is a human's", house->CanBuild(&tank, false, false) == no);
	house->IsInPlayerControl = false;
	Check("another campaign house is not", house->CanBuild(&tank, false, false) == yes);
	SessionClass::Instance.GameMode = 5;
	house->IsHumanPlayer = true;

	// PrerequisiteOverride and the secret labs set every requirement but
	// Unbuildable aside; the limit stays.
	tank.PrerequisiteOverride.AddItem(3); // the refinery
	tank.TechLevel = -1;
	tank.RequiredHouses = 0;
	tank.ForbiddenHouses = 1u << 3;
	Check("an override that is not there", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveBuildingTypes, 3, 1);
	Check("an active override building", house->CanBuild(&tank, false, false) == yes);
	tank.Unbuildable = true;
	Check("Unbuildable comes before it", house->CanBuild(&tank, false, false) == no);
	tank.Unbuildable = false;
	tank.BuildLimit = 1;
	set(house->OwnedUnitTypes, 4, 1);
	Check("the limit comes after it", house->CanBuild(&tank, false, false) == notNow);
	Check("with the factory making one", house->CanBuild(&tank, false, true) == yes);
	tank.BuildLimit = 0x7FFFFFFF;
	set(house->ActiveBuildingTypes, 3, 0);
	Check("the override gone", house->CanBuild(&tank, false, false) == no);
	BuildingTypeClass labType;
	FakeBuilding emptyLab;
	emptyLab.Type = &labType;
	FakeBuilding lab;
	lab.Type = &labType;
	lab.SecretProduction = &otherTank;
	house->SecretLabs.AddItem(&emptyLab);
	house->SecretLabs.AddItem(&lab);
	Check("secret labs giving something else", house->CanBuild(&tank, false, false) == no);
	lab.SecretProduction = &tank;
	Check("a secret lab giving the type", house->CanBuild(&tank, false, false) == yes);
	house->SecretLabs.RemoveItem(1);
	house->SecretLabs.RemoveItem(0);
	tank.PrerequisiteOverride.RemoveItem(0);
	open(tank);

	// The generic prerequisites: -1 power ... -6 refinery.
	tank.Prerequisite.RemoveItem(0);
	tank.Prerequisite.AddItem(-1);
	rules.PrerequisitePower.AddItem(2);
	rules.PrerequisitePower.AddItem(0);
	Check("no power building", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveBuildingTypes, 0, -1);
	Check("a count below zero is none", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveBuildingTypes, 0, 1);
	Check("any building of the list", house->CanBuild(&tank, false, false) == yes);
	struct Generic
	{
		int Code;
		DynamicVectorClass<int> RulesClass::* List;
	};
	Generic const generics[] = {
		{-2, &RulesClass::PrerequisiteFactory},
		{-3, &RulesClass::PrerequisiteBarracks},
		{-4, &RulesClass::PrerequisiteRadar},
		{-5, &RulesClass::PrerequisiteTech},
		{-6, &RulesClass::PrerequisiteProc},
	};
	bool each = true;
	for (Generic const & generic : generics) {
		tank.Prerequisite.Items[0] = generic.Code;
		each = each && house->CanBuild(&tank, false, false) == no; // its list is empty
		(rules.*generic.List).AddItem(0);
		each = each && house->CanBuild(&tank, false, false) == yes;
		(rules.*generic.List).RemoveItem(0);
		each = each && house->CanBuild(&tank, false, false) == no;
	}
	Check("each code asks its own list", each);

	// The refinery also takes a vehicle of the alternate type.
	UnitTypeClass miner;
	miner.ArrayIndex = 7;
	rules.PrerequisiteProc.AddItem(3);
	rules.PrerequisiteProcAlternate = &miner;
	Check("neither refinery nor miner", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveUnitTypes, 7, 1);
	Check("an active miner stands in for the refinery", house->CanBuild(&tank, false, false) == yes);
	tank.Prerequisite.Items[0] = -5;
	rules.PrerequisiteTech.AddItem(3);
	Check("for the refinery code only", house->CanBuild(&tank, false, false) == no);
	rules.PrerequisiteTech.RemoveItem(0);
	tank.Prerequisite.Items[0] = -6;
	set(house->ActiveUnitTypes, 7, 0);
	set(house->ActiveBuildingTypes, 3, 2);
	Check("the refinery itself", house->CanBuild(&tank, false, false) == yes);
	rules.PrerequisiteProcAlternate = nullptr;
	Check("without an alternate type", house->CanBuild(&tank, false, false) == yes);
	set(house->ActiveBuildingTypes, 3, 0);
	Check("and without the refinery", house->CanBuild(&tank, false, false) == no);
	rules.PrerequisiteProc.RemoveItem(0);

	// A code below -6: the executable reads before the building types
	// there (FIX HousePrerequisiteBelowArray), so only the fix is run:
	// never met.
	if constexpr (Fixes::Enabled) {
		tank.Prerequisite.Items[0] = -7;
		Check("a code below the generic ones (fix)", house->CanBuild(&tank, false, false) == no);
	}

	// Every prerequisite must be met.
	tank.Prerequisite.Items[0] = -1; // power, active
	tank.Prerequisite.AddItem(1);    // the barracks, not active
	Check("the second prerequisite fails", house->CanBuild(&tank, false, false) == no);
	set(house->ActiveBuildingTypes, 1, 1);
	Check("both met", house->CanBuild(&tank, false, false) == yes);
	tank.Prerequisite.RemoveItem(1);

	// An upgrade as prerequisite (building type 2): only the last of the
	// house's buildings that is placed, powered and not being sold is
	// asked whether it carries one.
	tank.Prerequisite.Items[0] = 2;
	set(house->ActiveBuildingTypes, 2, 3); // not asked for an upgrade
	Check("no building to carry the upgrade", house->CanBuild(&tank, false, false) == no);
	FakeBuilding carrier;
	carrier.Type = &power;
	carrier.InLimbo = false;
	carrier.HasPower = true;
	carrier.Upgrades[1] = &plug;
	FakeBuilding last;
	last.Type = &power;
	last.InLimbo = false;
	last.HasPower = true;
	house->Buildings.AddItem(&carrier);
	Check("the only building carries it", house->CanBuild(&tank, false, false) == yes);
	house->Buildings.AddItem(&last);
	Check("only the last building is asked", house->CanBuild(&tank, false, false) == no);
	last.Upgrades[2] = &plug;
	Check("its third slot", house->CanBuild(&tank, false, false) == yes);
	last.Upgrades[2] = &barracks;
	last.Upgrades[0] = &plug;
	Check("its first slot", house->CanBuild(&tank, false, false) == yes);
	last.Upgrades[0] = nullptr;
	last.HasPower = false;
	Check("a building without power is passed over", house->CanBuild(&tank, false, false) == yes);
	last.HasPower = true;
	last.InLimbo = true;
	Check("so is one in limbo", house->CanBuild(&tank, false, false) == yes);
	last.InLimbo = false;
	last.CurrentMission = Mission::Selling;
	Check("and one being sold", house->CanBuild(&tank, false, false) == yes);
	last.CurrentMission = Mission::Guard;
	last.QueuedMission = Mission::Selling;
	Check("or about to be", house->CanBuild(&tank, false, false) == yes);
	last.QueuedMission = Mission::None;
	Check("a guarding building is asked", house->CanBuild(&tank, false, false) == no);
	carrier.HasPower = false;
	last.HasPower = false;
	Check("no building qualifies", house->CanBuild(&tank, false, false) == no);
	house->Buildings.RemoveItem(1);
	house->Buildings.RemoveItem(0);
	Retire(carrier); // the destructor is real (tests/fakes.h)
	Retire(last);

	// Requirements met, then the limit.
	tank.Prerequisite.RemoveItem(0);
	tank.BuildLimit = 1;
	set(house->OwnedUnitTypes, 4, 1);
	Check("requirements met, at the limit", house->CanBuild(&tank, false, false) == notNow);
	Check("and one in production", house->CanBuild(&tank, false, true) == yes);

	house->Supers.RemoveItem(0);
	rules.PrerequisitePower.RemoveItem(1);
	rules.PrerequisitePower.RemoveItem(0);
	Check("the global lists are as they were (but for the two factories still alive)",
		FactoryClass::Array.Count == oldFactories + 2 && UnitClass::Array.Count == oldUnits);
	BuildingTypeClass::ArrayItems = oldItems;
	BuildingTypeClass::ArrayCount = oldCount;
	SessionClass::Instance.GameMode = oldMode;
	Unsorted::SWAllowed = oldAllowed;
	RulesClass::Instance = oldRules;
}

} // namespace

int main()
{
	RulesToTheEnd(); // the overlay types' destructors tell the rules (w12a_typerules.h)
	TestVectorCopy();
	TestSmallSlots();
	TestFirstUsedSlot();
	TestCounter();
	TestSmallGetters();
	TestTakeMoney();
	TestBaseCRC();
	TestHouseCRC();
	TestInWhichLayer();
	TestSetWallOwner();
	TestReleaseLocomotor();
	TestCostMultipliers();
	TestFirstBuildable();
	TestCanBuild();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
