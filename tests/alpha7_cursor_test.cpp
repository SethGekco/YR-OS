// Library Alpha 7's cursors (RockPatch CE): [MouseCursors] in place of
// [MousePointers], all seven values read (Using_MouseCursors.htm), and a
// weapon's Cursor= for its techno's attack (Add_Custom_Cursor_for_Weapon.htm).
//
// Expected values from the help (the seven values in order, HotSpotX/Y 0,
// 12345 or 54321, "Currently only Primary weapon cursor is working", an
// original action's name showing "another image") and the modelled points
// in docs/LIBRARIES.md.
#include "w10a_world.h"
#include "fakes.h"

#include "abstract/abstractclass.h"
#include "display/displayclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha2cursor.h"
#include "library/alpha7.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

// A techno whose primary weapon is `Primary`.
class Armed : public FakeTechno
{
public:
	WeaponStruct Primary{};
	WeaponStruct Secondary{};

	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int index) override { return index == 0 ? &Primary : &Secondary; }
};

WeaponTypeClass * Weapon(char const * id)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	std::strcpy(weapon->ID, id);
	return weapon;
}

void TestMouseCursors()
{
	CCINIClass rules;
	rules.WriteString("MouseCursors", "A7AIM", "100,5,3,200,2,0,54321");
	rules.WriteString("MouseCursors", "A7ONE", "10");
	rules.WriteString("MousePointers", "A7OLD", "50");
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_General(&rules);
	Check("alpha7: [MouseCursors] entries are actions", Library::Alpha2::Custom_Action("A7AIM") == 73
		&& Library::Alpha2::Custom_Action("A7ONE") == 74);
	Check("alpha7: [MousePointers] not read", Library::Alpha2::Custom_Action("A7OLD") == -1);
	DisplayClass::MouseCursor const * const aim = Library::Alpha2::Cursor_Data(86);
	Check("all seven values", aim != nullptr && aim->Frame == 100 && aim->Count == 5 && aim->Interval == 3
		&& aim->MiniFrame == 200 && aim->MiniCount == 2 && aim->HotX == 0 && aim->HotY == 54321);
	DisplayClass::MouseCursor const * const one = Library::Alpha2::Cursor_Data(87);
	Check("the values not given as an older entry's", one != nullptr && one->Frame == 10 && one->Count == 1
		&& one->Interval == 0 && one->MiniFrame == -1 && one->MiniCount == -1 && one->HotX == 0x3039
		&& one->HotY == 0x3039);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_General(&rules);
	Check("alpha6: [MousePointers] only", Library::Alpha2::Custom_Action("A7OLD") == 73
		&& Library::Alpha2::Custom_Action("A7AIM") == -1);
	DisplayClass::MouseCursor const * const old = Library::Alpha2::Cursor_Data(86);
	Check("alpha6: the start frame only", old != nullptr && old->Frame == 50 && old->Count == 1);
	Library::Clear();
}

void TestWeaponCursor()
{
	WeaponTypeClass * const gun = Weapon("A7GUN");
	WeaponTypeClass * const named = Weapon("A7NAMED");
	WeaponTypeClass * const unknown = Weapon("A7UNKNOWN");
	WeaponTypeClass * const plain = Weapon("A7PLAIN");
	CCINIClass rules;
	rules.WriteString("MouseCursors", "A7AIM", "100,5,3,200,2,0,54321");
	rules.WriteString("A7GUN", "Cursor", "A7AIM");
	rules.WriteString("A7NAMED", "Cursor", "Attack");
	rules.WriteString("A7UNKNOWN", "Cursor", "A7NOSUCH");
	Library::Clear();
	Library::Select(Library::Id::Alpha7);
	Library::Read_General(&rules);
	for (WeaponTypeClass * weapon : {gun, named, unknown, plain}) {
		Library::Read_Weapon_Type(weapon, &rules);
	}
	Armed armed;
	armed.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	armed.Primary.WeaponType = gun;
	ObjectClass::CurrentObjects.Clear();
	Check("nothing selected: gamemd's", Library::Alpha7::Weapon_Cursor(5) == -1);
	ObjectClass::CurrentObjects.AddItem(&armed);
	Check("the attack: the weapon's cursor", Library::Alpha7::Weapon_Cursor(5) == 86
		&& Library::Alpha7::Weapon_Cursor(6) == 86);
	Check("other actions: gamemd's", Library::Alpha7::Weapon_Cursor(1) == -1
		&& Library::Alpha7::Weapon_Cursor(0x14) == -1);
	armed.Primary.WeaponType = named;
	Check("an original action's name: its number read as a cursor's", Library::Alpha7::Weapon_Cursor(5) == 5);
	armed.Primary.WeaponType = unknown;
	Check("a name not listed: gamemd's", Library::Alpha7::Weapon_Cursor(5) == -1);
	armed.Primary.WeaponType = plain;
	armed.Secondary.WeaponType = gun;
	Check("the secondary weapon's: not used", Library::Alpha7::Weapon_Cursor(5) == -1);
	Armed second;
	second.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	second.Primary.WeaponType = gun;
	ObjectClass::CurrentObjects.AddItem(&second);
	Check("of the selected, the first with one", Library::Alpha7::Weapon_Cursor(5) == 86);
	Library::Clear();
	Library::Select(Library::Id::Alpha6);
	Library::Read_General(&rules);
	Library::Read_Weapon_Type(gun, &rules);
	Check("alpha6: no weapon cursors", Library::Alpha7::Weapon_Cursor(5) == -1);
	ObjectClass::CurrentObjects.Clear();
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestMouseCursors();
	TestWeaponCursor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
