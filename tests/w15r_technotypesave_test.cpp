// The techno type's Save and its three list savers (wave 15a, rules agent).
// Expected values by hand from the disassembly of 0x716DC0: ObjectTypeClass's
// part first, then twenty lists in the executable's order (Dock, DebrisTypes,
// DebrisAnims, VoiceSelect, VoiceSelectEnslaved, VoiceSelectDeactivated,
// VoiceMove, VoiceAttack, VoiceSpecialAttack inline; VoiceDie, VoiceFeedback,
// MoveSound, DieSound through 0x67A520; Explosion, DestroyAnim through
// 0x67A4A0; DebrisMaximums, Prerequisite, PrerequisiteOverride through
// 0x67A520; the two particle system lists through 0x717B20), each its count
// then 4 bytes per entry, no write's answer looked at.
// VERIFIES 0x716DC0
// VERIFIES 0x67A520
// VERIFIES 0x67A4A0
// VERIFIES 0x717B20
// VERIFIES 0x41CE90
// VERIFIES 0x7480B0
// VERIFIES 0x465300
// VERIFIES 0x524B60
// VERIFIES 0x74B8D0
// VERIFIES 0x74B810
// The derived types' Saves by hand from their disassembly: aircraft and
// unit types answer TechnoTypeClass's part (a failure as it is, else 0);
// a building type adds DockingOffsets' capacity and 12 bytes per offset
// (the first failure answered); an infantry type adds VoiceComment,
// DeadBodies and DeathAnims and the 0x5E8 bytes of its sequences. The
// voxel animation type's Save is ObjectTypeClass's; its Load hands
// Warhead, BounceAnim, ExpireAnim, TrailerAnim, Spawns and AttachedSystem
// to the swizzle manager (the image offsets are the class's).
#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "swizzle/swizzlemanagerclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"
#include "w12a_typerules.h"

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

// A stream that keeps what is written; the write numbered `FailWriteAt`
// (from 1) and every later one fail.
struct Tape : IStream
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
		if (++Writes >= FailWriteAt && FailWriteAt != 0) {
			return static_cast<long>(0x80004005u);
		}
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t at) const
	{
		return Bytes[at] | Bytes[at + 1] << 8 | Bytes[at + 2] << 16 | static_cast<unsigned>(Bytes[at + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
	int Writes = 0;
	int FailWriteAt = 0;
};

template<class T>
T * Fake(unsigned address)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(address));
}

