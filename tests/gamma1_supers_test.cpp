// Library Gamma 1 (Ares 0.1), part j1: the superweapon keys Money.Amount=,
// SW.Animation=, SW.AnimationHeight=, SW.FireIntoShroud=, EVA.Detected=,
// EVA.Ready=, EVA.Activated=, Action=Custom with Cursor.* and NoCursor.*,
// and building animations for any superweapon.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha2cursor.h"
#include "library/gamma1.h"
#include "library/gamma1cursor.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// Frees the animations made since (as w11l_capture_test).
struct Cleanup
{
	int Anims = AnimClass::Array.Count;
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				delete anim;
			}
		}
	}
};

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

bool Same(DisplayClass::MouseCursor const * cursor, DisplayClass::MouseCursor const & want)
{
	return cursor != nullptr && cursor->Frame == want.Frame && cursor->Count == want.Count
		&& cursor->Interval == want.Interval && cursor->MiniFrame == want.MiniFrame
		&& cursor->MiniCount == want.MiniCount && cursor->HotX == want.HotX && cursor->HotY == want.HotY;
}

void TestKeys()
{
	SuperWeaponTypeClass & custom = Super("G1CUSTOMSW", 0);
	SuperWeaponTypeClass & plain = Super("G1PLAINSW", 1);
	SuperWeaponTypeClass & shy = Super("G1SHYSW", 2);
	CCINIClass ini;
	ini.WriteString("G1CUSTOMSW", "Action", "Custom");
	ini.WriteString("G1CUSTOMSW", "Cursor.Frame", "100");
	ini.WriteString("G1CUSTOMSW", "Cursor.Count", "4");
	ini.WriteString("G1CUSTOMSW", "Cursor.HotSpot", "Left,Bottom");
	ini.WriteString("G1CUSTOMSW", "NoCursor.Frame", "200");
	ini.WriteString("G1CUSTOMSW", "NoCursor.HotSpot", "right");
	ini.WriteString("G1CUSTOMSW", "EVA.Ready", "EVA_G1Ready");
	ini.WriteString("G1CUSTOMSW", "EVA.Detected", "EVA_G1Detected");
	ini.WriteString("G1PLAINSW", "Action", "Nuke");
	ini.WriteString("G1SHYSW", "SW.FireIntoShroud", "no");

	Library::Clear();
	custom.Action = 0;
	Library::Read_Super_Weapon_Type(&custom, &ini);
	Check("not chosen: no custom action", custom.Action == 0
		&& Library::Alpha2::Custom_Cursor(0x200 + 2 * custom.ArrayIndex) == -1
		&& Library::Alpha2::Eva_Ready(&custom, "EVA_Line") != nullptr
		&& std::strcmp(Library::Alpha2::Eva_Ready(&custom, "EVA_Line"), "EVA_Line") == 0);
	Library::Select(Library::Id::Gamma1);
	for (SuperWeaponTypeClass * type : {&custom, &plain, &shy}) {
		Library::Read_Super_Weapon_Type(type, &ini);
	}
	int const action = 0x200 + 2 * custom.ArrayIndex;
	Check("custom: its own action", custom.Action == action && Library::Alpha2::Custom_Cursor(action) == action
		&& Library::Alpha2::Custom_Cursor(action + 1) == action + 1);
	Check("custom: the cursor, the attack cursor's other fields and interval 5",
		Same(Library::Alpha2::Cursor_Data(action), DisplayClass::MouseCursor{100, 4, 5, 42, 10, 0, 0xD431}));
	Check("custom: the no-cursor, the cursor's where not given",
		Same(Library::Alpha2::Cursor_Data(action + 1), DisplayClass::MouseCursor{200, 4, 5, 42, 10, 0xD431, 0xD431}));
	Check("not custom: the game's cannot cursor", Same(Library::Gamma1::Cursor_Data(0x200 + 2 * shy.ArrayIndex + 1),
		DisplayClass::Cursors[0x3C]));
	Check("out of the range: none", Library::Gamma1::Cursor_Data(0x1FF) == nullptr
		&& Library::Gamma1::Cursor_Data(0x200 + 2 * SuperWeaponTypeClass::Array.Count) == nullptr
		&& Library::Alpha2::Cursor_Data(5) == nullptr);

	Check("aimed: the custom action where it fires", Library::Gamma1::Super_Action(&custom, CellStruct{5, 5}, action)
		== action);
	Check("aimed: the cannot action where the game says no",
		Library::Gamma1::Super_Action(&custom, CellStruct{5, 5}, 0x46) == action + 1);
	Check("aimed: not custom, the game's", Library::Gamma1::Super_Action(&plain, CellStruct{5, 5}, 0x46) == 0x46);
	bool const shrouded = MapClass::Instance.GetCellAt(CellStruct{6, 6})->IsShrouded();
	Check("aimed: SW.FireIntoShroud=no, cannot under shroud",
		Library::Gamma1::Super_Action(&shy, CellStruct{6, 6}, 0x21)
			== (shrouded ? 0x200 + 2 * shy.ArrayIndex + 1 : 0x21));

	Check("EVA.Ready", std::strcmp(Library::Alpha2::Eva_Ready(&custom, "EVA_Line"), "EVA_G1Ready") == 0
		&& std::strcmp(Library::Alpha2::Eva_Ready(&plain, "EVA_Line"), "EVA_Line") == 0);
	Check("EVA.Detected", std::strcmp(Library::Alpha2::Eva_Detected(&custom, "EVA_Line"), "EVA_G1Detected") == 0
		&& Library::Alpha2::Eva_Detected(&plain, nullptr) == nullptr);

	// A read again without the keys keeps them; Action= another kind ends
	// the custom one.
	CCINIClass again;
	again.WriteString("G1CUSTOMSW", "Name", "again");
	Library::Read_Super_Weapon_Type(&custom, &again);
	Check("read again: kept", custom.Action == action && Same(Library::Alpha2::Cursor_Data(action),
		DisplayClass::MouseCursor{100, 4, 5, 42, 10, 0, 0xD431}));
	again.WriteString("G1CUSTOMSW", "Action", "Nuke");
	custom.Action = 0x21;
	Library::Read_Super_Weapon_Type(&custom, &again);
	Check("read again: another action", custom.Action == 0x21
		&& Same(Library::Gamma1::Cursor_Data(action), DisplayClass::Cursors[0x12]));
	Library::Clear();
}

