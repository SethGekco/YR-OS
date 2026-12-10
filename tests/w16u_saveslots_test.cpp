// The Save and Load slots of SmudgeTypeClass, ParticleSystemTypeClass,
// WaypointPathClass, ParticleSystemClass, TiberiumClass and UnitClass
// (wave 16b, upper range), with WaypointPathClass's other slots and
// UnitClass's PointerExpired and ComputeCRC, on the wave 10a ground. Each
// Save is read back by its Load through the in-memory stream of
// tests/w15u_memstorage.h. Expected values by hand from the disassembly:
// the saved words at their image offsets (4 bytes of id in front, the
// lists after the image), the swizzle requests in the order the Loads hand
// pointers over, the failing reads and writes answered as each body
// checks them, and the CRCs from a CRCEngine fed the same values in the
// disassembly's order.
// VERIFIES 0x6B5850
// VERIFIES 0x6B58B0
// VERIFIES 0x6447E0
// VERIFIES 0x644830
// VERIFIES 0x763C70
// VERIFIES 0x763D90
// VERIFIES 0x763C00
// VERIFIES 0x763C30
// VERIFIES 0x763E00
// VERIFIES 0x763E10
// VERIFIES 0x763E20
// VERIFIES 0x62FF20
// VERIFIES 0x630090
// VERIFIES 0x721E80
// VERIFIES 0x7220D0
// VERIFIES 0x744470
// VERIFIES 0x744600
// VERIFIES 0x7446E0
// VERIFIES 0x744640
#include "w10a_world.h"
#include "w15u_memstorage.h"

#include "ebolt/ebolt.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "map/waypointpathclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "smudge/smudgetypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "types/tiberiumclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fixes.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <vector>

