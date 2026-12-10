// VERIFIES 0x427530
// VERIFIES 0x428B80
// VERIFIES 0x428EA0
// VERIFIES 0x427880 (AnimTypeClass::~AnimTypeClass, the plain destructor: the same body)
// VERIFIES 0x428970
// VERIFIES 0x46C890
// VERIFIES 0x46BE10 (BulletTypeClass::~BulletTypeClass, the plain destructor: the same body)
// The animation type's INI constructor, FindOrAllocate, destructor and Save,
// and the projectile type's destructor (wave 14b, lower range).
//
// Expected values by hand from the disassembly: the constructor's stores
// (Elasticity is the float 0.8 widened, 0x3FE99999A0000000; the layer is
// 3, Air), the lists each type joins and leaves, and the bytes Save
// writes (four for the address, then Size(), 0x378). A test listener on
// the invalid-type list hears what the destructors announce.
#include "fakes.h"

#include "abstracttype/abstracttypeclass.h"
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "types/objecttypeclass.h"

#include <bit>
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

// Hears every announcement on the list it is put on.
struct Ear : AbstractClass
{
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		Heard.push_back(object);
		Removed = removed;
	}
	std::vector<AbstractClass *> Heard;
	bool Removed = false;
};

template<class T>
bool Listed(DynamicVectorClass<T> const & vector, T item)
{
	for (int i = 0; i < vector.Count; ++i) {
		if (vector.Items[i] == item) {
			return true;
		}
	}
	return false;
}

bool ListensForTypes(AbstractClass * object)
{
	return Listed(PointerExpiredNotification::NotifyInvalidType.Array, object);
}

// A stream over a byte vector (for Save).
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		(void)buffer;
		(void)count;
		if (read != nullptr) {
			*read = 0;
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
	std::vector<unsigned char> Bytes;
};

void TestAnimTypeConstructor()
{
	int const before = AnimTypeClass::Array.Count;
	AnimTypeClass * const boom = new AnimTypeClass("BOOM");
	Check("anim type: named, its image the ID", std::strcmp(boom->ID, "BOOM") == 0
		&& std::strcmp(boom->ImageFile, "BOOM") == 0);
	Check("anim type: appended to Array, ArrayIndex its place", AnimTypeClass::Array.Count == before + 1
		&& AnimTypeClass::Array.Items[before] == boom && boom->ArrayIndex == before
		&& AnimTypeClass::ArrayItems == AnimTypeClass::Array.Items && AnimTypeClass::ArrayCount == before + 1);
	Check("anim type: listens for types, in the base arrays", ListensForTypes(boom)
		&& Listed(AbstractTypeClass::Array, static_cast<AbstractTypeClass *>(boom))
		&& Listed(ObjectTypeClass::Array, static_cast<ObjectTypeClass *>(boom)));
	Check("anim type: Rate 1, the -1s", boom->Rate == 1 && boom->MakeInfantry == -1 && boom->Report == -1
		&& boom->StopSound == -1 && boom->SpawnsParticle == -1);
	Check("anim type: Elasticity the float 0.8", std::bit_cast<std::uint64_t>(boom->Elasticity) == 0x3FE99999A0000000ull);
	Check("anim type: the speeds", boom->MinZVel == 3.5 && boom->unknown_double_320 == 3.5 && boom->MaxXYVel == 15.0);
	Check("anim type: the Air layer", boom->Layer == Layer::Air);
	Check("anim type: drawn with the cell, removed by fog", boom->ShouldUseCellDrawer && boom->ShouldFogRemove
		&& !boom->UseNormalLight && !boom->DoubleThick && !boom->PsiWarning);
	Check("anim type: the zeros", boom->Start == 0 && boom->End == 0 && boom->LoopEnd == 0 && boom->Next == nullptr
		&& boom->Spawns == nullptr && boom->BounceAnim == nullptr && boom->ExpireAnim == nullptr
		&& boom->TrailerAnim == nullptr && boom->Warhead == nullptr && boom->TiberiumSpawnType == nullptr
		&& boom->Damage == 0.0 && boom->YDrawOffset == 0 && boom->DamageRadius == 0);
	Check("anim type: a logic object nobody selects or targets", boom->IsLogic && boom->RadarInvisible
		&& !boom->Selectable && !boom->LegalTarget && boom->Insignificant && boom->Immune && !boom->AllowCellContent);

	AnimTypeClass * const smoke = new AnimTypeClass("SMOKE");
	Check("anim type: the next one follows", smoke->ArrayIndex == before + 1 && AnimTypeClass::Array.Items[before + 1] == smoke);

	// FindOrAllocate: the two names of none, any case; a known name in any
	// case; a new name makes a type.
	Check("find: <none> and none are null", AnimTypeClass::FindOrAllocate("<none>") == nullptr
		&& AnimTypeClass::FindOrAllocate("NONE") == nullptr && AnimTypeClass::FindOrAllocate("<NoNe>") == nullptr);
	Check("find: no type made for them", AnimTypeClass::Array.Count == before + 2);
	Check("find: a known name, any case", AnimTypeClass::FindOrAllocate("smoke") == smoke
		&& AnimTypeClass::FindOrAllocate("Boom") == boom);
	AnimTypeClass * const fresh = AnimTypeClass::FindOrAllocate("FRESH");
	Check("find: a new name makes one", fresh != nullptr && std::strcmp(fresh->ID, "FRESH") == 0
		&& AnimTypeClass::Array.Count == before + 3 && fresh->ArrayIndex == before + 2 && fresh->Rate == 1);
	Check("find: and finds it next time", AnimTypeClass::FindOrAllocate("fresh") == fresh);

	// The destructor: out of both lists, without an announcement (the
	// listener hears nothing); the later types move down and keep their
	// old ArrayIndex.
	Ear ear;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(&ear);
	AbstractClass * const boomId = boom;
	delete boom;
	Check("anim type gone: out of Array, the rest down", AnimTypeClass::Array.Count == before + 2
		&& AnimTypeClass::Array.Items[before] == smoke && AnimTypeClass::Array.Items[before + 1] == fresh);
	Check("anim type gone: ArrayIndex not renumbered", smoke->ArrayIndex == before + 1);
	Check("anim type gone: not announced", ear.Heard.empty());
	Check("anim type gone: no longer listening", !ListensForTypes(boomId));
	// A type of the loading path was never listed: nothing changes.
	{
		AnimTypeClass loaded;
	}
	Check("anim type of the loading path gone: the lists unchanged", AnimTypeClass::Array.Count == before + 2
		&& ear.Heard.empty());
	delete fresh;
	delete smoke;
	Check("anim types gone", AnimTypeClass::Array.Count == before);
	int const at = PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(&ear);
	PointerExpiredNotification::NotifyInvalidType.Array.RemoveItem(at);
}

