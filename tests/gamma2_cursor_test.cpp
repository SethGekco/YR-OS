// Library Gamma 2 (Ares 0.2): Cursor.* and NoCursor.* on any superweapon,
// not only Action=Custom's.

#include "w12n_common.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma1cursor.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

void TestCursor()
{
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("G2CURNUKE"); // kept, as the other tests' types
	SuperWeaponTypeClass & plain = *new SuperWeaponTypeClass("G2CURPLAIN");
	nuke.Type = 0;
	plain.Type = 0;
	CCINIClass ini;
	ini.WriteString("G2CURNUKE", "Cursor.Frame", "120");
	ini.WriteString("G2CURNUKE", "NoCursor.Count", "3");
	int const original = 7;
	auto const read = [&]() {
		nuke.Action = original;
		plain.Action = original;
		for (SuperWeaponTypeClass * type : {&nuke, &plain}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	using namespace Library::Gamma1;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: only Action=Custom", nuke.Action == original && plain.Action == original);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Check("gamma2: a weapon with Cursor.* has its own action", nuke.Action != original
		&& Custom_Cursor(nuke.Action) == nuke.Action && plain.Action == original);
	DisplayClass::MouseCursor const * const can = Cursor_Data(nuke.Action);
	DisplayClass::MouseCursor const * const cannot = Cursor_Data(nuke.Action + 1);
	Check("its cursors: Cursor.Frame=, NoCursor.Count= over Cursor.*", can != nullptr && can->Frame == 120
		&& cannot != nullptr && cannot->Frame == 120 && cannot->Count == 3);
	Library::Clear();
	nuke.Action = original;
	plain.Action = original;
}

} // namespace

int main()
{
	static World world;
	TestCursor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