void TestSave()
{
	UnitTypeClass * const type = GameNew<UnitTypeClass>("W15RSAVE");
	TechnoTypeClass & techno = *type;
	techno.Dock.Clear();
	techno.Dock.AddItem(Fake<BuildingTypeClass>(0x1000));
	techno.DebrisTypes.Clear();
	techno.DebrisAnims.Clear();
	techno.DebrisAnims.AddItem(Fake<AnimTypeClass>(0x2000));
	techno.VoiceSelect.Clear();
	techno.VoiceSelect.AddItem(5);
	techno.VoiceSelect.AddItem(6);
	techno.VoiceSelectEnslaved.Clear();
	techno.VoiceSelectDeactivated.Clear();
	techno.VoiceMove.Clear();
	techno.VoiceMove.AddItem(7);
	techno.VoiceAttack.Clear();
	techno.VoiceSpecialAttack.Clear();
	techno.VoiceDie.Clear();
	techno.VoiceDie.AddItem(8);
	techno.VoiceFeedback.Clear();
	techno.MoveSound.Clear();
	techno.DieSound.Clear();
	techno.DieSound.AddItem(9);
	techno.Explosion.Clear();
	techno.Explosion.AddItem(Fake<AnimTypeClass>(0x3000));
	techno.Explosion.AddItem(Fake<AnimTypeClass>(0x3004));
	techno.DestroyAnim.Clear();
	techno.DebrisMaximums.Clear();
	techno.DebrisMaximums.AddItem(4);
	techno.Prerequisite.Clear();
	techno.Prerequisite.AddItem(10);
	techno.Prerequisite.AddItem(11);
	techno.PrerequisiteOverride.Clear();
	techno.DamageParticleSystems.Clear();
	techno.DamageParticleSystems.AddItem(Fake<ParticleSystemTypeClass>(0x4000));
	techno.DestroyParticleSystems.Clear();

	// ObjectTypeClass's part alone, to know where the lists begin.
	Tape head;
	Check("object part: 0", techno.ObjectTypeClass::Save(&head, 0) == 0);
	std::size_t const at = head.Bytes.size();

	Tape tape;
	Check("save: 0", techno.Save(&tape, 0) == 0);
	std::vector<unsigned> const expected = {
		1, 0x1000,       // Dock
		0,               // DebrisTypes
		1, 0x2000,       // DebrisAnims
		2, 5, 6,         // VoiceSelect
		0, 0,            // VoiceSelectEnslaved, VoiceSelectDeactivated
		1, 7,            // VoiceMove
		0, 0,            // VoiceAttack, VoiceSpecialAttack
		1, 8,            // VoiceDie
		0, 0,            // VoiceFeedback, MoveSound
		1, 9,            // DieSound
		2, 0x3000, 0x3004, // Explosion
		0,               // DestroyAnim
		1, 4,            // DebrisMaximums
		2, 10, 11,       // Prerequisite
		0,               // PrerequisiteOverride
		1, 0x4000,       // DamageParticleSystems
		0,               // DestroyParticleSystems
	};
	Check("save: the object part first", tape.Bytes.size() >= at
		&& std::memcmp(tape.Bytes.data(), head.Bytes.data(), at) == 0);
	Check("save: twenty lists, 33 words", tape.Bytes.size() == at + 4 * expected.size() && expected.size() == 33);
	if (tape.Bytes.size() == at + 4 * expected.size()) {
		bool same = true;
		for (std::size_t i = 0; i < expected.size(); ++i) {
			if (tape.Word(at + 4 * i) != expected[i]) {
				std::printf("word %zu: %X, expected %X\n", i, tape.Word(at + 4 * i), expected[i]);
				same = false;
			}
		}
		Check("save: the lists in order", same);
	}

	// ObjectTypeClass's failure is the answer, and nothing more is written.
	Tape failFirst;
	failFirst.FailWriteAt = 1;
	Check("save: the object part's error", techno.Save(&failFirst, 0) == static_cast<long>(0x80004005u)
		&& failFirst.Writes == 1);

	// The lists' write errors are not looked at: every write is still made.
	Tape failLists;
	failLists.FailWriteAt = head.Writes + 1;
	Check("save: list errors ignored", techno.Save(&failLists, 0) == 0 && failLists.Bytes.size() == at
		&& failLists.Writes == head.Writes + 33);

	// The savers on their own.
	Tape alone;
	DynamicVectorClass<int> numbers;
	numbers.AddItem(-1);
	TechnoTypeClass::SaveIntList(&alone, numbers);
	TechnoTypeClass::SaveAnimList(&alone, techno.DestroyAnim);
	TechnoTypeClass::SaveParticleSystemList(&alone, techno.DamageParticleSystems);
	Check("savers: count and entries", alone.Bytes.size() == 4 * 5 && alone.Word(0) == 1
		&& alone.Word(4) == 0xFFFFFFFFu && alone.Word(8) == 0 && alone.Word(12) == 1 && alone.Word(16) == 0x4000);

	// The fake pointers are not the type's to keep.
	techno.Dock.Clear();
	techno.DebrisAnims.Clear();
	techno.Explosion.Clear();
	techno.DamageParticleSystems.Clear();
}

// The lists TechnoTypeClass::Save writes, all emptied: 20 counts of 0.
void EmptyLists(TechnoTypeClass & techno)
{
	techno.Dock.Clear();
	techno.DebrisTypes.Clear();
	techno.DebrisAnims.Clear();
	techno.VoiceSelect.Clear();
	techno.VoiceSelectEnslaved.Clear();
	techno.VoiceSelectDeactivated.Clear();
	techno.VoiceMove.Clear();
	techno.VoiceAttack.Clear();
	techno.VoiceSpecialAttack.Clear();
	techno.VoiceDie.Clear();
	techno.VoiceFeedback.Clear();
	techno.MoveSound.Clear();
	techno.DieSound.Clear();
	techno.Explosion.Clear();
	techno.DestroyAnim.Clear();
	techno.DebrisMaximums.Clear();
	techno.Prerequisite.Clear();
	techno.PrerequisiteOverride.Clear();
	techno.DamageParticleSystems.Clear();
	techno.DestroyParticleSystems.Clear();
}