namespace {

using W10a::Check;

W10a::World * world = nullptr;

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

unsigned IdOf(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// A stream of the in-memory compound file over `Bytes`, from the start.
struct Tape
{
	std::vector<unsigned char> Bytes;
	int Live = 0;
	int Commits = 0;
	W15uStorage::MemoryStream * Open() { return new W15uStorage::MemoryStream(Bytes, Live, Commits); }
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
};

// Saves `object` onto a fresh tape; the answer.
template<class T>
long SaveTo(T & object, Tape & tape)
{
	W15uStorage::MemoryStream * const out = tape.Open();
	long const result = object.Save(out, 0);
	out->Release();
	return result;
}

template<class T>
long LoadFrom(T & object, Tape & tape)
{
	W15uStorage::MemoryStream * const in = tape.Open();
	long const result = object.Load(in);
	in->Release();
	return result;
}

// A stream whose reads and writes fail once `Left` bytes have moved.
struct Failing : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (count > Left) {
			return static_cast<long>(0x80030003u);
		}
		Left -= count;
		std::size_t const take = count < Source.size() - Position ? count : Source.size() - Position;
		std::memcpy(buffer, Source.data() + Position, take);
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const *, unsigned long count, unsigned long * written) override
	{
		if (count > Left) {
			return static_cast<long>(0x80004005u);
		}
		Left -= count;
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned long Left = 0;
	std::vector<unsigned char> Source;
	std::size_t Position = 0;
};

long const ReadFault = static_cast<long>(0x80030003u);
long const WriteFault = static_cast<long>(0x80004005u);

std::vector<unsigned> Requests()
{
	std::vector<unsigned> ids;
	auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void ClearSwizzles()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

unsigned Bits(float value)
{
	return std::bit_cast<std::uint32_t>(value);
}

unsigned Low(double value)
{
	return static_cast<unsigned>(std::bit_cast<std::uint64_t>(value));
}

void TestSmudgeType()
{
	SmudgeTypeClass source;
	source.ArrayIndex = 7;
	source.Width = 2;
	source.Height = 3;
	source.Burn = true;
	Tape tape;
	Check("smudge type save: 0", SaveTo(source, tape) == 0);
	Check("smudge type save: the id and 0x2A4 bytes of image", tape.Bytes.size() == 4 + 0x2A4
		&& tape.Word(0) == IdOf(&source));
	Check("smudge type save: its words", tape.Bytes.size() == 4 + 0x2A4 && tape.Word(4 + 0x294) == 7
		&& tape.Word(4 + 0x298) == 2 && tape.Word(4 + 0x29C) == 3 && tape.Bytes[4 + 0x2A0] == 0
		&& tape.Bytes[4 + 0x2A1] == 1);
	SmudgeTypeClass loaded;
	loaded.Crater = true;
	Check("smudge type load: 0", LoadFrom(loaded, tape) == 0);
	Check("smudge type load: the fields back", loaded.ArrayIndex == 7 && loaded.Width == 2 && loaded.Height == 3
		&& !loaded.Crater && loaded.Burn);
	ClearSwizzles();

	Failing reader;
	Check("smudge type load: a failed read answers its HRESULT", loaded.Load(&reader) == ReadFault);
	Failing writer;
	Check("smudge type save: a failed write answers its HRESULT", source.Save(&writer, 0) == WriteFault);
	ClearSwizzles();
}

void TestParticleSystemType()
{
	ParticleSystemTypeClass source;
	source.HoldsWhat = 3;
	source.Spawns = true;
	source.SpawnFrames = 4;
	source.Slowdown = 0.5f;
	source.ParticleCap = 50;
	source.SpawnCutoff = 1.5f;
	source.BehavesLike = 2;
	source.Lifetime = 60;
	source.SpawnDirection[2] = -1.0f;
	source.ParticlesPerCoord = 0.25;
	source.SpiralRadius = 25.0;
	source.SpawnSparkPercentage = 0.75;
	source.LightSize = 9;
	source.LaserColor = ColorStruct{1, 2, 3};
	source.OneFrameLight = true;
	Tape tape;
	Check("particle system type save: 0", SaveTo(source, tape) == 0);
	Check("particle system type save: the id and 0x310 bytes", tape.Bytes.size() == 4 + 0x310);
	Check("particle system type save: its words", tape.Bytes.size() == 4 + 0x310 && tape.Word(4 + 0x294) == 3
		&& tape.Bytes[4 + 0x298] == 1 && tape.Word(4 + 0x29C) == 4 && tape.Word(4 + 0x2A0) == Bits(0.5f)
		&& tape.Word(4 + 0x2A4) == 50 && tape.Word(4 + 0x2AC) == Bits(1.5f) && tape.Word(4 + 0x2B4) == 2
		&& tape.Word(4 + 0x2B8) == 60 && tape.Word(4 + 0x2C4) == Bits(-1.0f) && tape.Word(4 + 0x2C8) == Low(0.25)
		&& tape.Word(4 + 0x2DC) == 0x40390000u && tape.Word(4 + 0x2FC) == 0x3FE80000u && tape.Word(4 + 0x304) == 9
		&& tape.Bytes[4 + 0x308] == 1 && tape.Bytes[4 + 0x30A] == 3 && tape.Bytes[4 + 0x30B] == 0
		&& tape.Bytes[4 + 0x30C] == 1);
	ParticleSystemTypeClass loaded;
	Check("particle system type load: 0", LoadFrom(loaded, tape) == 0);
	Check("particle system type load: the fields back", loaded.HoldsWhat == 3 && loaded.Spawns
		&& loaded.SpawnFrames == 4 && loaded.Slowdown == 0.5f && loaded.ParticleCap == 50
		&& loaded.SpawnCutoff == 1.5f && loaded.BehavesLike == 2 && loaded.Lifetime == 60
		&& loaded.SpawnDirection[2] == -1.0f && loaded.ParticlesPerCoord == 0.25 && loaded.SpiralRadius == 25.0
		&& loaded.SpawnSparkPercentage == 0.75 && loaded.LightSize == 9 && loaded.LaserColor.G == 2
		&& !loaded.Laser && loaded.OneFrameLight);
	ClearSwizzles();

	// Both answers are 0 whatever happened.
	Failing reader;
	Check("particle system type load: a failed read still answers 0", loaded.Load(&reader) == 0);
	Failing writer;
	Check("particle system type save: a failed write still answers 0", source.Save(&writer, 0) == 0);
	ClearSwizzles();
}

// Records the objects announced on the waypoint list.
struct Listener : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		Heard = object;
		Removed = removed;
	}
	AbstractClass * Heard = nullptr;
	bool Removed = false;
};

