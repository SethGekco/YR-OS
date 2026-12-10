// ParticleClass's saved-game read, the particle system types' name lookup
// and three vector members of the particle classes (wave 18a, world).
// VERIFIES 0x62D7A0
// VERIFIES 0x644630
// VERIFIES 0x6302A0
// VERIFIES 0x717C00
// VERIFIES 0x717D20
//
// Expected values by hand from the disassembly. Load: ObjectClass's Load
// (a failed read answered as it is), then the type (+0xAC) and the system
// (+0x124) handed to the swizzle manager; 0 for a good read (ObjectClass's
// answer is not passed on). The particle's fields travel in the saved
// image (Save, 0x62D810, converted): the 4-byte address, then 0x138 bytes.
// FindIndexOrAllocate: -1 for "<none>" (any case) and for an empty name;
// a listed name's index (any case); else a new type of that name, whose
// index is the answer. The vectors: a capacity with no block takes an
// owned block of its own; with a block, that block, not owned; zero takes
// nothing. The assignment and the copy take a copy of the other's whole
// storage; the copy also its Count and CapacityIncrement.
#include "w12n_common.h"

#include "particle/particleclass.h"
#include "particle/particlesystemtypeclass.h"

#include <cstdint>
#include <cstring>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

bool Same(CoordStruct const & a, int x, int y, int z)
{
	return a.X == x && a.Y == y && a.Z == z;
}

void TestLoad()
{
	ParticleClass particle;
	particle.Type = Fake<ParticleTypeClass>(0x6100);
	particle.ParticleSystem = Fake<ParticleSystemClass>(0x6200);
	particle.Color = ColorStruct{1, 2, 3};
	particle.ColorIndex = 7;
	particle.ColorFactor = 0.625;
	particle.Velocity = CoordStruct{-5, 6, -7};
	particle.Drift[0] = 0.5f;
	particle.Drift[1] = -1.25f;
	particle.Drift[2] = 2.0f;
	particle.unknown_D8 = 11;
	particle.unknown_DC = 12;
	particle.unknown_E0 = -13;
	particle.Speed = 3.75f;
	particle.TargetCoords = CoordStruct{100, 200, 300};
	particle.StartCoords = CoordStruct{400, 500, 600};
	particle.unknown_coords_100 = CoordStruct{7, 8, 9};
	particle.Direction[0] = 0.25f;
	particle.Direction[1] = -0.5f;
	particle.Direction[2] = 1.0f;
	particle.Position[0] = 10.5f;
	particle.Position[1] = 20.5f;
	particle.Position[2] = -30.5f;
	particle.RemainingEC = -3;
	particle.RemainingDC = 1234;
	particle.StateAIAdvance = 5;
	particle.unknown_12D = 6;
	particle.StartStateAI = 7;
	particle.Translucency = 50;
	particle.unknown_130 = 1;
	particle.unknown_131 = 2;
	ByteStream stream;
	long const saved = particle.ParticleClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x138-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x138);
	if (stream.Bytes.size() == 4 + 0x138) {
		Check("save: the type and the system at +0xAC and +0x124", stream.Word(4 + 0xAC) == 0x6100
			&& stream.Word(4 + 0x124) == 0x6200);
		Check("save: the remaining counts as 16-bit words", (stream.Word(4 + 0x128) & 0xFFFF) == 0xFFFD
			&& (stream.Word(4 + 0x128) >> 16) == 1234);
	}

	ParticleClass back;
	long const loaded = back.ParticleClass::Load(&stream);
	CheckIs("load: 0", loaded, 0);
	Check("load: the colour fields back", back.Color.R == 1 && back.Color.G == 2 && back.Color.B == 3
		&& back.ColorIndex == 7 && back.ColorFactor == 0.625);
	Check("load: the motion back", Same(back.Velocity, -5, 6, -7) && back.Drift[0] == 0.5f && back.Drift[1] == -1.25f
		&& back.Drift[2] == 2.0f && back.Speed == 3.75f && back.Direction[0] == 0.25f && back.Direction[1] == -0.5f
		&& back.Direction[2] == 1.0f && back.Position[0] == 10.5f && back.Position[1] == 20.5f
		&& back.Position[2] == -30.5f);
	Check("load: the words and coordinates back", back.unknown_D8 == 11 && back.unknown_DC == 12
		&& back.unknown_E0 == -13 && Same(back.TargetCoords, 100, 200, 300) && Same(back.StartCoords, 400, 500, 600)
		&& Same(back.unknown_coords_100, 7, 8, 9));
	Check("load: the counts and bytes back", back.RemainingEC == -3 && back.RemainingDC == 1234
		&& back.StateAIAdvance == 5 && back.unknown_12D == 6 && back.StartStateAI == 7 && back.Translucency == 50
		&& back.unknown_130 == 1 && back.unknown_131 == 2);
	// The two pointers resolve once their objects announce themselves.
	static int typeStandIn = 0;
	static int systemStandIn = 0;
	SwizzleManagerClass::Instance.Here_I_Am(0x6100, &typeStandIn);
	SwizzleManagerClass::Instance.Here_I_Am(0x6200, &systemStandIn);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the type and the system swizzled", static_cast<void *>(back.Type) == &typeStandIn
		&& static_cast<void *>(back.ParticleSystem) == &systemStandIn);

	// A failed read: its answer, nothing swizzled or changed.
	ParticleClass failing;
	failing.Speed = 9.0f;
	FailingStream nothing;
	long const failed = failing.ParticleClass::Load(&nothing);
	Check("load: a failed read, its answer", static_cast<unsigned>(failed) == 0x80004005u && failing.Speed == 9.0f
		&& failing.Type == nullptr && SwizzleManagerClass::Instance.Swizzles_Old.Count == 0);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	particle.Type = nullptr;
	particle.ParticleSystem = nullptr;
	back.Type = nullptr;
	back.ParticleSystem = nullptr;
}

