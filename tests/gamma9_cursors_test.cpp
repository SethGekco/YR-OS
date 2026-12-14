// Library Gamma 9 (Ares 0.D): named mouse cursors ([MouseCursors],
// gamemd's by name, Ares' own), the types' Cursor.Move= ... Cursor.Spy=,
// weapons' Cursor.Attack= and Cursor.AttackOutOfRange=, and the super
// weapons' Cursor= and NoCursor= names. The hooks (Alpha 2's Cursor_Data
// chain, DisplayClass::ConvertAction, Gamma 1's Cursor_Mini_Frame_Off)
// are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "abstract/abstractclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/gamma6.h"
#include "library/gamma9.h"
#include "library/gamma9cursor.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

// A techno of type `Kind` with one weapon, `Primary`, in range or not.
class Armed : public FakeTechno
{
public:
	TechnoTypeClass * Kind = nullptr;
	WeaponStruct Primary{};
	bool Close = false;

	TechnoTypeClass * GetTechnoType() const override { return Kind; }
	WeaponStruct * GetWeapon(int) override { return &Primary; }
	int SelectWeapon(AbstractClass *) const override { return 0; }
	bool IsCloseEnoughToAttack(AbstractClass *) const override { return Close; }
};

bool Same(DisplayClass::MouseCursor const * data, DisplayClass::MouseCursor const & want)
{
	return data != nullptr && data->Frame == want.Frame && data->Count == want.Count && data->Interval == want.Interval
		&& data->MiniFrame == want.MiniFrame && data->MiniCount == want.MiniCount && data->HotX == want.HotX
		&& data->HotY == want.HotY;
}

void TestNames()
{
	CCINIClass rules;
	rules.WriteString("MouseCursors", "Medic", "355,1,0,-1,-1,Center,Middle");
	rules.WriteString("MouseCursors", "Move", "1,2");
	rules.WriteString("MouseCursors", "Default", "5");
	rules.WriteString("MouseCursors", "Tote", "7,3");

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_General(&rules);
	Check("gamma8: no names", Library::Gamma9::Cursor_Of("Move") == -1);
	Check("gamma8: gamemd's data", Library::Gamma9::Cursor_Data(18) == nullptr);

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: gamemd's by name, any case", Library::Gamma9::Cursor_Of("move") == 18
		&& Library::Gamma9::Cursor_Of("Disallowed") == 60 && Library::Gamma9::Cursor_Of("SpyPlane") == 85);
	Check("gamma9: Ares' own", Library::Gamma9::Cursor_Of("Tote") == Library::Gamma9::FirstNamedCursor
		&& Library::Gamma9::Cursor_Of("Sabotage") == Library::Gamma9::FirstNamedCursor + 6);
	Check("gamma9: an unknown name", Library::Gamma9::Cursor_Of("G9KNOSUCH") == -1);
	Check("gamma9: not redefined, gamemd's", Library::Gamma9::Cursor_Data(18) == nullptr);
	Check("gamma9: EngineerDamage's default, Detonate",
		Same(Library::Gamma9::Cursor_Data(Library::Gamma2::EngineerDamageCursorId), {299, 10, 4, -1, -1, 0x3039, 0x3039}));
	Check("gamma9: TogglePower, gamemd's",
		Library::Gamma9::Cursor_Data(Library::Gamma6::TogglePowerCursorId) == &DisplayClass::Cursors[55]);
	Check("gamma9: NoTogglePower, Disallowed's frame",
		Same(Library::Gamma9::Cursor_Data(Library::Gamma6::TogglePowerNoCursorId), {384, 1, 0, -1, -1, 0x3039, 0x3039}));

	Library::Read_General(&rules);
	int const medic = Library::Gamma9::Cursor_Of("MEDIC");
	Check("gamma9: a new name after Ares' own", medic == Library::Gamma9::FirstNamedCursor + 7);
	Check("gamma9: its data", Same(Library::Gamma9::Cursor_Data(medic), {355, 1, 0, -1, -1, 0x3039, 0x3039}));
	Check("gamma9: gamemd's Move redefined, the rest defaulted",
		Same(Library::Gamma9::Cursor_Data(18), {1, 2, 0, -1, -1, 0, 0}));
	Check("gamma9: Default not changed", Library::Gamma9::Cursor_Data(0) == nullptr);
	Check("gamma9: Ares' own redefined", Same(Library::Gamma9::Cursor_Data(Library::Gamma9::FirstNamedCursor),
		{7, 3, 0, -1, -1, 0, 0}));
	Library::Clear();
	Check("cleared", Library::Gamma9::Cursor_Data(18) == nullptr && Library::Gamma9::Cursor_Of("Medic") == -1);
}