void TestWaypointPath()
{
	WaypointPathClass path(-1); // a slot outside 0..11: not in Array
	ClassID id{};
	unsigned char const tail[8] = {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5};
	Check("waypoint path class id: E_POINTER", path.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	Check("waypoint path class id", path.GetClassID(&id) == 0 && id.Data1 == 0xF73125BAu && id.Data2 == 0x1054
		&& id.Data3 == 0x11D2 && std::memcmp(id.Data4, tail, 8) == 0);
	Check("waypoint path: 0x40 bytes, kind 51", path.Size() == 0x40 && static_cast<int>(path.WhatAmI()) == 51);

	path.CurrentWaypointIndex = 2;
	path.Waypoints.AddItem(WaypointClass{256, 512, 7});
	path.Waypoints.AddItem(WaypointClass{-1, 3, 0});
	path.Waypoints.AddItem(WaypointClass{9, 9, 9});
	CRCEngine got;
	path.ComputeCRC(got);
	CRCEngine expected;
	path.AbstractClass::ComputeCRC(expected);
	expected(2);
	expected(3);
	Check("waypoint path crc: the index and the count", got() == expected());

	Tape tape;
	Check("waypoint path save: 0", SaveTo(path, tape) == 0);
	std::size_t const after = 4 + 0x40;
	Check("waypoint path save: the image, the count, three waypoints", tape.Bytes.size() == after + 4 + 36);
	Check("waypoint path save: the words", tape.Bytes.size() == after + 40 && tape.Word(4 + 0x24) == 2
		&& tape.Word(4 + 0x38) == 3 && tape.Word(4 + 0x3C) == 10 && tape.Word(after) == 3
		&& tape.Word(after + 4) == 256 && tape.Word(after + 8) == 512 && tape.Word(after + 12) == 7
		&& tape.Word(after + 16) == 0xFFFFFFFFu && tape.Word(after + 36) == 9);

	WaypointPathClass loaded(-1);
	loaded.Waypoints.AddItem(WaypointClass{1, 1, 1});
	loaded.Waypoints.CapacityIncrement = 3;
	Check("waypoint path load: 0", LoadFrom(loaded, tape) == 0);
	Check("waypoint path load: the index and the waypoints anew", loaded.CurrentWaypointIndex == 2
		&& loaded.Waypoints.Count == 3 && loaded.Waypoints.CapacityIncrement == 10
		&& loaded.Waypoints.Items[0] == (WaypointClass{256, 512, 7}) && loaded.Waypoints.Items[2] == (WaypointClass{9, 9, 9}));
	ClearSwizzles();

	// Each read is checked: a failure at the count leaves the vector, one at
	// the second waypoint keeps the first.
	Failing atCount;
	atCount.Source = tape.Bytes;
	atCount.Left = static_cast<unsigned long>(after);
	Check("waypoint path load: a failed count answers its HRESULT", loaded.Load(&atCount) == ReadFault
		&& loaded.Waypoints.Count == 3);
	ClearSwizzles();
	Failing atSecond;
	atSecond.Source = tape.Bytes;
	atSecond.Left = static_cast<unsigned long>(after + 4 + 12);
	Check("waypoint path load: a failed waypoint answers its HRESULT", loaded.Load(&atSecond) == ReadFault
		&& loaded.Waypoints.Count == 1 && loaded.Waypoints.Items[0].X == 256);
	ClearSwizzles();
	Failing writer;
	writer.Left = static_cast<unsigned long>(after + 4 + 12);
	Check("waypoint path save: a failed write answers its HRESULT", path.Save(&writer, 0) == WriteFault);
	Failing empty;
	empty.Left = static_cast<unsigned long>(after + 4);
	WaypointPathClass none(-1);
	Check("waypoint path save: no waypoints, 0", none.Save(&empty, 0) == 0);

	// The destructor: announced on the waypoint list, out of Array.
	Listener listener;
	auto & heard = PointerExpiredNotification::NotifyInvalidWaypoint.Array;
	heard.AddItem(&listener);
	int const before = WaypointPathClass::Array.Count;
	WaypointPathClass * const doomed = new WaypointPathClass(); // appended to Array
	Check("waypoint path: made into Array", WaypointPathClass::Array.Count == before + 1);
	delete doomed;
	Check("waypoint path destructor: announced, removed", listener.Heard == doomed && listener.Removed);
	Check("waypoint path destructor: out of Array", WaypointPathClass::Array.Count == before
		&& WaypointPathClass::Array.FindItemIndex(doomed) == -1);
	heard.RemoveItem(heard.FindItemIndex(&listener));
}

// ParticleSystemClass keeps Update and DrawIt pure.
struct System : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
};

