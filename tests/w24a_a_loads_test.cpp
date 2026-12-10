// VERIFIES 0x74A970
// VERIFIES 0x75F650
// VERIFIES 0x75E440
// VERIFIES 0x75E690
// VERIFIES 0x75E6A0
// VERIFIES 0x74B640
//
// Wave 24a, fork A, 0x740000 to 0x75FFFF: the saved-game reads of
// VoxelAnimClass and WaveClass, the warhead type's PointerExpired and the
// no-init constructors of its debris lists. Expected values by hand from
// the disassembly: the objects go through their own Save (the image of
// the chain and, for a wave, the cell count and ids), are read back by
// Load into another object, and the swizzle requests left behind are
// looked at (an id each: the swizzle manager is reset without the objects
// announcing themselves, so the pointers end up null).
#include "abstract/abstractclass.h"
#include "audio/audioidxdata.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/savedlists.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "wave/waveclass.h"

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

// A stream over a byte vector; reads that start at or after `FailFrom`
// fail (E_FAIL), nothing moved.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		if (Position >= FailFrom) {
			return static_cast<long>(static_cast<int>(0x80004005u));
		}
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		auto const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	std::size_t FailFrom = static_cast<std::size_t>(-1);
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

// The ids of the swizzle requests, in order, then the requests dropped.
std::vector<unsigned> Requests()
{
	std::vector<unsigned> ids;
	DynamicVectorClass<SwizzlePointerClass> const & old = SwizzleManagerClass::Instance.Swizzles_Old;
	for (int i = 0; i < old.Count; ++i) {
		ids.push_back(static_cast<unsigned>(old.Items[i].ID));
	}
	return ids;
}

void Drop_Requests()
{
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
}

struct TestPiece : VoxelAnimClass
{
	void Update() override { VoxelAnimClass::Update(); }
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override
	{
		return DamageState::Unaffected;
	}
};

void TestVoxelAnimLoad()
{
	Drop_Requests();
	TestPiece saved;
	// The image carries the three pointers as their ids and each sound
	// handle's last word (wave 32a).
	saved.Type = Fake<VoxelAnimTypeClass>(0x6100);
	saved.AttachedSystem = Fake<ParticleSystemClass>(0x6200);
	saved.OwnerHouse = Fake<HouseClass>(0x6300);
	saved.Audio3.Unused = 11;
	saved.Audio4.Unused = 12;
	ByteStream stream;
	Check("voxel anim: saved", saved.Save(&stream, 1) == 0 && !stream.Bytes.empty());
	saved.Type = nullptr;
	saved.AttachedSystem = nullptr;
	saved.OwnerHouse = nullptr;

	TestPiece back;
	back.Audio3.Stamp = 7;
	back.Audio3.Unused = 5;
	back.Audio4.Stamp = 8;
	back.Audio4.AudioIndex = nullptr;
	back.Audio4.Unused = 6;
	Check("voxel anim: loaded, 0", back.Load(&stream) == 0);
	Check("voxel anim: the sound handles made again, the image's last word kept", back.Audio3.Event == nullptr
		&& back.Audio3.Stamp == 0 && back.Audio3.EventType == nullptr && back.Audio3.Unused == 11
		&& back.Audio4.Stamp == 0 && back.Audio4.AudioIndex == back.Audio3.AudioIndex && back.Audio4.Unused == 12);
	std::vector<unsigned> const ids = Requests();
	Check("voxel anim: the type, the system and the owner swizzled", ids.size() == 3 && ids[0] == 0x6100
		&& ids[1] == 0x6200 && ids[2] == 0x6300 && back.Type == nullptr && back.AttachedSystem == nullptr
		&& back.OwnerHouse == nullptr);
	Drop_Requests();

	// A failed read: its answer, nothing swizzled or made again.
	TestPiece failing;
	failing.Type = Fake<VoxelAnimTypeClass>(0x6100);
	failing.Audio3.Stamp = 9;
	ByteStream nothing;
	nothing.FailFrom = 0;
	Check("voxel anim: a failed read, its answer", static_cast<unsigned>(failing.Load(&nothing)) == 0x80004005u
		&& Requests().empty() && failing.Audio3.Stamp == 9);
	failing.Type = nullptr;
	SwizzleManagerClass::Instance.Reset();
	Drop_Requests();
}

