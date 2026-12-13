// Library Beta 1 (NPatch 1.00): its choosing (Alpha 8's changes with it,
// an Alpha series chosen too giving way), [UISettings] UseSpecialThirdUI
// in [General] LoadSpecialYuriUI's place, no screenshot names, and the
// EMPulse range limit for human players only.

#include "w10a_world.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha1.h"
#include "library/alpha5.h"
#include "library/alpha8.h"
#include "library/beta1.h"
#include "library/library.h"
#include "super/superweapontypeclass.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

using namespace W10a;

namespace {

void TestChoosing()
{
	Check("found by name (any case)", Library::Find("beta1") == Library::Id::Beta1
		&& std::strcmp(Library::Name(Library::Id::Beta1), "Beta1") == 0);
	Library::Clear();
	Check("none: series 0", Library::Beta_Series() == 0 && !Library::Beta1::In_Series());
	Library::Select(Library::Id::Beta1);
	Check("beta1: NPatch series 1, RockPatch series 8", Library::Beta_Series() == 1
		&& Library::Alpha_Series() == 8 && Library::Beta1::In_Series() && Library::Alpha8::In_Series());

	SuperWeaponTypeClass & emp = *new SuperWeaponTypeClass; // kept: types outlive the arrays
	std::strcpy(emp.ID, "B1EMP");
	CCINIClass ini;
	ini.WriteString("B1EMP", "Type", "EMPulse");
	Library::Read_Super_Weapon_Type(&emp, &ini);
	Check("beta1: Alpha 8's keys read", Library::Alpha8::Is_EMPulse_Clone(&emp));

	Library::Clear();
	Library::Select(Library::Id::Alpha5);
	Check("alpha5 alone: series 5", Library::Alpha_Series() == 5 && Library::Beta_Series() == 0);
	Library::Select(Library::Id::Beta1);
	Check("alpha5 and beta1: both chosen (two families)", Library::Active(Library::Id::Alpha5)
		&& Library::Active(Library::Id::Beta1));
	Check("alpha5 gives way: series 8", Library::Alpha_Series() == 8);
	Library::Read_Super_Weapon_Type(&emp, &ini);
	Check("alpha5 and beta1: Alpha 8's keys read", Library::Alpha8::Is_EMPulse_Clone(&emp));
	Library::Clear();
	Check("cleared: none", Library::Beta_Series() == 0 && Library::Alpha_Series() == 0);
}

void TestThirdUI()
{
	CCINIClass general;
	general.WriteString("General", "LoadSpecialYuriUI", "yes");
	CCINIClass settings;
	settings.WriteString("UISettings", "UseSpecialThirdUI", "yes");

	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_General(&settings);
	Check("alpha8: UseSpecialThirdUI not read", !Library::Alpha1::Special_Yuri_UI());
	Library::Read_General(&general);
	Check("alpha8: LoadSpecialYuriUI", Library::Alpha1::Special_Yuri_UI());

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_General(&general);
	Check("beta1: LoadSpecialYuriUI no longer", !Library::Alpha1::Special_Yuri_UI());
	Library::Read_General(&settings);
	Check("beta1: UseSpecialThirdUI", Library::Alpha1::Special_Yuri_UI()
		&& Library::Beta1::Use_Special_Third_UI());
	CCINIClass none;
	Library::Read_General(&none);
	Check("beta1: a read without it keeps it", Library::Alpha1::Special_Yuri_UI());
	CCINIClass off;
	off.WriteString("UISettings", "UseSpecialThirdUI", "no");
	Library::Read_General(&off);
	Check("beta1: no", !Library::Alpha1::Special_Yuri_UI());
	Library::Clear();
	Check("cleared: off", !Library::Beta1::Use_Special_Third_UI());
}

void TestScreenshot()
{
	CCINIClass ini;
	ini.WriteString("General", "ScreenshotFileName", "SHOT%03d.pcx");
	char name[0x80] = "";
	Library::Clear();
	Library::Select(Library::Id::Alpha8);
	Library::Read_General(&ini);
	Check("alpha8: its name", Library::Alpha5::Screenshot_Name(name, sizeof(name), 7)
		&& std::strcmp(name, "SHOT007.pcx") == 0);
	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_General(&ini);
	Check("beta1: \"not work\", gamemd's name", !Library::Alpha5::Screenshot_Name(name, sizeof(name), 7));
	Library::Clear();
}

void TestEMPulseRange()
{
	SuperWeaponTypeClass & emp = *new SuperWeaponTypeClass;
	std::strcpy(emp.ID, "B1EMPR");
	emp.ArrayIndex = 7; // the default constructor gives none
	CCINIClass ini;
	ini.WriteString("B1EMPR", "Type", "EMPulse");
	BuildingTypeClass & cannonType = *new BuildingTypeClass;
	cannonType.EMPulseCannon = true;
	cannonType.SuperWeapon = emp.ArrayIndex;
	BuildingTypeClass & otherType = *new BuildingTypeClass;
	otherType.EMPulseCannon = true;
	otherType.SuperWeapon = -1;
	otherType.SuperWeapon2 = -1;
	cannonType.SuperWeapon2 = -1;

	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->IsHumanPlayer = false;
	auto * const other = new FakeBuilding;
	other->Type = &otherType;
	other->InLimbo = false;
	auto * const cannon = new FakeBuilding;
	cannon->Type = &cannonType;
	cannon->InLimbo = false;
	house->Buildings.AddItem(other);
	house->Buildings.AddItem(cannon);
	CellStruct const cell{40, 40};

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Super_Weapon_Type(&emp, &ini);
	Check("beta1, the AI: its cannon whatever the distance",
		Library::Alpha8::EMPulse_Cannon(house.get(), &emp, cell) == cannon);
	cannon->InLimbo = true;
	Check("beta1, the AI: not one in limbo", Library::Alpha8::EMPulse_Cannon(house.get(), &emp, cell) == nullptr);
	Library::Clear();

	house->Buildings.Clear();
	Retire(*other);
	Retire(*cannon);
	delete other;
	delete cannon;
}

} // namespace

int main()
{
	static World world; // EMPulse_Cannon asks the map for the cell
	TestChoosing();
	TestThirdUI();
	TestScreenshot();
	TestEMPulseRange();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