void TestAnims()
{
	SuperWeaponTypeClass & first = Super("G1ANIMSW", 7);
	Library::Clear();
	int const index = first.ArrayIndex;
	Check("not chosen: the kind (quirk)", Library::Gamma1::Super_Anim_Of(&first, 7)
		&& (index == 7 || !Library::Gamma1::Super_Anim_Of(&first, index)));
	Library::Select(Library::Id::Gamma1);
	Check("gamma1: the index alone", Library::Gamma1::Super_Anim_Of(&first, index)
		&& (index == 7 || !Library::Gamma1::Super_Anim_Of(&first, 7)) && !Library::Gamma1::Super_Anim_Of(&first, -1));
	Library::Clear();
}

void TestFire()
{
	Cleanup cleanup;
	SuperWeaponTypeClass & paid = Super("G1PAIDSW", 0);
	SuperWeaponTypeClass & costly = Super("G1COSTLYSW", 0);
	AnimTypeClass & anim = *new AnimTypeClass;
	std::strcpy(anim.ID, "G1SWANIM");
	anim.End = 10;
	anim.LoopEnd = 8;
	anim.Rate = 1;
	AnimTypeClass::Array.AddItem(&anim);
	CCINIClass ini;
	ini.WriteString("G1PAIDSW", "Money.Amount", "500");
	ini.WriteString("G1PAIDSW", "SW.Animation", "G1SWANIM");
	ini.WriteString("G1PAIDSW", "SW.AnimationHeight", "300");
	ini.WriteString("G1PAIDSW", "EVA.Activated", "EVA_G1Activated");
	ini.WriteString("G1COSTLYSW", "Money.Amount", "-200");
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Super_Weapon_Type(&paid, &ini);
	Library::Read_Super_Weapon_Type(&costly, &ini);
	HouseClass & house = *new HouseClass; // kept
	house.Balance = 1000;
	SuperClass super{};
	super.Type = &paid;
	super.Owner = &house;
	super.IsReady = false;
	int const anims = AnimClass::Array.Count;
	Library::Gamma1::Begin_Fire(&super);
	Library::Gamma1::End_Fire(&super, CellStruct{5, 5});
	Check("not ready: nothing", house.Balance == 1000 && AnimClass::Array.Count == anims);
	super.IsReady = true;
	int const mute = HouseClass::MuteSWLaunches;
	HouseClass::MuteSWLaunches = 1; // no line said
	Library::Gamma1::Begin_Fire(&super);
	Check("EVA.Activated in the launch's line", std::strcmp(Library::Gamma1::Announce_Line("EVA_Own"),
		"EVA_G1Activated") == 0);
	Library::Gamma1::End_Fire(&super, CellStruct{5, 5});
	Check("fired: the money", house.Balance == 1500);
	Check("fired: the animation at the cell, raised", AnimClass::Array.Count == anims + 1
		&& AnimClass::Array.Items[anims]->Type == &anim
		&& AnimClass::Array.Items[anims]->Location.X == 5 * 256 + 128
		&& AnimClass::Array.Items[anims]->Location.Z
			== MapClass::Instance.GetZPos(CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0}) + 300);
	Check("after: no line swapped", std::strcmp(Library::Gamma1::Announce_Line("EVA_Own"), "EVA_Own") == 0);
	super.Type = &costly;
	Library::Gamma1::Begin_Fire(&super);
	Library::Gamma1::End_Fire(&super, CellStruct{5, 5});
	Check("fired: a negative amount taken", house.Balance == 1300 && AnimClass::Array.Count == anims + 1);
	HouseClass::MuteSWLaunches = mute;
	Library::Clear();
	super.Type = &paid;
	Library::Gamma1::Begin_Fire(&super);
	Library::Gamma1::End_Fire(&super, CellStruct{5, 5});
	Check("not chosen: nothing", house.Balance == 1300);
	super.Type = nullptr;
	super.Owner = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestKeys();
	TestAnims();
	Game::IsActive = true; // animations are placed (ObjectClass::Unlimbo)
	TestFire();
	Game::IsActive = false;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
