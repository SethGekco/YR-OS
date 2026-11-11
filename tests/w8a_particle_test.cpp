// VERIFIES 0x62FE90 (ParticleSystemClass::PointerExpired, slot 10)
// VERIFIES 0x630100 (ParticleSystemClass::ComputeCRC, slot 13)
// VERIFIES 0x630220 (ParticleSystemClass::GetType, slot 34)
// VERIFIES 0x62D930 (ParticleClass::GetClassID)
// VERIFIES 0x62D980 (ParticleClass::WhatAmI)
// VERIFIES 0x62D970 (ParticleClass::Size)
// VERIFIES 0x62D770 (ParticleClass::InWhichLayer)
// VERIFIES 0x62D990 (ParticleClass::GetType)
// VERIFIES 0x62D6F0 (ParticleClass::Mark)
// VERIFIES 0x6447A0 (ParticleSystemTypeClass::GetClassID)
// VERIFIES 0x644930 (ParticleSystemTypeClass::WhatAmI)
// VERIFIES 0x644920 (ParticleSystemTypeClass::Size)
// VERIFIES 0x644940 (ParticleSystemTypeClass::SpawnAtMapCoords)
// VERIFIES 0x644950 (ParticleSystemTypeClass::CreateObject)
// The small slots of the particle classes and the three slots of the
// particle system that waited for them. Expected values by hand from the
// disassembly; the checksum is compared with one fed the same values by
// hand. The classes' unconverted slots are filled by local subclasses.
#include "fakes.h"

#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particletypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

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

struct TestParticle : Concrete<ParticleClass>
{
	CellStruct * GetFoundationData(bool) const override { return nullptr; }
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	int vt_entry_1E8() override { return 0; }
};

struct TestSystemType : ParticleSystemTypeClass
{
	void ComputeCRC(CRCEngine &) const override {}
	bool LoadFromINI(INIClass *) override { return false; }
};

// The system's two unconverted slots.
struct TestSystem : ParticleSystemClass
{
	void Update() override {}
	void DrawIt(Point2D const *, RectangleStruct const *) const override {}
	// ObjectClass slot 91 is pure (no body is converted yet).
	DamageState ReceiveDamage(int *, int, WarheadTypeClass *, ObjectClass *, bool, bool, HouseClass *) override { return DamageState::Unaffected; }
};

