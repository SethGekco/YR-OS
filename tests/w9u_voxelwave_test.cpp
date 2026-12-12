// VoxelAnimTypeClass, VoxelAnimClass and WaveClass: the small slots.
// VERIFIES 0x74AD80 (VoxelAnimTypeClass::VoxelAnimTypeClass)
// VERIFIES 0x74BA30 (VoxelAnimTypeClass::~VoxelAnimTypeClass, deleting)
// VERIFIES 0x74AF70 (VoxelAnimTypeClass::~VoxelAnimTypeClass, the complete form: the same body)
// VERIFIES 0x74B7D0 (VoxelAnimTypeClass::GetClassID)
// VERIFIES 0x74B8F0 (VoxelAnimTypeClass::PointerExpired)
// VERIFIES 0x74B9F0 (VoxelAnimTypeClass::WhatAmI)
// VERIFIES 0x74BA00 (VoxelAnimTypeClass::Size)
// VERIFIES 0x74B690 (VoxelAnimTypeClass::ComputeCRC)
// VERIFIES 0x74BA10 (VoxelAnimTypeClass::SpawnAtMapCoords)
// VERIFIES 0x74BA20 (VoxelAnimTypeClass::CreateObject)
// VERIFIES 0x7499F0 (VoxelAnimClass::~VoxelAnimClass)
// VERIFIES 0x74AB50 (VoxelAnimClass::~VoxelAnimClass, deleting)
// VERIFIES 0x74AAD0 (VoxelAnimClass::GetClassID)
// VERIFIES 0x74AA10 (VoxelAnimClass::Save)
// VERIFIES 0x74AB20 (VoxelAnimClass::WhatAmI)
// VERIFIES 0x74AB10 (VoxelAnimClass::Size)
// VERIFIES 0x74AA30 (VoxelAnimClass::ComputeCRC)
// VERIFIES 0x74A960 (VoxelAnimClass::InWhichLayer)
// VERIFIES 0x74AB30 (VoxelAnimClass::GetType)
// VERIFIES 0x74AB40 (VoxelAnimClass::GetFoundationData)
// VERIFIES 0x763200 (WaveClass::~WaveClass, deleting)
// VERIFIES 0x75ED30 (WaveClass::~WaveClass, the complete form: the same body)
// VERIFIES 0x75F840 (WaveClass::GetClassID)
// VERIFIES 0x75F7D0 (WaveClass::Save)
// VERIFIES 0x75F610 (WaveClass::PointerExpired)
// VERIFIES 0x7631F0 (WaveClass::WhatAmI)
// VERIFIES 0x75F880 (WaveClass::Size)
// VERIFIES 0x75F890 (WaveClass::InWhichLayer)
// VERIFIES 0x75F8A0 (WaveClass::GetType)
// VERIFIES 0x75F980 (WaveClass::Limbo)
// VERIFIES 0x75F8B0 (WaveClass::Unlimbo)
// Expected values worked out by hand from the pseudocode and the
// disassembly.
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/voxlib.h"
#include "house/houseclass.h"
#include "layer/logicclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

