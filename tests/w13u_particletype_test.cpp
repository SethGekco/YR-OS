// ParticleSystemTypeClass::FindOrAllocate (wave 13b, upper range) on the
// wave 10a world. Expected values by hand from the disassembly of 0x644890:
// null for "<none>" and "none" (either case); a type of Array whose ID
// matches case-insensitively; otherwise a new type from the INI
// constructor. ParticleSystemTypeClass is still abstract (LoadFromINI,
// slot 25, is pure), so the made path answers GameNew's null here (the
// out-of-memory answer); the types that are found are made by a test
// subclass through the same INI constructor, which lists them in Array.
// VERIFIES 0x644890
#include "w10a_world.h"

#include "particle/particlesystemtypeclass.h"
#include "runtime/gamenew.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

struct TestSystemType : ParticleSystemTypeClass
{
	using ParticleSystemTypeClass::ParticleSystemTypeClass;
	bool LoadFromINI(INIClass *) override { return false; }
};

} // namespace

int main()
{
	static World world;
	Check("<none>: null", ParticleSystemTypeClass::FindOrAllocate("<none>") == nullptr);
	Check("NONE: null", ParticleSystemTypeClass::FindOrAllocate("NONE") == nullptr);
	Check("<None>: null", ParticleSystemTypeClass::FindOrAllocate("<None>") == nullptr);
	int const before = ParticleSystemTypeClass::Array.Count;
	{
		TestSystemType * const smoke = new TestSystemType("W13USmoke");
		TestSystemType * const gas = new TestSystemType("W13UGas");
		Check("listed by the INI constructor", ParticleSystemTypeClass::Array.Count == before + 2);
		Check("found: exact", ParticleSystemTypeClass::FindOrAllocate("W13USmoke") == smoke);
		Check("found: another case", ParticleSystemTypeClass::FindOrAllocate("w13usmoke") == smoke);
		Check("found: the second", ParticleSystemTypeClass::FindOrAllocate("W13UGAS") == gas);
		Check("found: nothing made", ParticleSystemTypeClass::Array.Count == before + 2);
		// A name not in Array: the INI constructor, which makes nothing
		// while the class is abstract.
		ParticleSystemTypeClass * const made = ParticleSystemTypeClass::FindOrAllocate("nonesuch");
		if (GameNewWorks<ParticleSystemTypeClass>) {
			Check("made: a new type", made != nullptr && std::strcmp(made->ID, "nonesuch") == 0
				&& ParticleSystemTypeClass::Array.Count == before + 3);
			delete made;
		} else {
			Check("made: null while abstract", made == nullptr && ParticleSystemTypeClass::Array.Count == before + 2);
		}
		delete gas;
		delete smoke;
	}
	Check("deleted: left Array", ParticleSystemTypeClass::Array.Count == before);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
