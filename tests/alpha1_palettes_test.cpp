// Library Alpha 1's extra palettes (RockPatch 1.03, "Have infinite extra
// palettes for buildings, infantry and animations"): the executable's
// limit of one techno palette scheme (TechnoTypeClass::Load ends the game
// at a second) is not kept in any series, nor with Beta 1.

#include "library/alpha1.h"
#include "library/library.h"

#include <cstdio>
#include <string>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what.c_str());
		++failures;
	}
}

} // namespace

int main()
{
	Library::Clear();
	Check("none: the executable's limit", !Library::Alpha1::Unlimited_Palettes());
	for (Library::Id const id : {Library::Id::Alpha1, Library::Id::Alpha4, Library::Id::Alpha8, Library::Id::Beta1}) {
		Library::Clear();
		Library::Select(id);
		Check(std::string(Library::Name(id)) + ": no limit", Library::Alpha1::Unlimited_Palettes());
	}
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