void TestParticleSystem()
{
	System source;
	source.Type = Fake<ParticleSystemTypeClass>(0xC1);
	source.Owner = Fake<ObjectClass>(0xC2);
	source.Target = Fake<AbstractClass>(0xC3);
	source.OwnerHouse = Fake<HouseClass>(0xC4);
	source.Particles.AddItem(Fake<ParticleClass>(0xD1));
	source.Particles.AddItem(Fake<ParticleClass>(0xD2));
	source.SpawnDistanceToOwner = CoordStruct{4, 5, 6};
	source.TargetCoords = CoordStruct{1, 2, 3};
	source.SpawnFrames = 1.5f;
	source.Lifetime = 9;
	source.SpotlightRadius = 29;
	source.TimeToDie = true;
	Tape tape;
	Check("particle system save: 0", SaveTo(source, tape) == 0);
	std::size_t const after = 4 + 0x100;
	Check("particle system save: the image, the count, two addresses", tape.Bytes.size() == after + 12);
	Check("particle system save: the words", tape.Bytes.size() == after + 12 && tape.Word(4 + 0xAC) == 0xC1
		&& tape.Word(4 + 0xB4) == 5 && tape.Word(4 + 0xCC) == 2 && tape.Word(4 + 0xD0) == 10
		&& tape.Word(4 + 0xDC) == 3 && tape.Word(4 + 0xE0) == 0xC2 && tape.Word(4 + 0xE4) == 0xC3
		&& tape.Word(4 + 0xE8) == Bits(1.5f) && tape.Word(4 + 0xEC) == 9 && tape.Word(4 + 0xF4) == 29
		&& tape.Bytes[4 + 0xF8] == 1 && tape.Word(4 + 0xFC) == 0xC4 && tape.Word(after) == 2
		&& tape.Word(after + 4) == 0xD1 && tape.Word(after + 8) == 0xD2);

	System loaded;
	loaded.Particles.AddItem(Fake<ParticleClass>(0xEE));
	ClearSwizzles();
	Check("particle system load: 0", LoadFrom(loaded, tape) == 0);
	Check("particle system load: the swizzles in order", Requests() == std::vector<unsigned>{0xC1, 0xC3, 0xC2, 0xD1, 0xD2});
	Check("particle system load: the fields back", loaded.Type == nullptr && loaded.Owner == nullptr
		&& loaded.Target == nullptr && loaded.Particles.Count == 2 && loaded.Particles.CapacityIncrement == 10
		&& loaded.SpawnDistanceToOwner.Z == 6 && loaded.TargetCoords.X == 1 && loaded.SpawnFrames == 1.5f
		&& loaded.Lifetime == 9 && loaded.SpotlightRadius == 29 && loaded.TimeToDie);
	// Not swizzled in the executable: the saved word back as the pointer
	// (FIX ParticleLoadStaleOwnerHouse: null).
	Check("particle system load: the owner house's word, not swizzled",
		loaded.OwnerHouse == (Fixes::Enabled ? nullptr : Fake<HouseClass>(0xC4)));
	ClearSwizzles();

	Failing atCount;
	atCount.Source = tape.Bytes;
	atCount.Left = static_cast<unsigned long>(after);
	Check("particle system load: a failed count answers its HRESULT", loaded.Load(&atCount) == ReadFault
		&& loaded.Particles.Count == 0);
	ClearSwizzles();
	Failing atFirst;
	atFirst.Source = tape.Bytes;
	atFirst.Left = static_cast<unsigned long>(after + 4);
	Check("particle system load: a failed address answers its HRESULT", loaded.Load(&atFirst) == ReadFault
		&& loaded.Particles.Count == 0);
	ClearSwizzles();
	Failing writer;
	writer.Left = static_cast<unsigned long>(after + 4);
	Check("particle system save: a failed write answers its HRESULT", source.Save(&writer, 0) == WriteFault);

	source.Type = nullptr;
	source.Owner = nullptr;
	source.Target = nullptr;
	source.OwnerHouse = nullptr;
	source.Particles.Clear();
	loaded.Particles.Clear();
}

