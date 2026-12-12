#include "library/alpha1.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "runtime/vectorclass.h"

#include <cstdlib>

// Not game functions: library Alpha 1 (alpha1.h).

namespace Library {
namespace Alpha1 {

GeneralSettings General;

namespace {

// A numbered list of animation types: the numbers as written (any order,
// any size), the types beside them.
struct NumberedAnims
{
	DynamicVectorClass<int> Numbers;
	DynamicVectorClass<AnimTypeClass *> Types;

	void Clear()
	{
		Numbers.Clear();
		Types.Clear();
	}

	// The type numbered `number`, or null.
	AnimTypeClass * Find(int number) const
	{
		for (int index = 0; index < Numbers.Count; ++index) {
			if (Numbers.Items[index] == number) {
				return Types.Items[index];
			}
		}
		return nullptr;
	}

	// Every `n=<animation>` of `section`; a section that is absent leaves
	// the list. A name no animation type has (or `<none>`) adds nothing.
	void Read(CCINIClass * ini, char const * section)
	{
		if (ini->GetSection(section) == nullptr) {
			return;
		}
		Clear();
		int const count = ini->GetKeyCount(section);
		for (int index = 0; index < count; ++index) {
			char const * const key = ini->GetKeyName(section, index);
			if (key == nullptr) {
				continue;
			}
			char name[64];
			ini->ReadString(section, key, "", name, sizeof(name));
			int const type = AnimTypeClass::FindIndexUnlessNone(name);
			if (type < 0) {
				continue;
			}
			Numbers.AddItem(std::atoi(key));
			Types.AddItem(AnimTypeClass::Array.Items[type]);
		}
	}
};

NumberedAnims NewInfDeaths;
NumberedAnims NewInfMutations;

} // namespace

void Read_General(CCINIClass * ini)
{
	// The help's value is `yes`; read as the game reads its own booleans.
	General.LoadSpecialYuriUI = ini->ReadBool("General", "LoadSpecialYuriUI", General.LoadSpecialYuriUI);
	NewInfDeaths.Read(ini, "NewInfDeaths");
	NewInfMutations.Read(ini, "NewInfMutations");
}

AnimTypeClass * New_Infantry_Death(int infDeath)
{
	if (!Active(Id::Alpha1) || infDeath < 100) {
		return nullptr;
	}
	return NewInfDeaths.Find(infDeath - 100);
}

AnimTypeClass * New_Infantry_Mutation(int infDeath)
{
	if (!Active(Id::Alpha1) || infDeath < 11 || infDeath > 99) {
		return nullptr;
	}
	return NewInfMutations.Find(infDeath - 10);
}

bool Special_Yuri_UI()
{
	return Active(Id::Alpha1) && General.LoadSpecialYuriUI;
}

void Reset()
{
	General = GeneralSettings();
	NewInfDeaths.Clear();
	NewInfMutations.Clear();
}

} // namespace Alpha1
} // namespace Library
