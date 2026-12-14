// Not game functions: library Gamma 2 (Ares 0.2), Multi Engineer: the
// rules' [General] EngineerCaptureLevel= (gamemd's own key),
// EngineerDamage=, EngineerAlwaysCaptureTech=, EngineerDamageCursor.* and
// uimd.ini's [UISettings] AllowMultiEngineer= (docs/LIBRARIES.md,
// "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"
#include "library/gamma2cursor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1cursor.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

namespace Library {
namespace Gamma2 {

namespace {

double Damage = 0.0;       // EngineerDamage= (a fraction of Strength)
bool AlwaysTech = true;    // EngineerAlwaysCaptureTech=
// EngineerDamageCursor.*: "a previously unused detonator cursor" (its
// frames not given), modelled as the sabotage cursor's (30).
DisplayClass::MouseCursor DamageCursor{};
bool CursorRead = false;   // DamageCursor holds the rules' keys
int BoxState = -1;         // uimd.ini's AllowMultiEngineer=: -1 not read yet

DisplayClass::MouseCursor const & Sabotage_Cursor()
{
	return DisplayClass::Cursors[30];
}

// A building first owned by a MultiplayPassive country (a tech building).
bool Tech_Building(BuildingClass const * building)
{
	return building->InitialOwner != nullptr && building->InitialOwner->Type != nullptr
		&& building->InitialOwner->Type->MultiplayPassive;
}

} // namespace

void Read_Engineer(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Damage = ini->ReadDouble("General", "EngineerDamage", Damage);
	AlwaysTech = ini->ReadBool("General", "EngineerAlwaysCaptureTech", AlwaysTech);
	if (!CursorRead) {
		DamageCursor = Sabotage_Cursor();
		CursorRead = true;
	}
	Gamma1::Read_Cursor_Keys(ini, "General", "EngineerDamageCursor.", DamageCursor);
}

bool Engineer_Box()
{
	if (!In_Series()) {
		return false;
	}
	if (BoxState == -1) {
		// Read once, at the first ask (the skirmish menu's template); the
		// game reads UIMD.INI only as a game starts (SideMixFiles).
		CCINIClass ui;
		CCFileClass file("UIMD.INI");
		if (file.Exists(false)) {
			ui.ReadCCFile(&file, false, false);
		}
		BoxState = ui.ReadBool("UISettings", "AllowMultiEngineer", false) ? 1 : 0;
	}
	return BoxState == 1;
}

bool Engineer_Rules()
{
	if (!In_Series()) {
		return false;
	}
	// The box (a skirmish's): unchecked, any building is captured; checked
	// or not shown, the rules hold.
	if (Engineer_Box() && SessionClass::Instance.GameMode == static_cast<int>(GameMode::Skirmish)) {
		return SessionClass::Instance.Config.MultiEngineer;
	}
	return true;
}

bool Engineer_Damages(BuildingClass const * building)
{
	if (building == nullptr || !Engineer_Rules()) {
		return false;
	}
	if (AlwaysTech && Tech_Building(building)) {
		return false;
	}
	// The level is a float, widened (as the mouse's own test).
	return building->GetHealthPercentage() > static_cast<double>(RulesClass::Instance->EngineerCaptureLevel);
}

int Engineer_Damage(BuildingClass const * building)
{
	if (building == nullptr) {
		return 0;
	}
	return static_cast<int>(building->Type->Strength * Damage);
}

bool Engineer_Enter(InfantryClass * engineer, BuildingClass * building)
{
	if (!Engineer_Damages(building)) {
		return false;
	}
	int damage = Engineer_Damage(building);
	if (damage > 0) {
		building->ReceiveDamage(&damage, 0, RulesClass::Instance->C4Warhead, engineer, true, false, nullptr);
	}
	return true;
}

bool Engineer_Damage_Cursor(ObjectClass const * object)
{
	if (!In_Series() || object == nullptr || object->WhatAmI() != AbstractType::Building) {
		return false;
	}
	BuildingClass const * const building = static_cast<BuildingClass const *>(object);
	if (!building->Type->Capturable || HouseClass::CurrentPlayer == nullptr
		|| HouseClass::CurrentPlayer->IsAlliedWith(building) || !Engineer_Damages(building)) {
		return false;
	}
	DynamicVectorClass<ObjectClass *> const & selected = ObjectClass::CurrentObjects;
	for (int i = 0; i < selected.Count; ++i) {
		ObjectClass const * const chosen = selected.Items[i];
		if (chosen != nullptr && chosen->WhatAmI() == AbstractType::Infantry
			&& static_cast<InfantryClass const *>(chosen)->Type->Engineer) {
			return true;
		}
	}
	return false;
}

DisplayClass::MouseCursor const * Engineer_Cursor_Data(int cursor)
{
	if (!In_Series() || cursor != EngineerDamageCursorId) {
		return nullptr;
	}
	if (!CursorRead) {
		DamageCursor = Sabotage_Cursor();
		CursorRead = true;
	}
	return &DamageCursor;
}

void Reset_Engineer()
{
	Damage = 0.0;
	AlwaysTech = true;
	DamageCursor = DisplayClass::MouseCursor{};
	CursorRead = false;
	BoxState = -1;
}

} // namespace Gamma2
} // namespace Library
