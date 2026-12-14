// Library Gamma 12 (Ares 3.0), the third batch: the harvesters' and
// Slave Miners' scan keys (Harvester.LongScan=, .ShortScan=,
// .TooFarDistance=, .ScanCorrection=, .KickDelay=) and selling docked
// units (UnitSell=, Unsellable=, [General] UnitsUnsellable=). The hooks
// (UnitClass::Mission_Harvest, the SlaveManagerClass scans,
// UnitClass::Mission_Guard and Mission_AreaGuard, FootClass::CanBeSold)
// are checked by the code review, CanBeSold's docked answer here too.

#include "w12n_common.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma12.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W12n;

namespace {

World * world = nullptr;

struct Things
{
	UnitTypeClass Harv{"G12HHARV"};
	UnitTypeClass Miner{"G12HMINER"};
	UnitTypeClass Plain{"G12HPLAIN"};
	UnitTypeClass Keep{"G12HKEEP"};
	UnitTypeClass Free{"G12HFREE"};
	BuildingTypeClass Slave{"G12HSLMN"};
	BuildingTypeClass Depot{"G12HDEPOT"};
	BuildingTypeClass Shed{"G12HSHED"};
	BuildingTypeClass Pad{"G12HPAD"};
	HouseClass House;
	Vehicle Unit;
	Motor Loco;
	FakeBuilding Dock;
	TechnoClass * Links[1] = {nullptr};
};

void Read_All(Things & t, CCINIClass & ini)
{
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&t.Harv, &t.Miner, &t.Plain, &t.Keep,
			 &t.Free, &t.Slave, &t.Depot, &t.Shed, &t.Pad}) {
		Library::Read_Techno_Type(type, &ini);
	}
}

CCINIClass & Keys()
{
	static CCINIClass ini;
	ini.WriteString("G12HHARV", "Harvester.LongScan", "7");
	ini.WriteString("G12HHARV", "Harvester.ShortScan", "3");
	ini.WriteString("G12HHARV", "Harvester.TooFarDistance", "4");
	ini.WriteString("G12HHARV", "Harvester.KickDelay", "-1");
	ini.WriteString("G12HMINER", "Harvester.KickDelay", "5");
	ini.WriteString("G12HSLMN", "Harvester.ScanCorrection", "2");
	ini.WriteString("G12HSLMN", "Harvester.TooFarDistance", "9");
	ini.WriteString("G12HSLMN", "Harvester.KickDelay", "1");
	ini.WriteString("G12HSHED", "UnitSell", "yes");
	ini.WriteString("G12HPAD", "UnitSell", "no");
	ini.WriteString("G12HKEEP", "Unsellable", "yes");
	ini.WriteString("G12HFREE", "Unsellable", "no");
	return ini;
}

void TestScans(Things & t)
{
	CCINIClass & ini = Keys();
	FakeBuilding & building = *new FakeBuilding; // kept
	building.Type = &t.Slave;
	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Read_All(t, ini);
	t.Unit.Type = &t.Harv;
	Check("gamma11: the rules' cells", Library::Gamma12::Long_Scan(&t.Unit, 10) == 10
		&& Library::Gamma12::Short_Scan(&t.Unit, 6) == 6 && Library::Gamma12::Too_Far(&t.Unit, 5) == 5);

	Library::Select(Library::Id::Gamma12);
	Read_All(t, ini);
	Check("LongScan and ShortScan", Library::Gamma12::Long_Scan(&t.Unit, 10) == 7
		&& Library::Gamma12::Short_Scan(&t.Unit, 6) == 3);
	Check("TooFarDistance on a vehicle", Library::Gamma12::Too_Far(&t.Unit, 5) == 4);
	Check("ScanCorrection: a building's alone", Library::Gamma12::Scan_Correction(&t.Unit, 1) == 1
		&& Library::Gamma12::Scan_Correction(&building, 1) == 2);
	Check("TooFarDistance: a vehicle's alone", Library::Gamma12::Too_Far(&building, 5) == 5);
	t.Unit.Type = &t.Plain;
	Check("no keys: the rules' cells", Library::Gamma12::Long_Scan(&t.Unit, 10) == 10
		&& Library::Gamma12::Short_Scan(&t.Unit, 6) == 6 && Library::Gamma12::Too_Far(&t.Unit, 5) == 5);
	Check("no techno: the cells given", Library::Gamma12::Long_Scan(nullptr, 10) == 10);

	// The kick delay: the rule's 10 frames, a vehicle's own key.
	Unsorted::CurrentFrame = 100;
	RulesClass::Instance->SlaveMinerKickFrameDelay = 10;
	Check("the rule's delay", Library::Gamma12::Kick_Due(&t.Unit, 89) && !Library::Gamma12::Kick_Due(&t.Unit, 90));
	t.Unit.Type = &t.Miner;
	Check("a vehicle's KickDelay", Library::Gamma12::Kick_Due(&t.Unit, 94) && !Library::Gamma12::Kick_Due(&t.Unit, 95));
	t.Unit.Type = &t.Harv;
	Check("-1: never of itself", !Library::Gamma12::Kick_Due(&t.Unit, -100000));
	Check("a building: the rule's delay", Library::Gamma12::Kick_Due(&building, 89)
		&& !Library::Gamma12::Kick_Due(&building, 90));
	Library::Select(Library::Id::Gamma11);
	t.Unit.Type = &t.Harv;
	Check("gamma11: the rule's delay", Library::Gamma12::Kick_Due(&t.Unit, 89) && !Library::Gamma12::Kick_Due(&t.Unit, 90));
	Library::Clear();
}