void TestFindIndexOrAllocate()
{
	DynamicVectorClass<ParticleSystemTypeClass *> & list = ParticleSystemTypeClass::Array;
	int const types = list.Count;
	CheckIs("<none>: -1", ParticleSystemTypeClass::FindIndexOrAllocate("<NoNe>"), -1);
	CheckIs("an empty name: -1", ParticleSystemTypeClass::FindIndexOrAllocate(""), -1);
	CheckIs("nothing made for either", list.Count, types);

	ParticleSystemTypeClass * const smoke = new ParticleSystemTypeClass("W18WSMOKE");
	ParticleSystemTypeClass * const spark = new ParticleSystemTypeClass("W18WSPARK");
	CheckIs("a listed name: its index", ParticleSystemTypeClass::FindIndexOrAllocate("W18WSPARK"), types + 1);
	CheckIs("a listed name in another case: its index", ParticleSystemTypeClass::FindIndexOrAllocate("w18wsmoke"),
		types);
	CheckIs("nothing made for them", list.Count, types + 2);

	int const made = ParticleSystemTypeClass::FindIndexOrAllocate("W18WFIRE");
	CheckIs("a new name: the new type's index", made, types + 2);
	Check("a new name: a type of that name listed", list.Count == types + 3
		&& std::strcmp(list.Items[types + 2]->ID, "W18WFIRE") == 0);
	CheckIs("asked again: the same index, nothing made", ParticleSystemTypeClass::FindIndexOrAllocate("W18WFIRE"),
		types + 2);
	CheckIs("asked again: the count", list.Count, types + 3);

	delete list.Items[types + 2];
	delete spark;
	delete smoke;
	CheckIs("clean: the list as it was", list.Count, types);
}

void TestVectors()
{
	// 0x6302A0: the (capacity, items) constructor.
	{
		VectorClass<ParticleClass *> owned(4, nullptr);
		Check("vector: a block of its own", owned.Items != nullptr && owned.Capacity == 4 && owned.IsInitialized
			&& owned.IsAllocated);
		ParticleClass * block[3] = {nullptr, nullptr, nullptr};
		VectorClass<ParticleClass *> lent(3, block);
		Check("vector: the caller's block, not owned", lent.Items == block && lent.Capacity == 3 && lent.IsInitialized
			&& !lent.IsAllocated);
		VectorClass<ParticleClass *> none(0, block);
		Check("vector: capacity 0 takes nothing", none.Items == nullptr && none.Capacity == 0 && none.IsInitialized
			&& !none.IsAllocated);
	}

	// 0x717C00 and 0x717D20: the assignment and the TypeList copy.
	static ParticleSystemTypeClass const * const a = Fake<ParticleSystemTypeClass const>(0x10);
	static ParticleSystemTypeClass const * const b = Fake<ParticleSystemTypeClass const>(0x20);
	static ParticleSystemTypeClass const * const c = Fake<ParticleSystemTypeClass const>(0x30);
	DynamicVectorClass<ParticleSystemTypeClass const *> source;
	source.CapacityIncrement = 3;
	source.AddItem(a);
	source.AddItem(b);
	source.AddItem(c);
	Check("source: three items, capacity 3", source.Count == 3 && source.Capacity == 3);

	VectorClass<ParticleSystemTypeClass const *> target(1, nullptr);
	target.Items[0] = c;
	target = static_cast<VectorClass<ParticleSystemTypeClass const *> const &>(source);
	Check("assign: a block of its own, the whole capacity copied", target.Items != source.Items
		&& target.Capacity == 3 && target.IsAllocated && target.Items[0] == a && target.Items[1] == b
		&& target.Items[2] == c);

	DynamicVectorClass<ParticleSystemTypeClass const *> copy(source);
	Check("copy: a block of its own, the items, Count and CapacityIncrement", copy.Items != source.Items
		&& copy.IsAllocated && copy.Capacity == 3 && copy.Count == 3 && copy.CapacityIncrement == 3
		&& copy.Items[0] == a && copy.Items[1] == b && copy.Items[2] == c);
	copy.Items[1] = a;
	Check("copy: its own storage (the source untouched)", source.Items[1] == b);
}

} // namespace

int main()
{
	static World world;
	TestLoad();
	TestFindIndexOrAllocate();
	TestVectors();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
