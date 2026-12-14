// Library Gamma 7 (Ares 0.9, 0.B): cash production on upgrades, a
// negative startup, the full delay always restarted, no startup for a
// neutral capturer, ProduceCashDisplay= texts. The hooks
// (BuildingClass::Update, BuildingClass's capture, the map's overlay
// draw) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"

#include <cstdio>

using namespace W10a;

int main()
{
	static World world;
	world.Reset();
	static HouseTypeClass playerType;
	static HouseTypeClass neutralType;
	neutralType.MultiplayPassive = true;
	HouseClass & player = *new HouseClass;  // kept
	HouseClass & neutral = *new HouseClass; // kept
	player.Type = &playerType;
	player.ArrayIndex = 0;
	neutral.Type = &neutralType;
	neutral.ArrayIndex = 1;
	BuildingTypeClass & derrick = *new BuildingTypeClass("G7CSDERRICK"); // kept
	BuildingTypeClass & pump = *new BuildingTypeClass("G7CSPUMP");       // kept
	derrick.ProduceCashDelay = 10;
	derrick.ProduceCashAmount = 50;
	derrick.ProduceCashStartup = -300;
	pump.ProduceCashDelay = 4;
	pump.ProduceCashAmount = 7;
	pump.ProduceCashStartup = 100;
	CCINIClass rules;
	rules.WriteString("G7CSDERRICK", "ProduceCashDisplay", "yes");
	FakeBuilding well;
	well.Type = &derrick;
	well.Owner = &player;
	well.UniqueID = 900;
	well.HasPower = true;
	well.Health = 100;
	well.Upgrades[0] = &pump;

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Library::Read_Techno_Type(&derrick, &rules);
	well.CashProductionTimer.StartTime = Unsorted::CurrentFrame = 100;
	well.CashProductionTimer.TimeLeft = 1;
	Check("gamma6: gamemd's timer at 1", Library::Gamma7::Cash_Update(&well));
	Check("gamma6: gamemd's capture", !Library::Gamma7::Cash_Captured(&well, &player));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Techno_Type(&derrick, &rules);
	player.Balance = 1000;
	Unsorted::CurrentFrame = 1000;
	Check("gamma7: gamemd's block not run", !Library::Gamma7::Cash_Update(&well));
	CheckIs("gamma7: timers started, nothing paid", player.Balance, 1000);
	Unsorted::CurrentFrame = 1003;
	Library::Gamma7::Cash_Update(&well);
	CheckIs("gamma7: not one frame early", player.Balance, 1000);
	Unsorted::CurrentFrame = 1004;
	Library::Gamma7::Cash_Update(&well);
	CheckIs("gamma7: the upgrade on its own timer", player.Balance, 1007);
	CheckIs("gamma7: a text", Library::Gamma7::Cash_Texts(), 1);
	Unsorted::CurrentFrame = 1010;
	Library::Gamma7::Cash_Update(&well);
	CheckIs("gamma7: the derrick's full delay, the upgrade's again", player.Balance, 1064);
	Unsorted::CurrentFrame = 1030;
	Library::Gamma7::Cash_Update(&well);
	CheckIs("gamma7: late, paid once each and restarted", player.Balance, 1121);

	well.Owner = &neutral;
	player.Balance = 120;
	Library::Gamma7::Cash_Captured(&well, &player);
	CheckIs("gamma7: a negative startup takes what there is, the upgrade's paid", player.Balance, 100);
	neutral.Balance = 0;
	Library::Gamma7::Cash_Captured(&well, &neutral);
	CheckIs("gamma7: none for a neutral capturer", neutral.Balance, 0);

	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