void TestTiberium()
{
	TiberiumClass source;
	source.ArrayIndex = 1;
	source.Spread = 5;
	source.SpreadPercentage = 0.25;
	source.Value = 25;
	source.Color = 4;
	source.Debris.AddItem(Fake<AnimTypeClass>(0xA1));
	source.Debris.AddItem(Fake<AnimTypeClass>(0xA2));
	source.Image = Fake<OverlayTypeClass>(0xB1);
	source.NumFrames = 12;
	source.SpreadLogic.Count = 3;
	source.GrowthLogic.Timer.Clock = 7;
	source.GrowthLogic.Timer.TimeLeft = 40;
	Tape tape;
	Check("tiberium save: 0", SaveTo(source, tape) == 0);
	std::size_t const after = 4 + 0x128;
	Check("tiberium save: the image, the count, two addresses", tape.Bytes.size() == after + 12);
	Check("tiberium save: the words", tape.Bytes.size() == after + 12 && tape.Word(4 + 0x98) == 1
		&& tape.Word(4 + 0x9C) == 5 && tape.Word(4 + 0xA0) == Low(0.25) && tape.Word(4 + 0xB8) == 25
		&& tape.Word(4 + 0xC0) == 4 && tape.Word(4 + 0xD4) == 2 && tape.Word(4 + 0xE0) == 0xB1
		&& tape.Word(4 + 0xE4) == 12 && tape.Word(4 + 0xF0) == 3 && tape.Word(4 + 0x120) == 7
		&& tape.Word(4 + 0x124) == 40 && tape.Word(after) == 2 && tape.Word(after + 4) == 0xA1
		&& tape.Word(after + 8) == 0xA2);

	unsigned const frame = static_cast<unsigned>(Unsorted::CurrentFrame);
	Unsorted::CurrentFrame = 300;
	TiberiumClass loaded;
	loaded.Debris.AddItem(Fake<AnimTypeClass>(0xEE));
	loaded.SpreadLogic.Nodes = static_cast<PriorityQueueNode *>(::operator new(16));
	loaded.GrowthLogic.CellIndexesWithTiberium = static_cast<bool *>(::operator new(16));
	ClearSwizzles();
	Check("tiberium load: 0", LoadFrom(loaded, tape) == 0);
	Check("tiberium load: the swizzles in order", Requests() == std::vector<unsigned>{0xB1, 0xA1, 0xA2});
	Check("tiberium load: the fields back", loaded.ArrayIndex == 1 && loaded.Spread == 5
		&& loaded.SpreadPercentage == 0.25 && loaded.Value == 25 && loaded.Color == 4 && loaded.NumFrames == 12
		&& loaded.Image == nullptr && loaded.Debris.Count == 2 && loaded.Debris.CapacityIncrement == 10);
	Check("tiberium load: the blocks freed and nulled, the counts the image's", loaded.SpreadLogic.Nodes == nullptr
		&& loaded.GrowthLogic.CellIndexesWithTiberium == nullptr && loaded.SpreadLogic.Queue == nullptr
		&& loaded.SpreadLogic.Count == 3 && loaded.GrowthLogic.Count == 0);
	Check("tiberium load: both timers restarted with nothing left", loaded.SpreadLogic.Timer.StartTime == 300
		&& loaded.SpreadLogic.Timer.TimeLeft == 0 && loaded.GrowthLogic.Timer.StartTime == 300
		&& loaded.GrowthLogic.Timer.TimeLeft == 0 && loaded.GrowthLogic.Timer.Clock == 7);
	ClearSwizzles();

	// A failed image read: the blocks and the debris list are gone already.
	loaded.SpreadLogic.Count = 5;
	loaded.Debris.AddItem(Fake<AnimTypeClass>(0xEF));
	Failing reader;
	Check("tiberium load: a failed read answers its HRESULT, the list emptied first", loaded.Load(&reader) == ReadFault
		&& loaded.Debris.Count == 0 && loaded.SpreadLogic.Count == 0);
	// A failed write after the image is not looked at.
	Failing writer;
	writer.Left = static_cast<unsigned long>(after);
	Check("tiberium save: the list's writes unchecked, 0", source.Save(&writer, 0) == 0);
	Failing early;
	Check("tiberium save: a failed image answers its HRESULT", source.Save(&early, 0) == WriteFault);
	ClearSwizzles();
	Unsorted::CurrentFrame = static_cast<int>(frame);
	source.Debris.Clear();
	source.Image = nullptr;
	loaded.Debris.Clear();
}

