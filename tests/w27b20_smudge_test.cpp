// The destructors that announce an object and take it out of its list
// (ScriptClass, ScriptTypeClass, SmudgeClass, SmudgeTypeClass), the smudge
// type's loading constructor and the [Smudge] reader (wave 27, batch 20).
// Expected values by hand from the disassembly: each destructor announces
// the object as gone (seen here by DisplayClass::CurrentBuilding, which
// AnnounceExpiredPointer clears for any kind), searches its list through
// slot 4 and removes it in line (the later entries moved down); the smudge
// type frees its image first, whoever owns it; the smudge object goes to
// limbo only while the game runs. The loading constructor is
// ObjectTypeClass's (the image pointer cleared, the UI name resolved
// again). Read_INI: for each [Smudge] entry, strtok over "," for the type,
// x, y and an optional flag; an unknown type or no x skips the entry, a
// flag other than 0 skips it; otherwise a smudge of that type at the
// cell's centre with owner -1 (here, with the game not running, it cannot
// be put down and is queued for destruction).
// VERIFIES 0x691460
// VERIFIES 0x691770
// VERIFIES 0x6B4B40
// VERIFIES 0x6B4C80
// VERIFIES 0x6B5370
// VERIFIES 0x6B53A0
#include "display/displayclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "smudge/smudgeclass.h"
#include "smudge/smudgetypeclass.h"
#include "team/scriptclass.h"
#include "team/scripttypeclass.h"
#include "trigger/destroyedobjects.h"

#include <cstdio>
#include <cstdlib>
#include <new>