void TestSmallSlots()
{
	static TestParticle particle;
	Check("particle: kind", static_cast<int>(particle.WhatAmI()) == 0x16);
	Check("particle: size", particle.Size() == 0x138);
	Check("particle: layer", particle.ParticleClass::InWhichLayer() == Layer::Air);
	ClassID id{};
	ClassID const wantParticle{0x0E272DCCu, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	Check("particle: class id", particle.GetClassID(&id) == 0 && std::memcmp(&id, &wantParticle, sizeof id) == 0);
	Check("particle: class id without a pointer", particle.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	static ParticleTypeClass particleType;
	Check("particle: no type yet", particle.ParticleClass::GetType() == nullptr);
	particle.Type = &particleType;
	Check("particle: its type", particle.ParticleClass::GetType() == &particleType);
	particle.Type = nullptr;
	// Mark: ObjectClass's answer. In limbo (as a fresh object is) nothing
	// is done; out of limbo a change is.
	Check("particle: mark in limbo", !particle.ParticleClass::Mark(MarkType::Change));
	particle.InLimbo = false;
	particle.IsOnMap = true;
	Check("particle: mark on the map", particle.ParticleClass::Mark(MarkType::Change));
	particle.IsOnMap = false;
	particle.InLimbo = true;

	static TestSystemType type;
	Check("type: kind", static_cast<int>(type.WhatAmI()) == 0x19);
	Check("type: size", type.Size() == 0x310);
	ClassID const wantType{0x703E044Au, 0x0FB1, 0x11D2, {0x81, 0x72, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	Check("type: class id", type.GetClassID(&id) == 0 && std::memcmp(&id, &wantType, sizeof id) == 0);
	Check("type: class id without a pointer", type.GetClassID(nullptr) == static_cast<long>(0x80004003u));
	CellStruct cell{3, 4};
	Check("type: not spawned on the map", !type.SpawnAtMapCoords(&cell, nullptr));
	Check("type: makes no object", type.CreateObject(nullptr) == nullptr);
}

void TestSystemSlots()
{
	static TestSystemType type;
	static TestParticle first;
	static TestParticle second;
	static TestParticle third;
	static TestParticle stranger;
	static FakeObject owner(AbstractType::Terrain);
	static FakeObject target(AbstractType::Terrain);
	static TestSystem system;
	system.Type = &type;
	Check("system: its type", system.ParticleSystemClass::GetType() == &type);
	system.Particles.AddItem(&first);
	system.Particles.AddItem(&second);
	system.Particles.AddItem(&third);
	system.Owner = &owner;
	system.Target = &target;
	system.SpawnFrames = 7;
	system.Lifetime = 90;
	first.UniqueID = 101;
	second.UniqueID = 102;
	third.UniqueID = 103;
	owner.UniqueID = 201;
	target.UniqueID = 202;

	// The checksum: the base's words, the three ids, the owner's and the
	// target's, then the two counts.
	CRCEngine got;
	system.ParticleSystemClass::ComputeCRC(got);
	CRCEngine want;
	system.ObjectClass::ComputeCRC(want);
	for (int value : {101, 102, 103, 201, 202}) {
		want(value);
	}
	want(7.0f); // SpawnFrames is a float
	want(90);
	Check("crc: all parts", got() == want());
	system.Owner = nullptr;
	CRCEngine noOwner;
	system.ParticleSystemClass::ComputeCRC(noOwner);
	CRCEngine wantNoOwner;
	system.ObjectClass::ComputeCRC(wantNoOwner);
	for (int value : {101, 102, 103, 202}) {
		wantNoOwner(value);
	}
	wantNoOwner(7.0f);
	wantNoOwner(90);
	Check("crc: without an owner", noOwner() == wantNoOwner());
	Check("crc: the owner counted", noOwner() != want());
	system.Owner = &owner;

	// A pointer that is nothing of the system's.
	system.ParticleSystemClass::PointerExpired(&stranger, true);
	Check("expired: a stranger", system.Particles.Count == 3 && system.Type == &type && system.Owner == &owner
		&& system.Target == &target && !system.TimeToDie);
	// A particle leaves the list; the others close up.
	system.ParticleSystemClass::PointerExpired(&second, true);
	Check("expired: a particle", system.Particles.Count == 2 && system.Particles.Items[0] == &first
		&& system.Particles.Items[1] == &third);
	Check("expired: a particle, nothing else", system.Owner == &owner && system.Target == &target && !system.TimeToDie);
	system.ParticleSystemClass::PointerExpired(&target, false);
	Check("expired: the target", system.Target == nullptr && system.Owner == &owner && !system.TimeToDie);
	system.ParticleSystemClass::PointerExpired(&type, false);
	Check("expired: the type", system.Type == nullptr && !system.TimeToDie);
	system.ParticleSystemClass::PointerExpired(&owner, false);
	Check("expired: the owner tells the system to die", system.Owner == nullptr && system.TimeToDie);
	Check("expired: the particles stay", system.Particles.Count == 2);
	// ObjectClass's part runs too: the next object in a cell's chain.
	system.NextObject = &first;
	first.NextObject = &third;
	system.ParticleSystemClass::PointerExpired(&first, true);
	Check("expired: the base's part", system.NextObject == &third && system.Particles.Count == 1);
	system.NextObject = nullptr;
	first.NextObject = nullptr;
	system.Particles.Clear();
	system.TimeToDie = false;
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	static RulesClass rules;
	ScenarioClass::Instance = &scenario;
	RulesClass::Instance = &rules;
	TestSmallSlots();
	TestSystemSlots();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