void TestActions()
{
	UnitTypeClass & tank = *new UnitTypeClass("G9KTANK"); // kept
	UnitTypeClass & plain = *new UnitTypeClass("G9KPLAIN"); // kept
	WeaponTypeClass & gun = *new WeaponTypeClass; // kept
	std::strcpy(gun.ID, "G9KGUN");
	CCINIClass rules;
	rules.WriteString("MouseCursors", "Medic", "355,1,0,-1,-1,Center,Middle");
	rules.WriteString("G9KTANK", "Cursor.Move", "Medic");
	rules.WriteString("G9KTANK", "Cursor.Deploy", "Nuke");
	rules.WriteString("G9KTANK", "Cursor.Enter", "Medic");
	rules.WriteString("G9KTANK", "Cursor.NoMove", "G9KNOSUCH");
	rules.WriteString("G9KGUN", "Cursor.AttackOutOfRange", "Medic");
	rules.WriteString("G9KGUN", "Cursor.Attack", "Attack");

	Armed mover;
	mover.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	mover.Kind = &tank;
	mover.Primary.WeaponType = &gun;
	Armed other;
	other.AbstractFlags |= static_cast<unsigned char>(AbstractFlag::Techno);
	other.Kind = &tank;
	ObjectClass::CurrentObjects.Clear();
	ObjectClass::CurrentObjects.AddItem(&mover);

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_General(&rules);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Read_Weapon_Type(&gun, &rules);
	Check("gamma8: gamemd's move", Library::Gamma9::Action_Cursor(1, nullptr, nullptr, false) == -1);

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_General(&rules);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Read_Techno_Type(&plain, &rules);
	Library::Read_Weapon_Type(&gun, &rules);
	int const medic = Library::Gamma9::Cursor_Of("Medic");
	Check("gamma9: the selected type's move", Library::Gamma9::Action_Cursor(1, nullptr, nullptr, false) == medic);
	Check("gamma9: under shroud, gamemd's", Library::Gamma9::Action_Cursor(1, nullptr, nullptr, true) == -1);
	Check("gamma9: deploy by gamemd's name", Library::Gamma9::Action_Cursor(4, nullptr, nullptr, false) == 53
		&& Library::Gamma9::Action_Cursor(0x34, nullptr, nullptr, false) == 53);
	Check("gamma9: an unknown name, gamemd's", Library::Gamma9::Action_Cursor(2, nullptr, nullptr, false) == -1);
	Check("gamma9: not given, gamemd's", Library::Gamma9::Action_Cursor(0x1E, nullptr, nullptr, false) == -1);
	Check("gamma9: enter, the type under the mouse", Library::Gamma9::Action_Cursor(3, &other, &other, false) == medic);
	other.Kind = &plain;
	Check("gamma9: enter, its type gives none", Library::Gamma9::Action_Cursor(3, &other, &other, false) == -1);
	mover.Close = true;
	Check("gamma9: in range, the weapon's attack", Library::Gamma9::Action_Cursor(5, &other, &other, false) == 20);
	mover.Close = false;
	Check("gamma9: out of range, its own", Library::Gamma9::Action_Cursor(5, &other, &other, false) == medic
		&& Library::Gamma9::Action_Cursor(6, &other, &other, false) == medic);
	Check("gamma9: a heal, InfantryHeal", Library::Gamma9::Action_Cursor(27, &other, &other, false)
		== Library::Gamma9::Cursor_Of("InfantryHeal"));
	Check("gamma9: the tote", Library::Gamma9::Action_Cursor(0x11, &other, &other, false)
		== Library::Gamma9::Cursor_Of("Tote"));
	Check("gamma9: other actions, gamemd's", Library::Gamma9::Action_Cursor(0x14, &other, &other, false) == -1);
	ObjectClass::CurrentObjects.Clear();
	Check("gamma9: nothing selected, gamemd's", Library::Gamma9::Action_Cursor(1, nullptr, nullptr, false) == -1);
	Library::Clear();
}

void TestSupers()
{
	SuperWeaponTypeClass & named = *new SuperWeaponTypeClass("G9KSW"); // kept
	SuperWeaponTypeClass * items[1] = {&named};
	LentArray<SuperWeaponTypeClass *> lent(SuperWeaponTypeClass::Array, items, 1);
	named.ArrayIndex = 0;
	CCINIClass rules;
	rules.WriteString("MouseCursors", "Medic", "355,1,0,-1,-1,Center,Middle");
	rules.WriteString("G9KSW", "Cursor", "Medic");
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Library::Read_General(&rules);
	Library::Read_Super_Weapon_Type(&named, &rules);
	Check("gamma9: the weapon's named cursor", Same(Library::Gamma9::Cursor_Data(0x200), {355, 1, 0, -1, -1, 0x3039, 0x3039}));
	Check("gamma9: NoCursor not given, Disallowed", Library::Gamma9::Cursor_Data(0x201) == &DisplayClass::Cursors[60]);
	Check("gamma9: no minimap form", Library::Gamma9::Super_Mini_Off(&named, false));
	rules.WriteString("G9KSW", "Cursor", "G9KNOSUCH");
	Library::Read_Super_Weapon_Type(&named, &rules);
	Check("gamma9: a name not defined, Gamma 1's default", Same(Library::Gamma9::Cursor_Data(0x200),
		{31, 10, 5, 42, 10, 0x3039, 0x3039}));
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Check("gamma8: the earlier answer", !Library::Gamma9::Super_Mini_Off(&named, false));
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestNames();
	TestActions();
	TestSupers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