void TestDerivedSaves()
{
	// Aircraft and unit types: TechnoTypeClass's bytes, 0 or the failure.
	AircraftTypeClass * const plane = GameNew<AircraftTypeClass>("W15RASAV");
	EmptyLists(*plane);
	plane->VoiceMove.AddItem(12);
	Tape planeTape;
	Tape planeBase;
	Check("aircraft save: 0", plane->Save(&planeTape, 0) == 0);
	plane->TechnoTypeClass::Save(&planeBase, 0);
	Check("aircraft save: TechnoTypeClass's bytes", planeTape.Bytes == planeBase.Bytes && !planeTape.Bytes.empty());
	Tape planeFail;
	planeFail.FailWriteAt = 1;
	Check("aircraft save: the failure", plane->Save(&planeFail, 0) == static_cast<long>(0x80004005u));

	UnitTypeClass * const tank = GameNew<UnitTypeClass>("W15RUSAV");
	EmptyLists(*tank);
	Tape tankTape;
	Tape tankBase;
	Check("unit save: 0", tank->Save(&tankTape, 0) == 0);
	tank->TechnoTypeClass::Save(&tankBase, 0);
	Check("unit save: TechnoTypeClass's bytes", tankTape.Bytes == tankBase.Bytes);
	Tape tankFail;
	tankFail.FailWriteAt = 1;
	Check("unit save: the failure", tank->Save(&tankFail, 0) == static_cast<long>(0x80004005u));

	// Building types: the docking offsets' capacity, then 12 bytes each.
	BuildingTypeClass * const depot = GameNew<BuildingTypeClass>("W15RBSAV");
	EmptyLists(*depot);
	depot->DockingOffsets.Clear();
	depot->DockingOffsets.SetCapacity(2, nullptr);
	depot->DockingOffsets.Items[0] = CoordStruct{1, 2, 3};
	depot->DockingOffsets.Items[1] = CoordStruct{-4, 5, -6};
	Tape depotBase;
	depot->TechnoTypeClass::Save(&depotBase, 0);
	std::size_t const at = depotBase.Bytes.size();
	Tape depotTape;
	Check("building save: 0", depot->Save(&depotTape, 0) == 0);
	Check("building save: capacity and offsets", depotTape.Bytes.size() == at + 4 + 24
		&& depotTape.Word(at) == 2 && depotTape.Word(at + 4) == 1 && depotTape.Word(at + 12) == 3
		&& depotTape.Word(at + 16) == static_cast<unsigned>(-4) && depotTape.Word(at + 24) == static_cast<unsigned>(-6));
	Tape depotFailCount;
	depotFailCount.FailWriteAt = depotBase.Writes + 1;
	Check("building save: the capacity's failure", depot->Save(&depotFailCount, 0) == static_cast<long>(0x80004005u)
		&& depotFailCount.Writes == depotBase.Writes + 1);
	Tape depotFailOffset;
	depotFailOffset.FailWriteAt = depotBase.Writes + 2;
	Check("building save: an offset's failure ends it", depot->Save(&depotFailOffset, 0) == static_cast<long>(0x80004005u)
		&& depotFailOffset.Writes == depotBase.Writes + 2);
	Tape depotFail;
	depotFail.FailWriteAt = 1;
	Check("building save: TechnoTypeClass's failure", depot->Save(&depotFail, 0) == static_cast<long>(0x80004005u)
		&& depotFail.Writes == 1);

	// Infantry types: three lists, then the sequences.
	InfantryTypeClass * const soldier = GameNew<InfantryTypeClass>("W15RISAV");
	EmptyLists(*soldier);
	soldier->VoiceComment.Clear();
	soldier->VoiceComment.AddItem(3);
	soldier->DeadBodies.Clear();
	soldier->DeadBodies.AddItem(Fake<AnimTypeClass>(0x5000));
	soldier->DeathAnims.Clear();
	soldier->Sequence->Sequences[1].StartFrame = 77;
	Tape soldierBase;
	soldier->TechnoTypeClass::Save(&soldierBase, 0);
	std::size_t const from = soldierBase.Bytes.size();
	Tape soldierTape;
	Check("infantry save: 0", soldier->Save(&soldierTape, 0) == 0);
	Check("infantry save: lists then sequences", soldierTape.Bytes.size() == from + 8 + 8 + 4 + 0x5E8
		&& soldierTape.Word(from) == 1 && soldierTape.Word(from + 4) == 3 && soldierTape.Word(from + 8) == 1
		&& soldierTape.Word(from + 12) == 0x5000 && soldierTape.Word(from + 16) == 0
		&& soldierTape.Word(from + 20 + 0x24) == 77 && soldierTape.Word(from + 20 + 0x0C) == static_cast<unsigned>(-1));
	Tape soldierFailLists;
	soldierFailLists.FailWriteAt = soldierBase.Writes + 1;
	Check("infantry save: list errors ignored", soldier->Save(&soldierFailLists, 0) == 0
		&& soldierFailLists.Writes == soldierBase.Writes + 2 + 2 + 1 + 1);
	Tape soldierFail;
	soldierFail.FailWriteAt = 1;
	Check("infantry save: TechnoTypeClass's failure", soldier->Save(&soldierFail, 0) == static_cast<long>(0x80004005u)
		&& soldierFail.Writes == 1);
	// Without sequences the executable hands the stream a null pointer.
	if constexpr (Fixes::Enabled) {
		SequenceStruct * const sequence = soldier->Sequence;
		soldier->Sequence = nullptr;
		Tape soldierNoSequence;
		Check("infantry save: no sequences, none written (fix)", soldier->Save(&soldierNoSequence, 0) == 0
			&& soldierNoSequence.Bytes.size() == from + 20);
		soldier->Sequence = sequence;
	}
	soldier->DeadBodies.Clear();
}

