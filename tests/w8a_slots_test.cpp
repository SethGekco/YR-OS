// VERIFIES 0x410260 (AbstractClass::QueryInterface)
// VERIFIES 0x4105E0 (AbstractClass::QueryInterface, entry of the interface at +0x04)
// VERIFIES 0x5139E0 (HouseTypeClass::QueryInterface, entry of the interface at +0x04)
// VERIFIES 0x4F6830 (HouseClass::QueryInterface)
// VERIFIES 0x510A20 (HouseClass::QueryInterface, entry of the interface at +0x04)
// VERIFIES 0x510A50 (HouseClass::QueryInterface, entry of the interface at +0x24)
// VERIFIES 0x510A80 (HouseClass::QueryInterface, entry of the interface at +0x28)
// VERIFIES 0x510AD0 (HouseClass::QueryInterface, entry of the interface at +0x2C)
// VERIFIES 0x414290 (AircraftClass::QueryInterface)
// VERIFIES 0x41C640 (AircraftClass::QueryInterface, entry of the interface at +0x04)
// VERIFIES 0x41C670 (AircraftClass::QueryInterface, entry of the interface at +0x6C0)
// VERIFIES 0x40BC60 (VectorClass<T>::~VectorClass, deleting)
// VERIFIES 0x40BCB0 (DynamicVectorClass<T>::~DynamicVectorClass, deleting)
// VERIFIES 0x49FCE0 (CounterClass::~CounterClass, deleting)
// VERIFIES 0x40B960 (VectorClass<T>::operator==, pointers)
// VERIFIES 0x477C30 (VectorClass<int>::operator==)
// VERIFIES 0x40BA80 (VectorClass<T>::FindItemIndex, pointers)
// VERIFIES 0x477D50 (VectorClass<int>::FindItemIndex)
// VERIFIES 0x40BAC0 (VectorClass<T>::GetItemIndex, pointers)
// VERIFIES 0x40B6D0 (VectorClass<T>::GetItemIndex, DynamicVectorClass's entry)
// VERIFIES 0x477D90 (VectorClass<int>::GetItemIndex)
// VERIFIES 0x40B6F0 (VectorClass<T>::GetItem, pointers)
// VERIFIES 0x477890 (VectorClass<int>::GetItem)
// VERIFIES 0x477C70 (VectorClass<int>::SetCapacity)
// VERIFIES 0x40BAE0 (DynamicVectorClass<T>::SetCapacity, pointers)
// VERIFIES 0x40B6A0 (DynamicVectorClass<T>::Clear, pointers)
// VERIFIES 0x516CA0 (HoverLocomotionClass::Is_Ion_Sensitive)
// VERIFIES 0x516E10 (HoverLocomotionClass::Push)
// The slots the foundation pass of wave 8 declared: QueryInterface down the
// object chain (one object stands for every interface pointer, so each
// thunk is the same call), the four remaining VectorClass slots with the
// destructor, and the two hover slots. Expected values are worked out by
// hand from the pseudocode and the disassembly. What a destructor frees is
// seen through the program's own operator delete (replaced below).
#include "fakes.h"
#include "w12a_typerules.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>
#include <vector>

// Every block goes through malloc and free; the one block a test watches
// is counted when it is freed.
static void * watched = nullptr;
static int watchedFrees = 0;

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && block == watched) {
		++watchedFrees;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(CoordStruct const & left, CoordStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Z == right.Z;
}

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
};

World & TheWorld()
{
	static World world;
	return world;
}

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