void Dock(Things & t, BuildingTypeClass & type, UnitTypeClass & unit, CoordStruct where)
{
	world->Reset();
	Game::IsActive = true; // the cells' GetBuilding answers only in a game
	t.House.ArrayIndex = 0;
	t.Dock.Type = &type;
	t.Dock.Owner = &t.House;
	Place(t.Dock, Centre(5, 5));
	t.Dock.NextObject = nullptr;
	world->At(5, 5).FirstObject = &t.Dock;
	t.Unit.Type = &unit;
	t.Unit.Owner = &t.House;
	t.Unit.Locomotor = &t.Loco;
	t.Loco.Moving = false;
	Place(t.Unit, where);
	t.Links[0] = &t.Dock;
	t.Unit.RadioLinks.Items = t.Links;
	t.Unit.RadioLinks.Capacity = 1;
	t.Unit.RadioLinks.IsAllocated = false;
}

void TestSelling(Things & t)
{
	CCINIClass & ini = Keys();
	t.Depot.UnitRepair = true;
	t.Shed.UnitRepair = false;
	t.Pad.UnitRepair = true;
	CoordStruct const offCentre{5 * 256 + 20, 5 * 256 + 230, 0}; // more than 0x80 leptons from the centre

	Library::Clear();
	Library::Select(Library::Id::Gamma11);
	Read_All(t, ini);
	Dock(t, t.Depot, t.Plain, offCentre);
	Check("gamma11: not asked", Library::Gamma12::Docked_Sellable(&t.Unit) == -1);

	Library::Select(Library::Id::Gamma12);
	Read_All(t, ini);
	Dock(t, t.Depot, t.Plain, offCentre);
	Check("UnitRepair=yes: on any of its cells", Library::Gamma12::Docked_Sellable(&t.Unit) == 1);
	Check("CanBeSold says so", t.Unit.CanBeSold());
	t.Loco.Moving = true;
	Check("moving: not docked", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);
	Dock(t, t.Depot, t.Plain, Centre(6, 5));
	Check("off its cells: no", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);
	Dock(t, t.Depot, t.Plain, offCentre);
	t.Links[0] = nullptr;
	Check("no link: no", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);
	Dock(t, t.Shed, t.Plain, offCentre);
	Check("UnitSell=yes without UnitRepair", Library::Gamma12::Docked_Sellable(&t.Unit) == 1);
	Dock(t, t.Pad, t.Plain, offCentre);
	Check("UnitSell=no with UnitRepair", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);
	Dock(t, t.Depot, t.Keep, offCentre);
	Check("Unsellable=yes", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);

	CCINIClass general;
	general.WriteString("General", "UnitsUnsellable", "yes");
	Library::Read_General(&general);
	Dock(t, t.Depot, t.Plain, offCentre);
	Check("UnitsUnsellable=yes", Library::Gamma12::Docked_Sellable(&t.Unit) == 0);
	Dock(t, t.Depot, t.Free, offCentre);
	Check("Unsellable=no over it", Library::Gamma12::Docked_Sellable(&t.Unit) == 1);

	t.Links[0] = nullptr;
	t.Unit.Locomotor = nullptr;
	world->At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;
	Library::Clear();
}

} // namespace

int main()
{
	world = new World;
	Things * const things = new Things; // kept: the types stay registered
	TestScans(*things);
	TestSelling(*things);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