// The pointers a test unit held are dropped before it goes.
void Forget(UnitClass & unit)
{
	unit.Type = nullptr;
	unit.FollowerCar = nullptr;
	unit.ElectricBolt = nullptr;
	unit.NavQueue.Clear();
	unit.unknown_abstract_array_588.Clear();
}

void TestUnit()
{
	UnitTypeClass type;
	type.UniqueID = 555;
	FakeUnit source;
	source.UniqueID = 91;
	source.Type = &type;
	source.CurrentFiringFrame = 4;
	source.FollowerCar = Fake<UnitClass>(0xE1);
	source.FlagHouseIndex = 2;
	source.IsHarvesting = true;
	source.DeathFrameCounter = 5;
	source.Deployed = true;
	source.NonPassengerCount = 3;
	source.ToolTipText[0] = u'T';
	EBolt bolt;
	bolt.Owner = &source;
	source.ElectricBolt = &bolt;
	Tape tape;
	Check("unit save: 0", SaveTo(source, tape) == 0);
	Check("unit save: the bolt let go first", source.ElectricBolt == nullptr && bolt.Owner == nullptr);
	Check("unit save: UnitClass's words", tape.Bytes.size() > 4 + 0x8E8 && tape.Word(0) == IdOf(&source)
		&& tape.Word(4 + 0x6C0) == 4 && tape.Word(4 + 0x6C4) == IdOf(&type) && tape.Word(4 + 0x6C8) == 0xE1
		&& tape.Word(4 + 0x6CC) == 2 && tape.Bytes[4 + 0x6D2] == 1 && tape.Word(4 + 0x6D8) == 5
		&& tape.Word(4 + 0x6DC) == 0 && tape.Bytes[4 + 0x6E0] == 1 && tape.Word(4 + 0x6E4) == 3
		&& tape.Bytes[4 + 0x6E8] == 'T' && tape.Bytes[4 + 0x6E9] == 0);

	// The unit was saved without a locomotor: loading it, the executable
	// releases the null locomotor (FIX UnitLoadNullLocomotor), so this load
	// runs only under Fixes.
	if constexpr (Fixes::Enabled) {
		FakeUnit loaded;
		loaded.UniqueID = 77;
		TargetIndex.Add_Index(77, &loaded);
		loaded.ElectricBolt = Fake<EBolt>(0xBB);
		ClearSwizzles();
		Check("unit load: 0", LoadFrom(loaded, tape) == 0);
		std::vector<unsigned> const requests = Requests();
		Check("unit load: Type and FollowerCar swizzled last", requests.size() >= 2
			&& requests[requests.size() - 2] == IdOf(&type) && requests.back() == 0xE1);
		Check("unit load: TargetIndex under the loaded id", !TargetIndex.Is_Present(77) && TargetIndex[91] == &loaded);
		Check("unit load: the fields back", loaded.UniqueID == 91 && loaded.CurrentFiringFrame == 4
			&& loaded.FlagHouseIndex == 2 && loaded.IsHarvesting && loaded.DeathFrameCounter == 5 && loaded.Deployed
			&& loaded.NonPassengerCount == 3 && loaded.ToolTipText[0] == u'T' && loaded.Type == nullptr
			&& loaded.FollowerCar == nullptr && loaded.Locomotor == nullptr);
		Check("unit load: no bolt", loaded.ElectricBolt == nullptr);
		TargetIndex.Remove_Index(91);
		ClearSwizzles();
		Forget(loaded);
	}

	// A failed read: answered at once, the unit out of the index.
	FakeUnit broken;
	broken.UniqueID = 66;
	TargetIndex.Add_Index(66, &broken);
	Failing reader;
	Check("unit load: a failed read answers its HRESULT", broken.Load(&reader) == ReadFault
		&& !TargetIndex.Is_Present(66));
	ClearSwizzles();

	// PointerExpired: FollowerCar, then Type. A techno reads its owner's
	// index unchecked there (see FIX ExpiredNoOwner): the unit has a house.
	HouseClass & owner = *new HouseClass;
	owner.ArrayIndex = 0;
	source.Owner = &owner;
	FakeUnit other;
	source.FollowerCar = &other;
	source.Type = &type;
	source.PointerExpired(&other, false);
	Check("unit pointer expired: the follower forgotten", source.FollowerCar == nullptr && source.Type == &type);
	source.FollowerCar = &other;
	source.PointerExpired(&type, true);
	Check("unit pointer expired: the type forgotten", source.Type == nullptr && source.FollowerCar == &other);
	source.Owner = nullptr; // back to no owner, as the rest of the test has it

	// ComputeCRC: FootClass's sum, the type's kind and id, the follower's
	// id, then the four bytes.
	source.Type = &type;
	other.UniqueID = 4321;
	source.IsFollowerCar = true;
	source.Unloading = false;
	source.ShouldScatterInNextIdle = true;
	CRCEngine got;
	source.ComputeCRC(got);
	CRCEngine expected;
	source.FootClass::ComputeCRC(expected);
	expected(40); // AbstractType::UnitType
	expected(555);
	expected(4321);
	expected(2);
	expected(true);
	expected(false);
	expected(true);
	expected(true);
	Check("unit crc", got() == expected());
	source.FollowerCar = nullptr;
	CRCEngine alone;
	source.ComputeCRC(alone);
	CRCEngine skipped;
	source.FootClass::ComputeCRC(skipped);
	skipped(40);
	skipped(555);
	skipped(2);
	skipped(true);
	skipped(false);
	skipped(true);
	skipped(true);
	Check("unit crc: no follower, no id", alone() == skipped());

	Forget(source);
	Forget(broken);
}

} // namespace

int main()
{
	world = new W10a::World();
	TestSmudgeType();
	TestParticleSystemType();
	TestWaypointPath();
	TestParticleSystem();
	TestTiberium();
	TestUnit();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w16u_saveslots: all passed\n");
	return 0;
}
