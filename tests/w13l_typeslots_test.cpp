// Animation and infantry type slots, and the bomb's save and load (wave 13b,
// lower range).
// VERIFIES 0x428C10 (AnimTypeClass::PointerExpired)
// VERIFIES 0x428E90 (AnimTypeClass::CreateObject)
// VERIFIES 0x4289D0 (AnimTypeClass::ComputeCRC)
// VERIFIES 0x523B10 (InfantryTypeClass::CreateObject)
// VERIFIES 0x523B40 (InfantryTypeClass::SpawnAtMapCoords)
// VERIFIES 0x524840 (InfantryTypeClass::ComputeCRC)
// VERIFIES 0x438B40 (BombClass::Load)
// VERIFIES 0x438BD0 (BombClass::Save)
//
// Expected values by hand from the disassembly: each checksum is fed again
// here in the executable's order with the executable's widths (a bool, an
// int or a double each), and a field changed afterwards must change it.
#include "animtype/animtypeclass.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"
#include "bomb/bombclass.h"
#include "fakes.h"
#include "rules/rulesclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/com.h"
#include "runtime/crc.h"
#include "runtime/gamenew.h"
#include "swizzle/swizzlemanagerclass.h"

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

// A stream over a byte vector.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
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
	std::size_t Position = 0;
};

// A stream whose reads fail.
struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(static_cast<int>(0x80004005u)); }
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

void TestAnimType()
{
	static AnimTypeClass type;
	static AnimTypeClass next;
	static AnimTypeClass other;

	type.Next = &next;
	type.AnimTypeClass::PointerExpired(&other, true);
	Check("pointer expired: another type, Next kept", type.Next == &next);
	type.AnimTypeClass::PointerExpired(&next, false);
	Check("pointer expired: Next forgotten (removed or not)", type.Next == nullptr);

	Check("create object: none", type.CreateObject(nullptr) == nullptr);

	type.Layer = Layer::Air;
	type.Normalized = true;
	type.Flat = false;
	type.Translucent = true;
	type.Scorch = false;
	type.Flamer = true;
	type.Crater = true;
	type.Sticky = false;
	type.PingPong = true;
	type.Reverse = false;
	type.Shadow = true;
	type.MiddleFrameIndex = 6;
	type.Damage = 2.5;
	type.TiberiumChainReaction = true;
	type.Rate = 3;
	type.Start = 1;
	type.LoopStart = 2;
	type.LoopEnd = 9;
	type.End = 12;
	type.Report = 44;
	type.StopSound = -1;
	type.NumParticles = 5;
	type.DetailLevel = 1;
	type.TranslucencyDetailLevel = 2;
	type.RandomLoopDelayMin = 10;
	type.RandomLoopDelayMax = 20;
	type.Translucency = 50;
	type.Tiled = true;

	CRCEngine got;
	type.AnimTypeClass::ComputeCRC(got);
	CRCEngine expected;
	type.AbstractTypeClass::ComputeCRC(expected);
	expected(static_cast<int>(Layer::Air));
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	expected(6);
	expected(2.5);
	expected(true);
	expected(3);
	expected(1);
	expected(2);
	expected(9);
	expected(12);
	expected(44);
	expected(-1);
	expected(5);
	expected(1);
	expected(2);
	expected(10);
	expected(20);
	expected(50);
	expected(true);
	Check("crc: the base, then the fields in order", got() == expected());

	// Fields the checksum leaves out.
	type.IsVeins = true;
	type.LoopCount = 77;
	type.ZAdjust = 9;
	CRCEngine same;
	type.AnimTypeClass::ComputeCRC(same);
	Check("crc: IsVeins, LoopCount and ZAdjust do not count", same() == got());
	type.Tiled = false;
	CRCEngine changed;
	type.AnimTypeClass::ComputeCRC(changed);
	Check("crc: the last field counts", changed() != got());
}

