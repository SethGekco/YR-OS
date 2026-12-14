// Library Gamma 2 (Ares 0.2): the superweapons' charge/drain, cost, EVA
// and cameo text keys (SW.ChargeToDrainRatio=, SW.Unstoppable=,
// Money.Amount='s abort and tip, Money.DrainAmount=, Money.DrainDelay=,
// EVA.Impatient=, EVA.InsufficientFunds=, Text.*=).

#include "w12n_common.h"
#include "fakes.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "sidebar/sidebarclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestCost()
{
	SuperWeaponTypeClass & wall = Super("G2CWALL", -1);
	SuperWeaponTypeClass & dear = Super("G2CDEAR", 0);
	SuperWeaponTypeClass & free = Super("G2CFREE", 0);
	SuperWeaponTypeClass & zero = Super("G2CZERO", 0);
	wall.UseChargeDrain = true;
	CCINIClass ini;
	ini.WriteString("G2CWALL", "SW.ChargeToDrainRatio", "2.5");
	ini.WriteString("G2CWALL", "SW.Unstoppable", "yes");
	ini.WriteString("G2CWALL", "Money.DrainAmount", "-10");
	ini.WriteString("G2CWALL", "Money.DrainDelay", "5");
	ini.WriteString("G2CWALL", "Text.Active", "TXT:G2ON");
	ini.WriteString("G2CWALL", "Text.Charging", "TXT:G2PART");
	ini.WriteString("G2CDEAR", "Money.Amount", "-500");
	ini.WriteString("G2CDEAR", "Text.Ready", "TXT:G2READY");
	ini.WriteString("G2CDEAR", "EVA.Impatient", "none");
	ini.WriteString("G2CFREE", "Money.Amount", "300");
	ini.WriteString("G2CZERO", "SW.ChargeToDrainRatio", "0");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&wall, &dear, &free, &zero}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G2CHOME");
	house.ArrayIndex = 3;
	HouseClass & other = *new HouseClass;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &other; // the house's lines are not the player's
	SuperClass super{};
	super.Owner = &house;
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	super.Type = &dear;
	house.Balance = 100;
	Check("gamma1: [General]'s ratio, no abort, no tip", Drain_Ratio(&wall, 1.5) == 1.5 && !Unstoppable(&wall)
		&& !Cannot_Afford(&super) && Super_Tip(&dear) == nullptr);

	Library::Select(Library::Id::Gamma2);
	read();
	Check("SW.ChargeToDrainRatio=; 0 is not taken", Drain_Ratio(&wall, 1.5) == 2.5 && Drain_Ratio(&zero, 1.5) == 1.5
		&& Drain_Ratio(&dear, 1.5) == 1.5);
	Check("SW.Unstoppable=", Unstoppable(&wall) && !Unstoppable(&dear));
	house.Balance = 499;
	Check("Money.Amount=-500 with 499: no launch", Cannot_Afford(&super));
	house.Balance = 500;
	Check("with 500: launched", !Cannot_Afford(&super));
	super.Type = &free;
	house.Balance = 0;
	Check("money given: always", !Cannot_Afford(&super));
	Check("the cost in the tip", Super_Tip(&dear) == SidebarClass::TooltipBuffer && Super_Tip(&free) == nullptr
		&& Super_Tip(&zero) == nullptr);
	super.Type = &dear;
	Impatient(&super); // "none": nothing said

	// Money.DrainAmount= every Money.DrainDelay= frames while on.
	super.Type = &wall;
	house.Balance = 100;
	super.ChargeDrainState = 2;
	Unsorted::CurrentFrame = 100;
	Drain_Money(&house, &super);
	Unsorted::CurrentFrame = 104;
	Drain_Money(&house, &super);
	Check("not before the delay", house.Balance == 100);
	Unsorted::CurrentFrame = 105;
	Drain_Money(&house, &super);
	Check("then taken", house.Balance == 90);
	Unsorted::CurrentFrame = 109;
	Drain_Money(&house, &super);
	Unsorted::CurrentFrame = 110;
	Drain_Money(&house, &super);
	Check("and again", house.Balance == 80);
	super.ChargeDrainState = 1;
	Unsorted::CurrentFrame = 200;
	Drain_Money(&house, &super);
	Check("off: nothing", house.Balance == 80);

	// Text.*: the label's string, else gamemd's.
	super.ChargeDrainState = 2;
	Check("Text.Active", Readiness_Text(&super) != nullptr);
	super.ChargeDrainState = 1;
	super.RechargeTimer.StartTime = Unsorted::CurrentFrame;
	super.RechargeTimer.TimeLeft = 50;
	Check("Text.Charging: can be fired, not full", Readiness_Text(&super) != nullptr);
	super.RechargeTimer.TimeLeft = 0;
	Check("full: no Text.Ready, gamemd's", Readiness_Text(&super) == nullptr);
	super.Type = &dear;
	super.IsReady = true;
	Check("Text.Ready", Readiness_Text(&super) != nullptr);
	super.IsReady = false;
	Check("charging: no Text.Preparing, gamemd's", Readiness_Text(&super) == nullptr);
	super.IsSuspended = true;
	Check("held: no Text.Hold, gamemd's", Readiness_Text(&super) == nullptr);

	Library::Clear();
	Unsorted::CurrentFrame = 0;
	HouseClass::CurrentPlayer = savedPlayer;
	super.Type = nullptr;
	super.Owner = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestCost();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
