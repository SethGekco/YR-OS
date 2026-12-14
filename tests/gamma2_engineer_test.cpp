// Library Gamma 2 (Ares 0.2): Multi Engineer (EngineerCaptureLevel=,
// EngineerDamage=, EngineerAlwaysCaptureTech=, EngineerDamageCursor.*)
// and uimd.ini's AllowMultiEngineer=.

#include "w10a_world.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2cursor.h"
#include "library/gamma2.h"
#include "library/gamma2cursor.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "session/sessionclass.h"

#include <cstdio>

using namespace W10a;

namespace {

void Write_Ui(char const * text)
{
	std::FILE * const file = std::fopen("UIMD.INI", "wb");
	std::fputs(text, file);
	std::fclose(file);
}

void TestRules()
{
	BuildingTypeClass & lab = *new BuildingTypeClass("G2ENGLAB"); // kept: types outlive the arrays
	lab.Strength = 1000;
	lab.Capturable = true;
	HouseClass & player = *new HouseClass; // kept
	player.Type = new HouseTypeClass("G2ENGHOME");
	player.ArrayIndex = 1;
	HouseClass & enemy = *new HouseClass;
	enemy.Type = new HouseTypeClass("G2ENGFOE");
	enemy.ArrayIndex = 2;
	HouseClass & neutral = *new HouseClass;
	neutral.Type = new HouseTypeClass("G2ENGTECH");
	neutral.Type->MultiplayPassive = true;
	neutral.ArrayIndex = 3;
	FakeBuilding building;
	building.Type = &lab;
	building.Owner = &enemy;
	building.InitialOwner = &enemy;
	building.Health = 800;
	building.IsAlive = true;
	float const oldLevel = RulesClass::Instance->EngineerCaptureLevel;
	RulesClass::Instance->EngineerCaptureLevel = 0.5f;
	CCINIClass rules;
	rules.WriteString("General", "EngineerDamage", "25%");
	rules.WriteString("General", "EngineerDamageCursor.Frame", "99");
	rules.WriteString("General", "EngineerDamageCursor.Count", "3");
	std::remove("UIMD.INI");
	int const oldMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Gamma2::Read_Engineer(&rules);
	Check("gamma1: no rules", !Library::Gamma2::Engineer_Rules() && !Library::Gamma2::Engineer_Damages(&building));
	Check("gamma1: no cursor", Library::Gamma2::Engineer_Cursor_Data(Library::Gamma2::EngineerDamageCursorId) == nullptr);

	Library::Select(Library::Id::Gamma2);
	Library::Gamma2::Read_Engineer(&rules);
	Check("no box: the rules hold", Library::Gamma2::Engineer_Rules() && !Library::Gamma2::Engineer_Box());
	Check("80% over a 50% level: damaged", Library::Gamma2::Engineer_Damages(&building));
	Check("25% of the strength", Library::Gamma2::Engineer_Damage(&building) == 250);
	building.Health = 500;
	Check("at the level: captured", !Library::Gamma2::Engineer_Damages(&building));
	building.Health = 800;
	building.InitialOwner = &neutral;
	Check("a tech building: always captured", !Library::Gamma2::Engineer_Damages(&building));
	rules.WriteString("General", "EngineerAlwaysCaptureTech", "no");
	Library::Gamma2::Read_Engineer(&rules);
	Check("EngineerAlwaysCaptureTech=no: damaged", Library::Gamma2::Engineer_Damages(&building));
	building.InitialOwner = &enemy;
	DisplayClass::MouseCursor const * const cursor
		= Library::Gamma2::Engineer_Cursor_Data(Library::Gamma2::EngineerDamageCursorId);
	Check("the damage cursor: its keys over the sabotage cursor's", cursor != nullptr && cursor->Frame == 99
		&& cursor->Count == 3 && cursor->Interval == DisplayClass::Cursors[30].Interval);
	Check("through the cursor chain", Library::Alpha2::Cursor_Data(Library::Gamma2::EngineerDamageCursorId) == cursor);

	// The cursor: a selected engineer at an enemy's capturable building.
	InfantryTypeClass & engineerType = *new InfantryTypeClass("G2ENGENGI");
	engineerType.Engineer = true;
	FakeInfantry engineer;
	engineer.Type = &engineerType;
	engineer.Owner = &player;
	HouseClass * const oldPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &player;
	Check("nobody selected: the game's cursor", !Library::Gamma2::Engineer_Damage_Cursor(&building));
	ObjectClass::CurrentObjects.AddItem(&engineer);
	Check("an engineer selected: the damage cursor", Library::Gamma2::Engineer_Damage_Cursor(&building));
	building.Owner = &player;
	Check("an own building: not", !Library::Gamma2::Engineer_Damage_Cursor(&building));
	building.Owner = &enemy;
	building.Health = 400;
	Check("low enough to capture: not", !Library::Gamma2::Engineer_Damage_Cursor(&building));
	building.Health = 800;
	ObjectClass::CurrentObjects.Clear();
	HouseClass::CurrentPlayer = oldPlayer;

	// The box: uimd.ini's AllowMultiEngineer=, a skirmish's choice.
	Write_Ui("[UISettings]\nAllowMultiEngineer=yes\n");
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("the box shown", Library::Gamma2::Engineer_Box());
	SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
	bool const oldBox = SessionClass::Instance.Config.MultiEngineer;
	SessionClass::Instance.Config.MultiEngineer = false;
	Check("unchecked: always captured", !Library::Gamma2::Engineer_Rules()
		&& !Library::Gamma2::Engineer_Damages(&building));
	SessionClass::Instance.Config.MultiEngineer = true;
	Check("checked: the rules", Library::Gamma2::Engineer_Rules());
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Config.MultiEngineer = false;
	Check("not a skirmish: the rules", Library::Gamma2::Engineer_Rules());
	Check("cleared: the defaults (no damage)", Library::Gamma2::Engineer_Damage(&building) == 0);
	std::remove("UIMD.INI");
	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("no uimd.ini: no box", !Library::Gamma2::Engineer_Box());
	Library::Clear();

	SessionClass::Instance.Config.MultiEngineer = oldBox;
	SessionClass::Instance.GameMode = oldMode;
	RulesClass::Instance->EngineerCaptureLevel = oldLevel;
}

} // namespace

int main()
{
	static World world;
	TestRules();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