struct World
{
	World() : Cells(0x40000, nullptr), Storage(8)
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~World()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & At(int x, int y)
	{
		CellClass *& slot = Cells[static_cast<std::size_t>(y * 0x200 + x)];
		if (slot == nullptr) {
			slot = &Storage[Used++];
			slot->MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
		}
		return *slot;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	std::size_t Used = 0;
};

World & TheWorld()
{
	static World world;
	return world;
}

int Listed(DynamicVectorClass<AbstractClass *> const & list, std::uintptr_t address)
{
	int count = 0;
	for (int i = 0; i < list.Count; ++i) {
		count += reinterpret_cast<std::uintptr_t>(list.Items[i]) == address ? 1 : 0;
	}
	return count;
}

struct MemStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long * read) override
	{
		if (read != nullptr) {
			*read = 0;
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		if (++Calls == FailAt) {
			return static_cast<long>(0x80004005u);
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t offset) const
	{
		return static_cast<unsigned>(Bytes[offset]) | static_cast<unsigned>(Bytes[offset + 1]) << 8
			| static_cast<unsigned>(Bytes[offset + 2]) << 16 | static_cast<unsigned>(Bytes[offset + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	int Calls = 0;
	int FailAt = 0;
};

unsigned Low32(void const * pointer)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(pointer));
}

// --- VoxelAnimTypeClass --------------------------------------------------

void TestVoxelAnimType()
{
	TheWorld();
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const before = VoxelAnimTypeClass::Array.Count;
	static VoxelAnimTypeClass type("W9U_VOX");
	Check("voxel type ctor: listed", VoxelAnimTypeClass::Array.Count == before + 1
		&& VoxelAnimTypeClass::Array.Items[before] == &type);
	Check("voxel type ctor: among the type listeners", Listed(listeners, reinterpret_cast<std::uintptr_t>(&type)) >= 1);
	Check("voxel type ctor: sounds, frames", type.StartSound == -1 && type.StopSound == -1 && type.Duration == 30
		&& type.VoxelIndex == 0);
	// 0.8 as a float widened is 0.800000011920929; the angular velocity
	// 0x3FC656ED1CE64946.
	Check("voxel type ctor: the doubles", type.Elasticity == static_cast<double>(0.8f) && type.MinAngularVelocity == 0.0
		&& type.MaxAngularVelocity == 0x1.656ed1ce64946p-3 && type.MinZVel == 3.5 && type.MaxZVel == 5.0
		&& type.MaxXYVel == 15.0);
	Check("voxel type ctor: about 0.1745", type.MaxAngularVelocity > 0.17452 && type.MaxAngularVelocity < 0.17453);
	Check("voxel type ctor: the rest is zero", !type.Normalized && !type.Translucent && !type.SourceShared && !type.IsMeteor
		&& type.Spawns == nullptr && type.SpawnCount == 0 && type.BounceAnim == nullptr && type.ExpireAnim == nullptr
		&& type.TrailerAnim == nullptr && type.Damage == 0 && type.DamageRadius == 0 && type.Warhead == nullptr
		&& type.AttachedSystem == nullptr && !type.IsTiberium);
	Check("voxel type ctor: flags", !type.LegalTarget && type.IsLogic && type.RadarInvisible && type.Selectable
		&& type.Insignificant && type.Immune && !type.AllowCellContent);

	Check("voxel type: kind", type.WhatAmI() == AbstractType::VoxelAnimType && static_cast<int>(type.WhatAmI()) == 0x2A);
	CheckIs("voxel type: size", type.Size(), 0x308);
	ClassID id{};
	Check("voxel type: class id", type.GetClassID(&id) == 0 && id.Data1 == 0x2EBB6D66u && id.Data2 == 0x0D4D
		&& id.Data3 == 0x11D2 && id.Data4[0] == 0x81 && id.Data4[1] == 0x72 && id.Data4[2] == 0x00 && id.Data4[3] == 0x60
		&& id.Data4[4] == 0x08 && id.Data4[5] == 0x05 && id.Data4[6] == 0x5B && id.Data4[7] == 0xB5);
	Check("voxel type: class id without a place", static_cast<int>(type.GetClassID(nullptr)) == static_cast<int>(0x80004003u));
	CellStruct cell{1, 2};
	Check("voxel type: not spawned, not made", !type.SpawnAtMapCoords(&cell, nullptr) && type.CreateObject(nullptr) == nullptr);

	// PointerExpired: each of the six pointers, and only the one named.
	static WarheadTypeClass warhead;
	static AnimTypeClass bounce, expire, trailer;
	static VoxelAnimTypeClass spawned;
	struct SystemType : ParticleSystemTypeClass
	{
		bool LoadFromINI(INIClass *) override { return false; }
	};
	static SystemType system;
	auto Fill = []() {
		type.Warhead = &warhead;
		type.BounceAnim = &bounce;
		type.ExpireAnim = &expire;
		type.TrailerAnim = &trailer;
		type.Spawns = &spawned;
		type.AttachedSystem = &system;
	};
	Fill();
	type.PointerExpired(&type, true);
	Check("voxel type: another pointer", type.Warhead == &warhead && type.BounceAnim == &bounce && type.ExpireAnim == &expire
		&& type.TrailerAnim == &trailer && type.Spawns == &spawned && type.AttachedSystem == &system);
	type.PointerExpired(&warhead, false);
	Check("voxel type: the warhead", type.Warhead == nullptr && type.BounceAnim == &bounce && type.AttachedSystem == &system);
	type.PointerExpired(&bounce, true);
	type.PointerExpired(&expire, true);
	type.PointerExpired(&trailer, true);
	Check("voxel type: the three animations", type.BounceAnim == nullptr && type.ExpireAnim == nullptr
		&& type.TrailerAnim == nullptr && type.Spawns == &spawned);
	type.PointerExpired(&spawned, true);
	type.PointerExpired(&system, true);
	Check("voxel type: the spawned type and the system", type.Spawns == nullptr && type.AttachedSystem == nullptr);
	// One animation in two places is forgotten in both.
	type.BounceAnim = &bounce;
	type.TrailerAnim = &bounce;
	type.PointerExpired(&bounce, true);
	Check("voxel type: one pointer in two fields", type.BounceAnim == nullptr && type.TrailerAnim == nullptr);

	// The checksum.
	type.Normalized = true;
	type.Translucent = false;
	type.SourceShared = false;
	type.VoxelIndex = 3;
	type.Duration = 44;
	type.IsMeteor = true;
	type.SpawnCount = 5;
	type.StartSound = 6;
	type.StopSound = 7;
	type.Damage = 8;
	type.DamageRadius = 9;
	type.IsTiberium = true;
	CRCEngine got;
	type.ComputeCRC(got);
	CRCEngine want;
	type.AbstractTypeClass::ComputeCRC(want);
	want(true);
	want(false);
	want(false);
	want(3);
	want(44);
	want(static_cast<double>(0.8f));
	want(0.0);
	want(0x1.656ed1ce64946p-3);
	want(3.5);
	want(5.0);
	want(15.0);
	want(true);
	want(5);
	want(6);
	want(7);
	want(8);
	want(9);
	want(true);
	Check("voxel type: checksum", got() == want());

	// The destructor: out of the listeners (one entry) and the array; a
	// type that shares its voxel forgets it instead of freeing it.
	VoxelAnimTypeClass * const dying = new VoxelAnimTypeClass("W9U_VOX2");
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(dying);
	int const listedAlive = Listed(listeners, address);
	Check("voxel type: a second one", VoxelAnimTypeClass::Array.Count == before + 2 && listedAlive >= 1);
	static VoxLib sharedBody;
	dying->MainVoxel.VXL = &sharedBody; // another type's: must not be deleted
	dying->SourceShared = true;
	delete dying;
	Check("voxel type destructor: left the array", VoxelAnimTypeClass::Array.Count == before + 1
		&& VoxelAnimTypeClass::Array.Items[before] == &type);
	CheckIs("voxel type destructor: out of the type listeners", Listed(listeners, address), 0);
}

// --- VoxelAnimClass ------------------------------------------------------

struct TestVoxelAnim : VoxelAnimClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
};

struct TestSystem : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
};