void TestWaveLoad()
{
	Drop_Requests();
	WaveClass saved;
	saved.Cells.AddItem(Fake<CellClass>(0x7100));
	saved.Cells.AddItem(Fake<CellClass>(0x7200));
	// The image carries the kind, the facing and the two pointers as their
	// ids (wave 32a).
	saved.Type = WaveType::Magnetron;
	saved.Target = Fake<AbstractClass>(0x6400);
	saved.Owner = Fake<TechnoClass>(0x6500);
	saved.Facing.DesiredFacing.Raw = 0x4000;
	saved.Facing.ROT.Raw = 0x0500;
	saved.Facing.RotationTimer.Clock = 77;
	ByteStream stream;
	saved.Save(&stream, 1);
	saved.Cells.Clear();
	saved.Target = nullptr;
	saved.Owner = nullptr;
	std::size_t const image = stream.Bytes.size() - 12; // the count and two ids at the end
	Check("wave: saved, the cells at the end", stream.Bytes.size() > 12);

	WaveClass back;
	back.PointData2_Pointer = Fake<PolygonSpan>(0x10);
	back.Facing.RotationTimer.Clock = 3;
	back.Cells.AddItem(Fake<CellClass>(0x7300));
	Check("wave: loaded, the last read's answer", back.Load(&stream) == 0);
	Check("wave: the magnetron's points", back.PointData_Pointer == back.MagPoints && back.PointData2_Pointer == nullptr);
	Check("wave: the facing made again, the clock word kept", back.Facing.DesiredFacing.Raw == 0
		&& back.Facing.ROT.Raw == 0 && back.Facing.RotationTimer.TimeLeft == 0 && back.Facing.RotationTimer.Clock == 77);
	Check("wave: the cells read back", back.Cells.Count == 2 && back.Cells.CapacityIncrement == 10);
	std::vector<unsigned> ids = Requests();
	Check("wave: the target, the owner, then each cell swizzled", ids.size() == 4 && ids[0] == 0x6400
		&& ids[1] == 0x6500 && ids[2] == 0x7100 && ids[3] == 0x7200);
	Drop_Requests();
	SwizzleManagerClass::Instance.Reset();

	// A wave whose first cell read fails: the answer at once (the image's
	// magnetron over the sonic kind, its points set), the cells read so
	// far kept (none), their swizzles not asked: only the target's and
	// the owner's.
	WaveClass cut;
	stream.Position = 0;
	stream.FailFrom = image + 4;
	cut.Type = WaveType::Sonic;
	Check("wave: a failed cell read, its answer", static_cast<unsigned>(cut.Load(&stream)) == 0x80004005u
		&& cut.PointData_Pointer == cut.MagPoints && cut.Cells.Count == 0 && Requests().size() == 2);
	Drop_Requests();
	// The count's read failing: the same.
	stream.Position = 0;
	stream.FailFrom = image;
	Check("wave: a failed count read, its answer", static_cast<unsigned>(cut.Load(&stream)) == 0x80004005u
		&& cut.Cells.Count == 0);
	Drop_Requests();
	back.Cells.Clear();
}

void TestWarheadExpired()
{
	WarheadTypeClass * const warhead = new WarheadTypeClass; // kept: types announce their end to the rules
	AnimTypeClass * const a = Fake<AnimTypeClass>(0x100);
	AnimTypeClass * const b = Fake<AnimTypeClass>(0x200);
	AnimTypeClass * const c = Fake<AnimTypeClass>(0x300);
	warhead->AnimList.AddItem(a);
	warhead->AnimList.AddItem(b);
	warhead->AnimList.AddItem(c);
	warhead->AnimList.AddItem(b);
	warhead->Particle = Fake<ParticleSystemTypeClass>(0x200);
	warhead->PointerExpired(Fake<AbstractClass>(0x200), true);
	Check("warhead: the particle forgotten", warhead->Particle == nullptr);
	Check("warhead: the first match taken out", warhead->AnimList.Count == 3 && warhead->AnimList.Items[0] == a
		&& warhead->AnimList.Items[1] == c && warhead->AnimList.Items[2] == b);
	warhead->Particle = Fake<ParticleSystemTypeClass>(0x900);
	warhead->PointerExpired(Fake<AbstractClass>(0x400), false);
	Check("warhead: something else: nothing", warhead->Particle == Fake<ParticleSystemTypeClass>(0x900)
		&& warhead->AnimList.Count == 3);
	warhead->PointerExpired(Fake<AbstractClass>(0x200), false);
	Check("warhead: the last one", warhead->AnimList.Count == 2 && warhead->AnimList.Items[1] == c);
	warhead->PointerExpired(Fake<AbstractClass>(0x100), false);
	Check("warhead: the first one", warhead->AnimList.Count == 1 && warhead->AnimList.Items[0] == c);
	warhead->AnimList.Clear();
	warhead->Particle = nullptr;
}

void TestKeep()
{
	DynamicVectorClass<int> numbers;
	numbers.AddItem(4);
	int * const items = numbers.Items;
	SavedLists::Keep(numbers);
	Check("keep: the image kept", numbers.Items == items && numbers.Count == 1 && numbers.Items[0] == 4
		&& numbers.CapacityIncrement == 10);
	DynamicVectorClass<VoxelAnimTypeClass const *> types;
	types.AddItem(Fake<VoxelAnimTypeClass const>(0x40));
	SavedLists::Keep(types);
	Check("keep: a pointer list kept", types.Count == 1 && types.Items[0] == Fake<VoxelAnimTypeClass const>(0x40));
}

void TestFindIndex()
{
	DynamicVectorClass<VoxelAnimTypeClass *> & array = VoxelAnimTypeClass::Array;
	int const before = array.Count;
	auto * const debris = new VoxelAnimTypeClass; // kept: types announce their end to the rules
	auto * const rock = new VoxelAnimTypeClass;
	auto * const again = new VoxelAnimTypeClass;
	std::strcpy(debris->ID, "Debris");
	std::strcpy(rock->ID, "ROCK");
	std::strcpy(again->ID, "rock");
	array.AddItem(debris);
	array.AddItem(rock);
	array.AddItem(again);
	Check("find index: case ignored, the first", VoxelAnimTypeClass::FindIndex("Rock") == before + 1);
	Check("find index: the first entry", VoxelAnimTypeClass::FindIndex("DEBRIS") == before);
	Check("find index: none", VoxelAnimTypeClass::FindIndex("Stone") == -1);
	Check("find index: no name", VoxelAnimTypeClass::FindIndex(nullptr) == -1);
	array.Count = before;
}

} // namespace

int main()
{
	TestVoxelAnimLoad();
	TestWaveLoad();
	TestWarheadExpired();
	TestKeep();
	TestFindIndex();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w24a_a_loads: all passed\n");
	return 0;
}