void TestVoxelAnim()
{
	VoxelAnimTypeClass * const type = GameNew<VoxelAnimTypeClass>("W15RVXSAV");
	type->Duration = 44;
	type->MaxZVel = 6.25;
	type->IsMeteor = true;
	type->SpawnCount = 3;
	type->Damage = 90;
	type->IsTiberium = true;
	type->Warhead = Fake<WarheadTypeClass>(0x6000);
	type->BounceAnim = Fake<AnimTypeClass>(0x6004);
	type->Spawns = Fake<VoxelAnimTypeClass>(0x6008);
	Tape tape;
	Check("voxel anim save: 0", type->Save(&tape, 0) == 0);
	Check("voxel anim save: the address and the image", tape.Bytes.size() == 4 + 0x308);
	if (tape.Bytes.size() == 4 + 0x308) {
		Check("voxel anim save: image fields", tape.Word(4 + 0x29C) == 44 && tape.Bytes[4 + 0x2D0] == 1
			&& tape.Word(4 + 0x2D8) == 3 && tape.Word(4 + 0x2F0) == 90 && tape.Bytes[4 + 0x300] == 1
			&& tape.Word(4 + 0x2F8) == 0x6000 && tape.Word(4 + 0x2E4) == 0x6004 && tape.Word(4 + 0x2D4) == 0x6008
			&& tape.Word(4 + 0x2FC) == 0);
	}
	Tape failing;
	failing.FailWriteAt = 1;
	Check("voxel anim save: the failure", type->Save(&failing, 0) == static_cast<long>(0x80004005u));

	VoxelAnimTypeClass loaded;
	int const swizzles = SwizzleManagerClass::Instance.Swizzles_Old.Count;
	Check("voxel anim load: 0", loaded.Load(&tape) == 0);
	Check("voxel anim load: fields", loaded.Duration == 44 && loaded.MaxZVel == 6.25 && loaded.IsMeteor
		&& loaded.SpawnCount == 3 && loaded.Damage == 90 && loaded.IsTiberium);
	Check("voxel anim load: three pointers to the swizzle manager", loaded.Warhead == nullptr
		&& loaded.BounceAnim == nullptr && loaded.Spawns == nullptr && loaded.AttachedSystem == nullptr
		&& SwizzleManagerClass::Instance.Swizzles_Old.Count == swizzles + 3);
	if (SwizzleManagerClass::Instance.Swizzles_Old.Count == swizzles + 3) {
		auto const & old = SwizzleManagerClass::Instance.Swizzles_Old;
		Check("voxel anim load: Warhead, BounceAnim, then Spawns", old.Items[swizzles].ID == 0x6000
			&& old.Items[swizzles + 1].ID == 0x6004 && old.Items[swizzles + 2].ID == 0x6008);
	}
	SwizzleManagerClass::Instance.Swizzles_New.Clear();
	SwizzleManagerClass::Instance.Swizzles_Old.Clear();
	type->Warhead = nullptr;
	type->BounceAnim = nullptr;
	type->Spawns = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	TestSave();
	TestDerivedSaves();
	TestVoxelAnim();
	if (failures == 0) {
		std::printf("w15r_technotypesave: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