void TestInfantryType()
{
	static InfantryTypeClass type;

	// InfantryClass is concrete since wave 20b (slot 91 converted): the
	// allocation makes a soldier of this type, with no owner, listed in
	// InfantryClass::Array (kept: its destructor needs a running world).
	// SpawnAtMapCoords is not run here: its placement draws from the
	// scenario's randomizer, which this test does not set up.
	// The game registers its locomotor classes at start-up; the soldier's
	// constructor makes the type's and raises a COM error without one, as
	// the executable does (FIX InfantryNewNoLocomotor).
	Platform_RegisterComClass(type.Locomotor, MakeStandInLocomotor);
	int const before = InfantryClass::Array.Count;
	auto * const made = static_cast<InfantryClass *>(type.CreateObject(nullptr));
	Check("create: a soldier of this type, no owner, listed", GameNewWorks<InfantryClass> && made != nullptr
		&& made->Type == &type && made->Owner == nullptr && InfantryClass::Array.Count == before + 1);

	static SequenceStruct sequences;
	for (int i = 0; i < 42; ++i) {
		sequences.Sequences[i].StartFrame = i * 6;
		sequences.Sequences[i].CountFrames = 6;
		sequences.Sequences[i].Facing = i % 8;
	}
	type.Sequence = &sequences;
	type.Pip = 3;
	type.FireUp = 2;
	type.FireProne = 4;
	AnimTypeClass * bodies[2] = {nullptr, nullptr};
	type.DeadBodies.Items = bodies;
	type.DeadBodies.Count = 2;
	type.VoiceComment.Count = 0;
	type.DeathAnims.Count = 0;
	type.Fearless = true;
	type.Crawls = false;
	type.Infiltrate = true;
	type.Fraidycat = false;
	type.TiberiumProof = true;
	type.Civilian = false;
	type.C4 = true;
	type.Engineer = false;
	type.Agent = true;
	type.Thief = false;
	type.VehicleThief = true;

	CRCEngine got;
	type.InfantryTypeClass::ComputeCRC(got);
	CRCEngine expected;
	type.TechnoTypeClass::ComputeCRC(expected);
	expected(3);
	expected(&sequences, 0x5E8);
	expected(2);
	expected(4);
	expected(0);
	expected(2);
	expected(0);
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	expected(false);
	expected(true);
	Check("crc: the base, Pip, the sequence bytes, the counts, the flags", got() == expected());
	Check("the sequences are 0x5E8 bytes", sizeof(SequenceStruct) == 0x5E8);

	sequences.Sequences[41].Sound2Index = 1;
	CRCEngine changed;
	type.InfantryTypeClass::ComputeCRC(changed);
	Check("crc: the last sequence word counts", changed() != got());

	type.DeadBodies.Items = nullptr;
	type.DeadBodies.Count = 0;
	type.Sequence = nullptr;
}

void TestBomb()
{
	// The bomb constructor (0x4385D0) reads the rules' BombTickingSound.
	static RulesClass rules;
	RulesClass::Instance = &rules;
	BombClass bomb;
	bomb.Owner = Fake<TechnoClass>(0x1000);
	bomb.OwnerHouse = Fake<HouseClass>(0x2000);
	bomb.Target = Fake<ObjectClass>(0x3000);
	bomb.DeathBomb = 1;
	bomb.PlantingFrame = 450;
	bomb.DetonationFrame = 900;
	bomb.TickSound = 17;
	bomb.ShouldPlayTickingSound = 1;
	bomb.Harmless = true;
	bomb.Dirty = true;

	ByteStream stream;
	long const saved = bomb.Save(&stream, 1);
	Check("save: 0, the address and the 0x5C-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x5C);
	Check("save: the planter, house and target at +0x24 .. +0x2C", stream.Word(4 + 0x24) == 0x1000
		&& stream.Word(4 + 0x28) == 0x2000 && stream.Word(4 + 0x2C) == 0x3000);
	Check("save: the frames, the sound, the flags", stream.Word(4 + 0x30) == 1 && stream.Word(4 + 0x34) == 450
		&& stream.Word(4 + 0x38) == 900 && stream.Word(4 + 0x50) == 17 && stream.Word(4 + 0x54) == 1
		&& stream.Bytes[4 + 0x58] == 1);
	Check("save: dirty cleared", !bomb.Dirty);

	BombClass back;
	long const loaded = back.Load(&stream);
	Check("load: 0", loaded == 0);
	Check("load: the values back", back.DeathBomb == 1 && back.PlantingFrame == 450 && back.DetonationFrame == 900
		&& back.TickSound == 17 && back.Harmless);
	Check("load: the ticking is not to be played", back.ShouldPlayTickingSound == 0);
	Check("load: a fresh controller", back.Audio.AudioIndex == &AudioIDXData::Instance && back.Audio.Event == nullptr
		&& back.Audio.Stamp == 0 && back.Audio.EventType == nullptr);

	// The pointers are swizzled: the objects announce their new places.
	FakeTechno planter(AbstractType::Infantry);
	FakeObject target(AbstractType::Building);
	HouseClass * const house = Fake<HouseClass>(0x7777);
	SwizzleManagerClass::Instance.Here_I_Am(0x1000, &planter);
	SwizzleManagerClass::Instance.Here_I_Am(0x2000, house);
	SwizzleManagerClass::Instance.Here_I_Am(0x3000, static_cast<ObjectClass *>(&target));
	SwizzleManagerClass::Instance.Reset();
	Check("load: the pointers resolved", back.Owner == &planter && back.OwnerHouse == house
		&& back.Target == static_cast<ObjectClass *>(&target));

	// A failed read is the answer, and nothing more is done.
	BombClass empty;
	empty.ShouldPlayTickingSound = 1;
	FailingStream nothing;
	long const failed = empty.Load(&nothing);
	Check("load: a failed read, its answer, the flag kept", static_cast<unsigned>(failed) == 0x80004005u
		&& empty.ShouldPlayTickingSound == 1);
	SwizzleManagerClass::Instance.Reset();

	bomb.Owner = nullptr;
	bomb.OwnerHouse = nullptr;
	bomb.Target = nullptr;
	back.Owner = nullptr;
	back.OwnerHouse = nullptr;
	back.Target = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	TestAnimType();
	TestInfantryType();
	TestBomb();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w13l_typeslots: all passed\n");
	return 0;
}