// operator delete seen: whether the watched block was freed.
namespace {
void const * watched = nullptr;
bool watchedFreed = false;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && block == watched) {
		watchedFreed = true;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	if (block != nullptr && block == watched) {
		watchedFreed = true;
	}
	std::free(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The announcement: AnnounceExpiredPointer clears the building being
// placed when it is the object, whatever its kind.
void Watch(void * object)
{
	DisplayClass::Instance.CurrentBuilding = static_cast<ObjectClass *>(object);
}

bool Announced()
{
	return DisplayClass::Instance.CurrentBuilding == nullptr;
}

void TestScripts()
{
	ScriptTypeClass & type = *new ScriptTypeClass("W27B20_SCRIPT"); // never deleted
	int const before = ScriptClass::Array.Count;
	alignas(ScriptClass) unsigned char storage[sizeof(ScriptClass)];
	ScriptClass * const first = new ScriptClass(&type);
	ScriptClass * const middle = new (storage) ScriptClass(&type);
	ScriptClass * const last = new ScriptClass(&type);
	Check("script: three listed", ScriptClass::Array.Count == before + 3);
	Watch(middle);
	middle->~ScriptClass();
	Check("script: announced", Announced());
	Check("script: the middle one out, the last moved down", ScriptClass::Array.Count == before + 2
		&& ScriptClass::Array.Items[before] == first && ScriptClass::Array.Items[before + 1] == last);
	delete last;
	delete first;
	Check("script: all gone", ScriptClass::Array.Count == before);

	int const types = ScriptTypeClass::Array.Count;
	alignas(ScriptTypeClass) unsigned char typeStorage[sizeof(ScriptTypeClass)];
	ScriptTypeClass * const made = new (typeStorage) ScriptTypeClass("W27B20_GONE");
	ScriptTypeClass & after = *new ScriptTypeClass("W27B20_AFTER"); // never deleted
	Check("script type: listed", ScriptTypeClass::Array.Count == types + 2
		&& ScriptTypeClass::Array.Items[types] == made);
	Watch(made);
	made->~ScriptTypeClass();
	Check("script type: announced", Announced());
	Check("script type: out, the next moved down", ScriptTypeClass::Array.Count == types + 1
		&& ScriptTypeClass::Array.Items[types] == &after);
}

void TestSmudgeTypes()
{
	int const before = SmudgeTypeClass::Array.Count;
	alignas(SmudgeTypeClass) unsigned char storage[sizeof(SmudgeTypeClass)];
	SmudgeTypeClass * const made = new (storage) SmudgeTypeClass("W27B20_GONE");
	SmudgeTypeClass & after = *new SmudgeTypeClass("W27B20_KEPT"); // never deleted
	Check("smudge type: listed", SmudgeTypeClass::Array.Count == before + 2
		&& SmudgeTypeClass::Array.Items[before] == made);
	// An image the type does not own is freed all the same.
	void * const image = ::operator new(16);
	made->Image = static_cast<SHPStruct *>(image);
	watched = image;
	watchedFreed = false;
	Watch(made);
	made->~SmudgeTypeClass();
	Check("smudge type: the image freed", watchedFreed);
	Check("smudge type: announced", Announced());
	Check("smudge type: out, the next moved down", SmudgeTypeClass::Array.Count == before + 1
		&& SmudgeTypeClass::Array.Items[before] == &after);

	// Without an image nothing is freed.
	SmudgeTypeClass * const plain = new (storage) SmudgeTypeClass("W27B20_PLAIN");
	plain->~SmudgeTypeClass();
	Check("smudge type: no image", SmudgeTypeClass::Array.Count == before + 1);

	// The loading constructor: the image pointer forgotten (not freed),
	// the UI name resolved again (no label: the empty string).
	static WideChar const stale[] = u"stale";
	after.Image = reinterpret_cast<SHPStruct *>(0x1234);
	after.UIName = stale;
	after.ConstructNoInit();
	Check("smudge type no-init: the image forgotten", after.Image == nullptr);
	Check("smudge type no-init: the UI name resolved", after.UIName != stale && after.UIName != nullptr
		&& after.UIName[0] == 0);
	Check("smudge type no-init: still listed", SmudgeTypeClass::FindIndex("W27B20_KEPT") == before);
}

void TestSmudges()
{
	SmudgeTypeClass & type = *new SmudgeTypeClass("W27B20_OBJ"); // never deleted
	bool const savedActive = Game::IsActive;
	int const before = SmudgeClass::Array.Count;
	alignas(SmudgeClass) unsigned char storage[sizeof(SmudgeClass)];
	SmudgeClass * const first = new SmudgeClass(&type, CoordStruct{0, 0, 0}, -1);
	SmudgeClass * const middle = new (storage) SmudgeClass(&type, CoordStruct{0, 0, 0}, -1);
	SmudgeClass * const last = new SmudgeClass(&type, CoordStruct{0, 0, 0}, -1);
	Check("smudge: three listed", SmudgeClass::Array.Count == before + 3);
	Game::IsActive = false;
	Watch(middle);
	middle->~SmudgeClass();
	Check("smudge: announced", Announced());
	Check("smudge: the middle one out, the last moved down", SmudgeClass::Array.Count == before + 2
		&& SmudgeClass::Array.Items[before] == first && SmudgeClass::Array.Items[before + 1] == last);
	// While the game runs, a smudge in limbo is asked to go to limbo again
	// (ObjectClass::Limbo refuses): the rest as before.
	Game::IsActive = true;
	SmudgeClass * const again = new (storage) SmudgeClass(&type, CoordStruct{0, 0, 0}, -1);
	again->~SmudgeClass();
	Check("smudge: running, in limbo", SmudgeClass::Array.Count == before + 2);
	Game::IsActive = false;
	delete last;
	delete first;
	Check("smudge: all gone", SmudgeClass::Array.Count == before);
	Game::IsActive = savedActive;
}

// Deletes the smudge objects queued for destruction since `from`.
void Sweep(int from)
{
	while (DestroyedObjects.Count > from) {
		AbstractClass * const gone = DestroyedObjects.Items[DestroyedObjects.Count - 1];
		--DestroyedObjects.Count;
		delete gone;
	}
}

SmudgeClass * Queued(int index)
{
	return static_cast<SmudgeClass *>(DestroyedObjects.Items[index]);
}

void TestReadIni()
{
	SmudgeTypeClass & a = *new SmudgeTypeClass("W27B20_A"); // never deleted
	SmudgeTypeClass & b = *new SmudgeTypeClass("W27B20_B"); // never deleted
	bool const savedActive = Game::IsActive;
	Game::IsActive = false;
	int const destroyed = DestroyedObjects.Count;
	int const smudges = SmudgeClass::Array.Count;

	CCINIClass ini;
	ini.WriteString("Smudge", "0", "W27B20_A,3,5");
	ini.WriteString("Smudge", "1", "W27B20_NONE,1,1"); // no such type
	ini.WriteString("Smudge", "2", "W27B20_B");        // no x
	ini.WriteString("Smudge", "3", "W27B20_B,4,6,1");  // the flag set
	ini.WriteString("Smudge", "4", "w27b20_b,4,6,0");  // the flag clear; the name in any case
	ini.WriteString("Smudge", "5", "W27B20_B,7,8,0,9");
	if constexpr (Fixes::Enabled) {
		ini.WriteString("Smudge", "6", "W27B20_A,2"); // no y: a fault in the executable
	}
	ini.WriteString("Other", "0", "W27B20_A,1,1");
	SmudgeClass::PlacingOwnerIndex = 7;
	SmudgeClass::Read_INI(ini);
	Check("read: three made", DestroyedObjects.Count == destroyed + 3 && SmudgeClass::Array.Count == smudges + 3);
	if (DestroyedObjects.Count == destroyed + 3) {
		Check("read: in key order, by type", Queued(destroyed)->Type == &a && Queued(destroyed + 1)->Type == &b
			&& Queued(destroyed + 2)->Type == &b);
		Check("read: not put down here", !Queued(destroyed)->IsAlive && Queued(destroyed)->InLimbo);
	}
	// Owner -1 at a point off the zero coordinates (the index is set).
	Check("read: the owner index -1", SmudgeClass::PlacingOwnerIndex == -1);
	Sweep(destroyed);
	Check("read: swept", SmudgeClass::Array.Count == smudges);

	// No section: nothing.
	CCINIClass empty;
	SmudgeClass::PlacingOwnerIndex = 7;
	SmudgeClass::Read_INI(empty);
	Check("read: no section", DestroyedObjects.Count == destroyed && SmudgeClass::PlacingOwnerIndex == 7);
	SmudgeClass::PlacingOwnerIndex = -1;
	Game::IsActive = savedActive;
}

} // namespace

int main()
{
	// Type destructors and announcements reach the rules.
	RulesClass::Instance = new RulesClass; // never deleted
	TestScripts();
	TestSmudgeTypes();
	TestSmudges();
	TestReadIni();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