void TestAnimTypeSave()
{
	AnimTypeClass type;
	ByteStream out;
	Check("anim type save: S_OK", type.Save(&out, 1) == 0);
	Check("anim type save: the address and 0x378 bytes", out.Bytes.size() == 4 + 0x378);
	Check("anim type save: no stream, E_POINTER as it is",
		type.Save(nullptr, 1) == static_cast<long>(static_cast<int>(0x80004003u)));
}

void TestBulletTypeDestructor()
{
	LentRules rules; // the announcement tells the rules
	int const before = BulletTypeClass::Array.Count;
	BulletTypeClass * const shell = new BulletTypeClass("SHELL");
	BulletTypeClass * const flak = new BulletTypeClass("FLAK");
	Check("bullet types: listed", BulletTypeClass::Array.Count == before + 2 && ListensForTypes(shell) && ListensForTypes(flak));
	Ear ear;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(&ear);

	AbstractClass * const shellId = shell;
	ObjectTypeClass * const shellObject = shell;
	delete shell;
	Check("bullet type gone: announced, for good", ear.Heard.size() == 1
		&& ear.Heard[0] == shellId && ear.Removed);
	Check("bullet type gone: out of Array, the rest down", BulletTypeClass::Array.Count == before + 1
		&& BulletTypeClass::Array.Items[before] == flak);
	Check("bullet type gone: no longer listening", !ListensForTypes(shellId) && ListensForTypes(flak));
	Check("bullet type gone: out of the base arrays", !Listed(ObjectTypeClass::Array, shellObject));

	// A type of the loading path is announced too; the lists stay.
	{
		BulletTypeClass loaded;
	}
	Check("bullet type of the loading path gone: announced", ear.Heard.size() == 2);
	Check("bullet type of the loading path gone: the lists unchanged", BulletTypeClass::Array.Count == before + 1);

	delete flak;
	Check("bullet types gone", BulletTypeClass::Array.Count == before && ear.Heard.size() == 3);
	int const at = PointerExpiredNotification::NotifyInvalidType.Array.FindItemIndex(&ear);
	PointerExpiredNotification::NotifyInvalidType.Array.RemoveItem(at);
}

} // namespace

int main()
{
	TestAnimTypeConstructor();
	TestAnimTypeSave();
	TestBulletTypeDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