void TestVoxelAnimObject()
{
	TheWorld();
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	static VoxelAnimTypeClass type;
	static HouseClass house;
	static TestSystem system;
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	{
		TestVoxelAnim anim;
		Check("voxel anim: kind", anim.WhatAmI() == AbstractType::VoxelAnim && static_cast<int>(anim.WhatAmI()) == 0x29);
		CheckIs("voxel anim: size", anim.Size(), 0x148);
		Check("voxel anim: layer", anim.VoxelAnimClass::InWhichLayer() == Layer::Air);
		Check("voxel anim: no foundation at all", anim.VoxelAnimClass::GetFoundationData(false) == nullptr
			&& anim.VoxelAnimClass::GetFoundationData(true) == nullptr);
		Check("voxel anim: no type yet", anim.VoxelAnimClass::GetType() == nullptr);
		anim.Type = &type;
		Check("voxel anim: its type", anim.VoxelAnimClass::GetType() == &type);
		ClassID id{};
		Check("voxel anim: class id", anim.GetClassID(&id) == 0 && id.Data1 == 0x0E272DC1u && id.Data2 == 0x9C0F
			&& id.Data3 == 0x11D1 && id.Data4[0] == 0xB7 && id.Data4[1] == 0x09 && id.Data4[2] == 0x00
			&& id.Data4[3] == 0xA0 && id.Data4[4] == 0x24 && id.Data4[5] == 0xDD && id.Data4[6] == 0xAF && id.Data4[7] == 0xD1);
		Check("voxel anim: class id without a place", static_cast<int>(anim.GetClassID(nullptr)) == static_cast<int>(0x80004003u));

		// The checksum: the base's words, the int at +0x100, the type's
		// id, the system's when there is one, the house's, two flags and
		// the duration.
		type.UniqueID = 501;
		system.UniqueID = 502;
		house.UniqueID = 503;
		anim.unknown_int_100 = 17;
		anim.OwnerHouse = &house;
		anim.TimeToDie = true;
		anim.Invisible = false;
		anim.Duration = 23;
		CRCEngine got;
		anim.ComputeCRC(got);
		CRCEngine want;
		anim.ObjectClass::ComputeCRC(want);
		want(17);
		want(501);
		want(503);
		want(true);
		want(false);
		want(23);
		Check("voxel anim: checksum without a system", got() == want());
		anim.AttachedSystem = &system;
		CRCEngine withSystem;
		anim.ComputeCRC(withSystem);
		CRCEngine wantSystem;
		anim.ObjectClass::ComputeCRC(wantSystem);
		wantSystem(17);
		wantSystem(501);
		wantSystem(502);
		wantSystem(503);
		wantSystem(true);
		wantSystem(false);
		wantSystem(23);
		Check("voxel anim: checksum with a system", withSystem() == wantSystem());
		anim.AttachedSystem = nullptr;

		// Save: the object's address and 0x148 bytes of image.
		MemStream stream;
		anim.Dirty = true;
		Check("voxel anim save: ok", anim.Save(&stream, 1) == 0 && !anim.Dirty);
		Check("voxel anim save: four bytes and the image", stream.Bytes.size() == 4 + 0x148 && stream.Word(0) == Low32(&anim));
		Check("voxel anim save: without a stream", static_cast<int>(anim.Save(nullptr, 1)) == static_cast<int>(0x80004003u));
		anim.Type = nullptr;
		anim.OwnerHouse = nullptr;
	}

	// The destructor.
	int const before = VoxelAnimClass::Array.Count;
	TestVoxelAnim * const dying = new TestVoxelAnim;
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(dying);
	VoxelAnimClass::Array.AddItem(dying);
	dying->Type = &type;
	dying->AttachedSystem = &system;
	system.TimeToDie = false;
	int const listedAlive = Listed(listeners, address);
	delete dying;
	Check("voxel anim destructor: left the array", VoxelAnimClass::Array.Count == before);
	Check("voxel anim destructor: the attached system is told to die", system.TimeToDie);
	Check("voxel anim destructor: out of the type listeners", Listed(listeners, address) == 0 && listedAlive >= 1);
	system.TimeToDie = false;
	Game::IsActive = savedActive;
}