// A 512 x 512 map with cells only where the test asks for them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(24)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[static_cast<std::size_t>(Used++)];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const IPersistStreamId{0x00000109u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const IPersistId{0x0000010Cu, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
ClassID const IRTTITypeInfoId{0x170DAC82u, 0x12E4, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
ClassID const IHouseId{0x941582E0u, 0x86DA, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const IPublicHouseId{0xCAACF210u, 0x86E3, 0x11D1, {0xB7, 0x06, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const IConnectionPointContainerId{0xB196B284u, 0xBAB4, 0x101A, {0xB6, 0x9C, 0x00, 0xAA, 0x00, 0x34, 0x1D, 0x07}};
ClassID const IFlyControlId{0x820F501Cu, 0x4F39, 0x11D2, {0x9B, 0x70, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
// One bit off IUnknown's last byte: nobody's.
ClassID const NobodysId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x47}};

long const Ok = 0;
long const NoInterface = static_cast<long>(0x80004002u);
long const NoPointer = static_cast<long>(0x80004003u);

// The reference the function takes goes through the AddRef slot.
template<class Base>
struct Counted : Base
{
	using Base::Base;
	unsigned long OPENYR_SYSTEM_CALL AddRef() override
	{
		++Refs;
		return 1;
	}
	int Refs = 0;
};

void TestAbstractQuery()
{
	Counted<FakeObject> object(AbstractType::Bullet);
	AbstractClass & base = object;
	void * const stale = &failures;
	void * out = stale;

	Check("abstract: no place for the answer", base.QueryInterface(IUnknownId, nullptr) == NoPointer
		&& object.Refs == 0);
	for (ClassID const * const id : {&IUnknownId, &IPersistStreamId, &IPersistId, &IRTTITypeInfoId}) {
		out = stale;
		object.Refs = 0;
		Check("abstract: a known interface answers S_OK", base.QueryInterface(*id, &out) == Ok);
		// IRTTITypeInfo is the interface at +0x04, the others the object.
		void * const expected = id == &IRTTITypeInfoId ? static_cast<void *>(static_cast<IRTTITypeInfo *>(&object))
			: static_cast<void *>(static_cast<AbstractClass *>(&object));
		Check("abstract: the object, with one more reference", out == expected && object.Refs == 1);
	}
	for (ClassID const * const id : {&IHouseId, &IFlyControlId, &NobodysId}) {
		out = stale;
		object.Refs = 0;
		Check("abstract: an unknown interface answers E_NOINTERFACE", base.QueryInterface(*id, &out) == NoInterface);
		Check("abstract: the place is cleared, no reference", out == nullptr && object.Refs == 0);
	}
	Check("abstract: the plain AddRef and Release answer 1", static_cast<FakeObject &>(object).AbstractClass::AddRef() == 1
		&& object.AbstractClass::Release() == 1);
}

void TestHouseTypeQuery()
{
	TheWorld();
	static Counted<HouseTypeClass> country;
	AbstractClass & base = country;
	void * out = &failures;
	Check("house type: no place for the answer", base.QueryInterface(IUnknownId, nullptr) == NoPointer);
	for (ClassID const * const id : {&IUnknownId, &IPersistId, &IPersistStreamId, &IRTTITypeInfoId}) {
		out = &failures;
		country.Refs = 0;
		void * const expected = id == &IRTTITypeInfoId ? static_cast<void *>(static_cast<IRTTITypeInfo *>(&country))
			: static_cast<void *>(static_cast<AbstractClass *>(&country));
		Check("house type: a known interface", base.QueryInterface(*id, &out) == Ok && out == expected
			&& country.Refs == 1);
	}
	out = &failures;
	country.Refs = 0;
	Check("house type: an unknown interface", base.QueryInterface(IHouseId, &out) == NoInterface
		&& out == nullptr && country.Refs == 0);
}

void TestHouseQuery()
{
	TheWorld();
	static Counted<HouseClass> house;
	AbstractClass & base = house;
	void * out = &failures;
	Check("house: no place for the answer", base.QueryInterface(IHouseId, nullptr) == NoPointer && house.Refs == 0);
	for (ClassID const * const id : {&IUnknownId, &IHouseId, &IPublicHouseId, &IConnectionPointContainerId,
			&IPersistId, &IPersistStreamId}) {
		out = &failures;
		house.Refs = 0;
		// The interfaces at +0x24, +0x28 and +0x2C for their ids, the object
		// for the others.
		void * const expected = id == &IHouseId ? static_cast<void *>(static_cast<IHouse *>(&house))
			: id == &IPublicHouseId ? static_cast<void *>(static_cast<IPublicHouse *>(&house))
			: id == &IConnectionPointContainerId ? static_cast<void *>(static_cast<COM::IConnectionPointContainer *>(&house))
			: static_cast<void *>(static_cast<AbstractClass *>(&house));
		Check("house: a known interface", base.QueryInterface(*id, &out) == Ok && out == expected
			&& house.Refs == 1);
	}
	// Quirk of the class: it does not go to AbstractClass, and its own
	// list has no IRTTITypeInfo.
	for (ClassID const * const id : {&IRTTITypeInfoId, &IFlyControlId, &NobodysId}) {
		out = &failures;
		house.Refs = 0;
		Check("house: an unknown interface", base.QueryInterface(*id, &out) == NoInterface
			&& out == nullptr && house.Refs == 0);
	}
	Check("house: the plain AddRef and Release answer 1", house.HouseClass::AddRef() == 1
		&& house.HouseClass::Release() == 1);
}

void TestAircraftQuery()
{
	TheWorld();
	TechnoArrayGuard guard;
	static AircraftTypeClass planeType;
	Counted<FakeAircraft> plane;
	plane.Type = &planeType;
	AbstractClass & base = plane;
	void * out = &failures;

	// What AbstractClass knows is AbstractClass's answer.
	for (ClassID const * const id : {&IUnknownId, &IPersistStreamId, &IPersistId, &IRTTITypeInfoId}) {
		out = &failures;
		plane.Refs = 0;
		void * const expected = id == &IRTTITypeInfoId ? static_cast<void *>(static_cast<IRTTITypeInfo *>(&plane))
			: static_cast<void *>(static_cast<AbstractClass *>(&plane));
		Check("aircraft: the base's interfaces", base.QueryInterface(*id, &out) == Ok && out == expected
			&& plane.Refs == 1);
	}
	// Its own interface.
	out = &failures;
	plane.Refs = 0;
	Check("aircraft: IFlyControl, the interface at +0x6C0", base.QueryInterface(IFlyControlId, &out) == Ok
		&& out == static_cast<IFlyControl *>(&plane) && plane.Refs == 1);
	// Quirk: an id nobody knows still counts a reference and answers S_OK,
	// with the place cleared.
	for (ClassID const * const id : {&IHouseId, &NobodysId}) {
		out = &failures;
		plane.Refs = 0;
		Check("aircraft: an unknown interface answers S_OK", base.QueryInterface(*id, &out) == Ok);
		Check("aircraft: with a null answer and a reference", out == nullptr && plane.Refs == 1);
	}
	// The same quirk without a place: the base's E_POINTER is lost.
	plane.Refs = 0;
	Check("aircraft: no place, a base interface: S_OK and a reference", base.QueryInterface(IUnknownId, nullptr) == Ok
		&& plane.Refs == 1);
	// No place for IFlyControl: the original writes through the null
	// pointer; E_POINTER here.
	plane.Refs = 0;
	Check("aircraft: no place for IFlyControl", base.QueryInterface(IFlyControlId, nullptr) == NoPointer
		&& plane.Refs == 0);
}

void TestVectorDestructors()
{
	// Storage of its own is freed with the vector.
	{
		VectorClass<int> * const vector = new VectorClass<int>(4);
		watched = vector->Items;
		watchedFrees = 0;
		Check("vector: owns its block", vector->Items != nullptr && vector->IsAllocated && vector->Capacity == 4);
		delete vector;
		Check("vector destructor: the block is freed once", watchedFrees == 1);
	}
	// A caller's block is not.
	{
		int * const block = static_cast<int *>(::operator new(3 * sizeof(int)));
		VectorClass<int> * const vector = new VectorClass<int>(3, block);
		watched = block;
		watchedFrees = 0;
		Check("vector: uses the caller's block", vector->Items == block && !vector->IsAllocated);
		delete vector;
		Check("vector destructor: a caller's block is kept", watchedFrees == 0);
		::operator delete(block);
		Check("vector destructor: (the test frees it)", watchedFrees == 1);
	}
	// An empty vector frees nothing.
	{
		VectorClass<int> * const vector = new VectorClass<int>();
		watched = nullptr;
		watchedFrees = 0;
		delete vector;
		Check("vector destructor: nothing to free", watchedFrees == 0);
	}
	// The derived classes have nothing of their own to do.
	{
		DynamicVectorClass<int *> * const vector = new DynamicVectorClass<int *>();
		int value = 0;
		vector->AddItem(&value);
		watched = vector->Items;
		watchedFrees = 0;
		Check("dynamic vector: grew by its increment", vector->Capacity == 10 && vector->Count == 1);
		VectorClass<int *> * const base = vector;
		delete base; // slot 0
		Check("dynamic vector destructor: the block is freed once", watchedFrees == 1);
	}
	{
		CounterClass * const counter = new CounterClass();
		Check("counter: a count that was never set", counter->GetItemCount(3) == 0 && counter->Capacity == 13);
		watched = counter->Items;
		watchedFrees = 0;
		VectorClass<int> * const base = counter;
		delete base; // slot 0
		Check("counter destructor: the block is freed once", watchedFrees == 1);
	}
	watched = nullptr;
}

void TestVectorSlots()
{
	// Slot 1, for int and for pointers.
	{
		VectorClass<int> left(3);
		VectorClass<int> right(3);
		VectorClass<int> longer(4);
		for (int i = 0; i < 3; ++i) {
			left.Items[i] = 10 + i;
			right.Items[i] = 10 + i;
			longer.Items[i] = 10 + i;
		}
		longer.Items[3] = 13;
		Check("==: the same capacity and items", left == right && right == left);
		Check("==: a longer vector is different", !(left == longer) && !(longer == left));
		right.Items[2] = 99;
		Check("==: the last item differs", !(left == right));
		VectorClass<int> none;
		VectorClass<int> nothing;
		Check("==: two empty vectors", none == nothing);
		Check("==: empty against filled", !(none == left));

		// A DynamicVectorClass's Count is not looked at.
		DynamicVectorClass<int> counted;
		DynamicVectorClass<int> other;
		counted.SetCapacity(2);
		other.SetCapacity(2);
		counted.Items[0] = other.Items[0] = 1;
		counted.Items[1] = other.Items[1] = 2;
		counted.Count = 2;
		other.Count = 0;
		VectorClass<int> const & base = counted;
		Check("==: the whole capacity, whatever the Count", base == other);
		other.Items[1] = 3;
		Check("==: an item past the Count differs", !(base == other));
	}
	{
		int a = 0;
		int b = 0;
		VectorClass<int *> left(2);
		VectorClass<int *> right(2);
		left.Items[0] = right.Items[0] = &a;
		left.Items[1] = right.Items[1] = &b;
		Check("== of pointers: the same", left == right);
		right.Items[0] = &b;
		Check("== of pointers: different", !(left == right));
	}

	// Slots 4, 5 and 6 of VectorClass<int>.
	{
		VectorClass<int> vector(4);
		vector.Items[0] = 5;
		vector.Items[1] = 7;
		vector.Items[2] = 5;
		vector.Items[3] = 9;
		Check("find: the first equal item", vector.FindItemIndex(5) == 0 && vector.FindItemIndex(7) == 1
			&& vector.FindItemIndex(9) == 3);
		Check("find: not there", vector.FindItemIndex(6) == -1);
		Check("index of an item", vector.GetItemIndex(&vector.Items[0]) == 0 && vector.GetItemIndex(&vector.Items[3]) == 3);
		Check("item at an index", vector.GetItem(1) == 7 && vector.GetItem(3) == 9);
		// Quirk: a vector that is not initialized answers 0 to both.
		vector.IsInitialized = false;
		Check("find: 0 when not initialized", vector.FindItemIndex(9) == 0 && vector.FindItemIndex(6) == 0);
		Check("index: 0 when not initialized", vector.GetItemIndex(&vector.Items[3]) == 0);
		Check("item: read all the same", vector.GetItem(3) == 9);
		vector.IsInitialized = true;
	}
	// The same for pointers.
	{
		int a = 0;
		int b = 0;
		int c = 0;
		VectorClass<int *> vector(3);
		vector.Items[0] = &a;
		vector.Items[1] = &b;
		vector.Items[2] = &b;
		Check("find a pointer", vector.FindItemIndex(&b) == 1 && vector.FindItemIndex(&a) == 0
			&& vector.FindItemIndex(&c) == -1);
		Check("index of a pointer", vector.GetItemIndex(&vector.Items[2]) == 2);
		Check("pointer at an index", vector.GetItem(0) == &a && vector.GetItem(2) == &b);
		vector.IsInitialized = false;
		Check("find a pointer: 0 when not initialized", vector.FindItemIndex(&c) == 0);
		Check("index of a pointer: 0 when not initialized", vector.GetItemIndex(&vector.Items[2]) == 0);
		vector.IsInitialized = true;
	}
	// A DynamicVectorClass has VectorClass's slots 5 and 6, and a slot 4 of
	// its own that stops at the Count.
	{
		int a = 0;
		int b = 0;
		DynamicVectorClass<int *> vector;
		vector.SetCapacity(4);
		vector.Items[0] = &a;
		vector.Items[1] = &b;
		vector.Items[2] = &b;
		vector.Items[3] = &a;
		vector.Count = 1;
		VectorClass<int *> const & base = vector;
		Check("dynamic: index of an item past the Count", base.GetItemIndex(&vector.Items[3]) == 3);
		Check("dynamic: item past the Count", base.GetItem(2) == &b);
		Check("dynamic: find stops at the Count", base.FindItemIndex(&b) == -1 && base.FindItemIndex(&a) == 0);
		Check("dynamic: the base's find goes through the capacity", vector.VectorClass<int *>::FindItemIndex(&b) == 1);
		vector.IsInitialized = false;
		Check("dynamic: index 0 when not initialized", base.GetItemIndex(&vector.Items[3]) == 0);
		vector.IsInitialized = true;

		// Slot 2: the items that fit are kept, the Count is cut.
		vector.Count = 4;
		Check("dynamic: shrinking", vector.SetCapacity(2) && vector.Capacity == 2 && vector.Count == 2
			&& vector.Items[0] == &a && vector.Items[1] == &b && vector.IsAllocated);
		int * block[3] = {nullptr, nullptr, nullptr};
		Check("dynamic: onto a caller's block", vector.SetCapacity(3, block) && vector.Items == block
			&& !vector.IsAllocated && vector.Capacity == 3 && vector.Count == 2 && block[0] == &a && block[1] == &b);
		// Slot 3: the Count goes, the caller's block stays pointed at.
		vector.Clear();
		Check("dynamic: Clear", vector.Count == 0 && vector.Capacity == 0 && vector.Items == block
			&& !vector.IsAllocated);
		Check("dynamic: a capacity of 0 is Clear", vector.SetCapacity(4) && vector.SetCapacity(0)
			&& vector.Capacity == 0 && vector.Items == nullptr && vector.Count == 0);
	}
	// VectorClass<int>'s slot 2.
	{
		VectorClass<int> vector(2);
		vector.Items[0] = 3;
		vector.Items[1] = 4;
		Check("int vector: growing keeps the items", vector.SetCapacity(5) && vector.Capacity == 5
			&& vector.Items[0] == 3 && vector.Items[1] == 4 && vector.IsAllocated && vector.IsInitialized);
		Check("int vector: shrinking keeps what fits", vector.SetCapacity(1) && vector.Capacity == 1
			&& vector.Items[0] == 3);
		int block[2] = {0, 0};
		Check("int vector: onto a caller's block", vector.SetCapacity(2, block) && vector.Items == block
			&& !vector.IsAllocated && block[0] == 3 && vector.Capacity == 2);
		Check("int vector: a capacity of 0 is Clear", vector.SetCapacity(0) && vector.Capacity == 0
			&& vector.Items == block && !vector.IsAllocated);
	}
}

// A craft that says whether the cell it is pushed to is taken, and records
// the occupation bits it is told to set.
// (The hover locomotor's Link_To_Object reads the linked object's type
// for its rate of turn: the owner has one.)
class PushedFoot : public FakeFoot
{
public:
	PushedFoot()
	{
		static UnitTypeClass type;
		TypePtr = &type;
	}
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		++Asked;
		AskedCell = destination;
		AskedFacing = static_cast<int>(facing);
		AskedLevel = level;
		AskedSource = source;
		AskedAlt = alt;
		return Occupied;
	}
	void MarkAllOccupationBits(CoordStruct const & coords) override
	{
		++MarkedBits;
		LastMarkedBits = coords;
	}
	int Occupied = 0;
	mutable int Asked = 0;
	mutable CellClass * AskedCell = nullptr;
	mutable int AskedFacing = 0;
	mutable int AskedLevel = 0;
	mutable CellClass * AskedSource = nullptr;
	mutable bool AskedAlt = false;
	int MarkedBits = 0;
	CoordStruct LastMarkedBits{};
};

void TestHoverIonSensitive()
{
	TheWorld();
	TechnoArrayGuard guard;
	static BuildingTypeClass factoryType;
	static BuildingTypeClass plainType;
	factoryType.WeaponsFactory = true;
	plainType.WeaponsFactory = false;
	bool const savedActive = Game::IsActive;
	Game::IsActive = true;
	Board board;

	FakeBuilding factory;
	factory.Type = &factoryType;
	factory.Location = CoordStruct{10 * 256, 10 * 256, 0};
	FakeBuilding plain;
	plain.Type = &plainType;
	plain.Location = CoordStruct{10 * 256, 10 * 256, 0};

	PushedFoot owner;
	FakeHover hover;
	hover.Link_To_Object(&owner);
	owner.Location = CoordStruct{40 * 256 + 128, 40 * 256 + 128, 0};
	board.At(40, 40);

	// Nothing near: sensitive.
	Check("ion: in the open", hover.Is_Ion_Sensitive());
	// In contact with a war factory: not.
	owner.RadioLinks.Items[0] = &factory;
	Check("ion: linked to a war factory", !hover.Is_Ion_Sensitive());
	// Another building, or something that is no building, does not help.
	owner.RadioLinks.Items[0] = &plain;
	Check("ion: linked to another building", hover.Is_Ion_Sensitive());
	FakeTechno truck(AbstractType::Unit);
	owner.RadioLinks.Items[0] = &truck;
	Check("ion: linked to a unit", hover.Is_Ion_Sensitive());
	owner.RadioLinks.Items[0] = nullptr;

	// Inside a war factory's foundation: the row below the building's own
	// cell, columns 0, 2 and 3 (quirk: not column 1).
	struct Case
	{
		int X;
		int Y;
		bool Sensitive;
	};
	Case const cases[] = {
		{10, 11, false}, {12, 11, false}, {13, 11, false},
		{11, 11, true}, {14, 11, true}, {9, 11, true},
		{10, 10, true}, {12, 10, true}, {10, 12, true}, {13, 12, true},
	};
	for (Case const & one : cases) {
		CellClass & cell = board.At(one.X, one.Y);
		cell.FirstObject = &factory;
		// Anywhere in the cell: the lepton part is dropped.
		owner.Location = CoordStruct{one.X * 256 + 255, one.Y * 256 + 1, 0};
		Check("ion: over a war factory's cells", hover.Is_Ion_Sensitive() == one.Sensitive);
		cell.FirstObject = &plain;
		Check("ion: over another building's cells", hover.Is_Ion_Sensitive());
		cell.FirstObject = nullptr;
	}
	// The link is looked at first.
	CellClass & door = board.At(10, 11);
	door.FirstObject = &factory;
	owner.Location = CoordStruct{10 * 256, 11 * 256, 0};
	owner.RadioLinks.Items[0] = &plain;
	Check("ion: another link, but in the factory", !hover.Is_Ion_Sensitive());
	owner.RadioLinks.Items[0] = nullptr;
	door.FirstObject = nullptr;

	Game::IsActive = savedActive;
}

void TestHoverPush()
{
	TheWorld();
	TechnoArrayGuard guard;
	Board board;
	int const savedLevelCopy = InitialValues::g_a8f1c0;
	int const savedBridgeCopy = InitialValues::g_a8f1b4;
	int const savedLevelHeight = Unsorted::LevelHeight;
	InitialValues::g_a8f1c0 = 104;
	InitialValues::g_a8f1b4 = 416;
	Unsorted::LevelHeight = 104;

	PushedFoot owner;
	FakeHover hover;
	hover.Link_To_Object(&owner);
	owner.Location = CoordStruct{20 * 256 + 128, 30 * 256 + 128, 0};
	owner.PathDirections[0] = 3;

	// Unpowered on the ground: no push, nobody asked.
	hover.Powered = false;
	Check("push: unpowered", !hover.Push(DirStruct{0, 0}) && owner.Asked == 0 && !hover.unknown_bool_70);
	hover.Powered = true;
	// Pushed already.
	hover.unknown_bool_70 = true;
	Check("push: once is enough", !hover.Push(DirStruct{0, 0}) && owner.Asked == 0);
	hover.unknown_bool_70 = false;

	// The neighbour is taken: no push. Direction 0 is north (0, -1); the
	// cell is asked about with facing -1, level -1, no source, the flag set.
	CellClass & north = board.At(20, 29);
	owner.Occupied = 1;
	Check("push: the neighbour is taken", !hover.Push(DirStruct{0, 0}) && !hover.unknown_bool_70 && hover.Moves == 0);
	Check("push: the neighbour is asked about", owner.Asked == 1 && owner.AskedCell == &north
		&& owner.AskedFacing == -1 && owner.AskedLevel == -1 && owner.AskedSource == nullptr && owner.AskedAlt);
	owner.Occupied = 0;

	// The direction as one of eight, rounded to the nearest: the top four
	// bits, plus one, halved.
	struct Turn
	{
		unsigned short Raw;
		int X;
		int Y;
	};
	Turn const turns[] = {
		{0x0000, 20, 29}, {0x0FFF, 20, 29}, {0x1000, 21, 29}, {0x2000, 21, 29}, {0x2FFF, 21, 29},
		{0x3000, 21, 30}, {0x4000, 21, 30}, {0x6000, 21, 31}, {0x8000, 20, 31}, {0xA000, 19, 31},
		{0xC000, 19, 30}, {0xE000, 19, 29}, {0xEFFF, 19, 29}, {0xF000, 20, 29}, {0xFFFF, 20, 29},
	};
	for (Turn const & turn : turns) {
		CellClass & there = board.At(turn.X, turn.Y);
		hover.unknown_bool_70 = false;
		hover.Moves = 0;
		owner.Asked = 0;
		// Standing still: the craft is sent to the middle of the cell, on
		// the ground.
		Check("push: a free neighbour", hover.Push(DirStruct{turn.Raw, 0}));
		Check("push: the cell in that direction", owner.Asked == 1 && owner.AskedCell == &there);
		Check("push: sent to its middle", hover.Moves == 1
			&& Same(hover.MovedTo, CoordStruct{turn.X * 256 + 128, turn.Y * 256 + 128, 0}));
		Check("push: remembered", hover.unknown_bool_70);
	}
	Check("push: standing still, the path and the bits are left alone", owner.PathDirections[0] == 3
		&& owner.MarkedBits == 0 && owner.Unmarks == 0 && Same(hover.HeadToCoord, CoordStruct{0, 0, 0}));

	// Moving (a destination, no cell headed to yet): the path is dropped
	// and the craft heads to the cell, at its ground; nothing to unmark.
	CellClass & east = board.At(21, 30);
	east.Level = 2; // 2 * 104 = 208
	hover.unknown_bool_70 = false;
	hover.Moves = 0;
	hover.MovingDestination = CoordStruct{5000, 5000, 0};
	Check("push: on the move", hover.Push(DirStruct{0x4000, 0}) && hover.Moves == 0 && hover.unknown_bool_70);
	Check("push: the path is dropped", owner.PathDirections[0] == -1);
	Check("push: heads to the cell at its ground", Same(hover.HeadToCoord, CoordStruct{21 * 256 + 128, 30 * 256 + 128, 208}));
	Check("push: the new cell is marked, nothing unmarked", owner.MarkedBits == 1 && owner.Unmarks == 0
		&& Same(owner.LastMarkedBits, CoordStruct{21 * 256 + 128, 30 * 256 + 128, 208}));

	// Heading somewhere already: that cell's bits are cleared first.
	hover.unknown_bool_70 = false;
	hover.HeadToCoord = CoordStruct{7, 8, 9};
	Check("push: heading elsewhere", hover.Push(DirStruct{0x4000, 0}));
	Check("push: the old cell is unmarked", owner.Unmarks == 1 && Same(owner.LastUnmarked, CoordStruct{7, 8, 9})
		&& owner.MarkedBits == 2);

	// Three levels or more above that ground: on the bridge there.
	hover.unknown_bool_70 = false;
	owner.Location.Z = 208 + 3 * 104 - 1;
	hover.Push(DirStruct{0x4000, 0});
	Check("push: just under three levels up stays on the ground", hover.HeadToCoord.Z == 208);
	hover.unknown_bool_70 = false;
	owner.Location.Z = 208 + 3 * 104;
	hover.Push(DirStruct{0x4000, 0});
	Check("push: three levels up is on the bridge", hover.HeadToCoord.Z == 208 + 416
		&& Same(owner.LastMarkedBits, CoordStruct{21 * 256 + 128, 30 * 256 + 128, 624}));

	// Unpowered in the air still counts as powered (slot 24).
	hover.unknown_bool_70 = false;
	hover.Powered = false;
	owner.Height = 1;
	Check("push: unpowered in the air", hover.Push(DirStruct{0x4000, 0}));

	InitialValues::g_a8f1c0 = savedLevelCopy;
	InitialValues::g_a8f1b4 = savedBridgeCopy;
	Unsorted::LevelHeight = savedLevelHeight;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestAbstractQuery();
	TestHouseTypeQuery();
	TestHouseQuery();
	TestAircraftQuery();
	TestVectorDestructors();
	TestVectorSlots();
	TestHoverIonSensitive();
	TestHoverPush();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures;
}