// --- WaveClass -----------------------------------------------------------

struct TestWave : WaveClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
	// What Limbo and Unlimbo ask of the object, in order.
	void Disappear(bool permanently) override
	{
		Log.push_back(permanently ? 'D' : 'd');
	}
	bool Mark(MarkType mark) override
	{
		Log.push_back(mark == MarkType::Up ? 'U' : mark == MarkType::Down ? 'M' : '?');
		return MarkAnswer;
	}
	void Undiscover() override { Log.push_back('u'); }
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		AskedCell = destination;
		AskedFacing = static_cast<int>(facing);
		AskedLevel = level;
		AskedSource = source;
		AskedAlt = alt;
		++Asked;
		return Occupied;
	}
	Layer InWhichLayer() const override { return LayerAnswer; }
	std::vector<char> Log;
	bool MarkAnswer = true;
	int Occupied = 0;
	Layer LayerAnswer = Layer::Air;
	mutable CellClass * AskedCell = nullptr;
	mutable int AskedFacing = 0;
	mutable int AskedLevel = 0;
	mutable CellClass * AskedSource = nullptr;
	mutable bool AskedAlt = false;
	mutable int Asked = 0;
};

bool LogIs(TestWave const & wave, char const * text)
{
	return wave.Log.size() == std::strlen(text) && std::memcmp(wave.Log.data(), text, wave.Log.size()) == 0;
}

void TestWaveObject()
{
	World & world = TheWorld();
	bool const savedActive = Game::IsActive;
	int const savedInit = Unsorted::ScenarioInit;
	int const savedLogic = LogicClass::Instance.Count;
	int const savedAir = LayerArray[static_cast<int>(Layer::Air)].Count;
	Game::IsActive = false;
	int const before = WaveClass::Array.Count;
	{
		TestWave wave;
		// The constructor (0x75EBE0, converted in wave 13b) puts the wave
		// in Array; the w13u_wave test pins the rest of it.
		Check("wave: the constructor lists it", WaveClass::Array.Count == before + 1
			&& WaveClass::Array.Items[before] == &wave && WaveClass::TablesMade);
		Check("wave: kind", wave.WhatAmI() == AbstractType::Wave && static_cast<int>(wave.WhatAmI()) == 0x2B);
		CheckIs("wave: size", wave.Size(), 0x240);
		Check("wave: layer", wave.WaveClass::InWhichLayer() == Layer::Air);
		Check("wave: no type", wave.WaveClass::GetType() == nullptr);
		ClassID id{};
		Check("wave: class id", wave.GetClassID(&id) == 0 && id.Data1 == 0x0E272DCDu && id.Data2 == 0x9C0F
			&& id.Data3 == 0x11D1 && id.Data4[0] == 0xB7 && id.Data4[1] == 0x09 && id.Data4[2] == 0x00
			&& id.Data4[3] == 0xA0 && id.Data4[4] == 0x24 && id.Data4[5] == 0xDD && id.Data4[6] == 0xAF && id.Data4[7] == 0xD1);
		Check("wave: class id without a place", static_cast<int>(wave.GetClassID(nullptr)) == static_cast<int>(0x80004003u));

		// PointerExpired: owner and target.
		FakeTechno owner;
		FakeObject target(AbstractType::Terrain);
		FakeObject other(AbstractType::Terrain);
		wave.Owner = &owner;
		wave.Target = &target;
		wave.PointerExpired(&other, true);
		Check("wave: another pointer", wave.Owner == &owner && wave.Target == &target);
		wave.PointerExpired(&owner, true);
		Check("wave: the owner is forgotten", wave.Owner == nullptr && wave.Target == &target);
		wave.PointerExpired(&target, false);
		Check("wave: the target is forgotten", wave.Target == nullptr);
		// An owner that is also the target goes from both.
		wave.Owner = &owner;
		wave.Target = &owner;
		wave.PointerExpired(&owner, true);
		Check("wave: owner and target at once", wave.Owner == nullptr && wave.Target == nullptr);

		// Save: the object's address and image, then the cell count and
		// the cell pointers.
		static CellClass first, second;
		wave.Cells.AddItem(&first);
		wave.Cells.AddItem(&second);
		MemStream stream;
		Check("wave save: ok", wave.Save(&stream, 0) == 0);
		Check("wave save: image, count and two pointers", stream.Bytes.size() == 4 + 0x240 + 4 + 8
			&& stream.Word(0) == Low32(&wave) && stream.Word(4 + 0x240) == 2
			&& stream.Word(4 + 0x240 + 4) == Low32(&first) && stream.Word(4 + 0x240 + 8) == Low32(&second));
		// A failed write of the count (the third write) ends the saving.
		MemStream failCount;
		failCount.FailAt = 3;
		Check("wave save: the count's write fails", static_cast<int>(wave.Save(&failCount, 0)) < 0
			&& failCount.Bytes.size() == 4 + 0x240);
		// A failed write of the first pointer.
		MemStream failCell;
		failCell.FailAt = 4;
		Check("wave save: a pointer's write fails", static_cast<int>(wave.Save(&failCell, 0)) < 0
			&& failCell.Bytes.size() == 4 + 0x240 + 4);
		// The answer of the object's own part is not looked at: with its
		// first write failing the count and the cells are still written,
		// and the answer is theirs.
		MemStream failFirst;
		failFirst.FailAt = 1;
		Check("wave save: a failed first part is not noticed", wave.Save(&failFirst, 0) == 0
			&& failFirst.Bytes.size() == 4 + 8 && failFirst.Word(0) == 2);
		// No cells: the count alone.
		wave.Cells.Count = 0;
		MemStream empty;
		Check("wave save: no cells", wave.Save(&empty, 0) == 0 && empty.Bytes.size() == 4 + 0x240 + 4
			&& empty.Word(4 + 0x240) == 0);
		Check("wave save: without a stream", static_cast<int>(wave.Save(nullptr, 0)) < 0);

		// Limbo: nothing while the game is not running or in limbo.
		wave.InLimbo = false;
		Check("limbo: the game is not running", !wave.Limbo() && wave.Log.empty() && !wave.InLimbo);
		Game::IsActive = true;
		wave.InLimbo = true;
		Check("limbo: already in limbo", !wave.Limbo() && wave.Log.empty());
		// On the map: the steps in order, then limbo.
		wave.InLimbo = false;
		wave.NeedsRedraw = true;
		wave.LastLayer = Layer::Air;
		LayerArray[static_cast<int>(Layer::Air)].AddItem(&wave);
		LogicClass::Instance.AddObject(&wave, false);
		Check("the wave is in the logic list", wave.IsInLogic && LogicClass::Instance.Count == savedLogic + 1);
		Check("limbo: true", wave.Limbo());
		Check("limbo: disappears, marked up, undiscovered", LogIs(wave, "DUu"));
		Check("limbo: left the display and the logic list", wave.LastLayer == Layer::None
			&& LayerArray[static_cast<int>(Layer::Air)].Count == savedAir && !wave.IsInLogic
			&& LogicClass::Instance.Count == savedLogic);
		Check("limbo: in limbo, no redraw", wave.InLimbo && !wave.NeedsRedraw);
		wave.Log.clear();

		// Unlimbo: refusals.
		CoordStruct const where{3 * 256 + 10, 5 * 256 + 20, 77};
		CellClass & cell = world.At(3, 5);
		Game::IsActive = false;
		Check("unlimbo: the game is not running", !wave.Unlimbo(where, DirType::North) && wave.InLimbo);
		Game::IsActive = true;
		wave.InLimbo = false;
		Check("unlimbo: not in limbo", !wave.Unlimbo(where, DirType::North) && wave.Log.empty());
		wave.InLimbo = true;
		wave.IsOnMap = true;
		Check("unlimbo: on the map", !wave.Unlimbo(where, DirType::North) && wave.Log.empty() && wave.InLimbo);
		wave.IsOnMap = false;
		// An occupied cell refuses (outside scenario set-up).
		Unsorted::ScenarioInit = 0;
		wave.Occupied = 3;
		Check("unlimbo: the cell is taken", !wave.Unlimbo(where, DirType::North) && wave.InLimbo && wave.Log.empty());
		Check("unlimbo: what the cell was asked", wave.Asked == 1 && wave.AskedCell == &cell && wave.AskedFacing == -1
			&& wave.AskedLevel == 77 && wave.AskedSource == nullptr && wave.AskedAlt);
		// During set-up the cell is not asked.
		Unsorted::ScenarioInit = 1;
		wave.NeedsRedraw = true;
		wave.IsAlive = true;
		Check("unlimbo: during set-up", wave.Unlimbo(where, DirType::North) && wave.Asked == 1);
		Check("unlimbo: placed", !wave.InLimbo && !wave.NeedsRedraw && wave.Location.X == where.X && wave.Location.Y == where.Y
			&& wave.Location.Z == 77 && LogIs(wave, "M"));
		Check("unlimbo: given to the display and the logic list", wave.LastLayer == Layer::Air
			&& LayerArray[static_cast<int>(Layer::Air)].Count == savedAir + 1 && wave.IsInLogic
			&& LogicClass::Instance.Count == savedLogic + 1);
		wave.Limbo();
		wave.Log.clear();
		// A free cell outside set-up; a wave in no layer is only given to
		// the logic list.
		Unsorted::ScenarioInit = 0;
		wave.Occupied = 0;
		wave.LayerAnswer = Layer::None;
		Check("unlimbo: a free cell", wave.Unlimbo(where, DirType::North) && wave.Asked == 2);
		Check("unlimbo: no layer, logic only", wave.LastLayer == Layer::None && wave.IsInLogic
			&& LayerArray[static_cast<int>(Layer::Air)].Count == savedAir);
		wave.LayerAnswer = Layer::Air;
		wave.Limbo();
		wave.Log.clear();
		// A dead wave is placed but given to nobody.
		wave.IsAlive = false;
		Check("unlimbo: a dead wave", wave.Unlimbo(where, DirType::North) && !wave.IsInLogic && wave.LastLayer == Layer::None);
		wave.IsAlive = true;
		wave.InLimbo = true;
		wave.Log.clear();
		// A refused mark: false, and the wave stays out of limbo (quirk).
		wave.MarkAnswer = false;
		Check("unlimbo: the mark refuses", !wave.Unlimbo(where, DirType::North) && !wave.InLimbo && !wave.IsInLogic);
		wave.MarkAnswer = true;
		wave.InLimbo = true;
		Game::IsActive = false;

		// The destructor: out of the array (the constructor put it there),
		// the cell list emptied.
		wave.Cells.AddItem(&first);
	}
	Check("wave destructor: left the array", WaveClass::Array.Count == before);
	LogicClass::Instance.Count = savedLogic;
	Game::IsActive = savedActive;
	Unsorted::ScenarioInit = savedInit;
}

} // namespace

int main()
{
	TestVoxelAnimType();
	TestVoxelAnimObject();
	TestWaveObject();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
