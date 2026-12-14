// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch f: the controllers' and
// carriers' keys (src/library/delta2spawns.cpp). MindControlRangeLimit=
// frees a victim out of reach, MultiMindControl.ReleaseVictim= lets a
// full controller capture again and frees its first victim,
// Spawner.LimitRange= drops a target past the reach, Promote.IncludeSpawns=
// raises the spawns, and nothing without the series. The hooks
// (TechnoClass::Update, CaptureManagerClass::CanCapture and CaptureUnit)
// are checked by the code review; Powered.KillSpawns= by the review too
// (it needs a powered building's house).

#include "w12n_common.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "spawn/spawnmanagerclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>

using namespace W12n;

namespace {

void Place(FakeUnit & unit, UnitTypeClass & type, HouseClass * owner, int x)
{
	unit.Type = &type;
	unit.Owner = owner;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.Location = CoordStruct{x, 1000, 0};
}

void TestControls()
{
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto masters = std::make_unique<HouseClass>();
	masters->Type = &country;
	masters->ArrayIndex = 0;
	auto victims = std::make_unique<HouseClass>();
	victims->Type = &country;
	victims->ArrayIndex = 1;
	InfantryTypeClass & yuri = *new InfantryTypeClass("D2FYURI");     // kept
	UnitTypeClass & tank = *new UnitTypeClass("D2FTANK");             // kept
	UnitTypeClass & carrierType = *new UnitTypeClass("D2FCARRIER");   // kept
	AircraftTypeClass & hornet = *new AircraftTypeClass("D2FHORNET"); // kept
	WeaponTypeClass & launcher = *new WeaponTypeClass("D2FLAUNCH");   // kept
	launcher.Range = 10 * 256;
	carrierType.Weapon[0].WeaponType = &launcher;
	CCINIClass ini;
	ini.WriteString("D2FYURI", "MindControlRangeLimit", "3.0");
	ini.WriteString("D2FYURI", "MultiMindControl.ReleaseVictim", "yes");
	ini.WriteString("D2FCARRIER", "Spawner.LimitRange", "yes");
	ini.WriteString("D2FCARRIER", "Spawner.ExtraLimitRange", "2");
	ini.WriteString("D2FCARRIER", "Promote.IncludeSpawns", "yes");

	FakeInfantry master;
	master.Type = &yuri;
	master.Owner = masters.get();
	master.IsAlive = true;
	master.Location = CoordStruct{1000, 1000, 0};
	CaptureManagerClass manager(&master, 2, false);
	master.CaptureManager = &manager;
	FakeUnit near;
	Place(near, tank, masters.get(), 1000 + 256);
	FakeUnit far;
	Place(far, tank, masters.get(), 1000 + 5 * 256);
	FakeUnit fresh;
	Place(fresh, tank, victims.get(), 1000 + 512);
	auto control = [&](FakeUnit & unit) {
		ControlNode * const node = new ControlNode;
		node->Unit = &unit;
		node->OriginalOwner = victims.get();
		manager.ControlNodes.AddItem(node);
		unit.MindControlledBy = &master;
	};
	control(near);
	control(far);

	Library::Clear();
	Library::Read_Techno_Type(&yuri, &ini);
	Library::Delta2::Update_Controls(&master);
	Check("not chosen: none freed", manager.ControlNodes.Count == 2);
	Check("not chosen: full", !manager.CanCapture(&fresh) && !Library::Delta2::Release_Victim(&master));

	Library::Select(Library::Id::Delta2);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&yuri, &tank, &carrierType}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("full but releasing: may capture", Library::Delta2::Release_Victim(&master) && manager.CanCapture(&fresh));
	Library::Delta2::Release_First(&manager);
	Check("the first victim freed", manager.ControlNodes.Count == 1 && manager.ControlNodes.Items[0]->Unit == &far
		&& near.MindControlledBy == nullptr);
	Library::Delta2::Release_First(&manager);
	Check("not full: none freed", manager.ControlNodes.Count == 1);
	Library::Delta2::Update_Controls(&master);
	Check("out of reach (5 cells over 3): freed", manager.ControlNodes.Count == 0 && far.MindControlledBy == nullptr);
	control(near);
	Library::Delta2::Update_Controls(&master);
	Check("in reach: kept", manager.ControlNodes.Count == 1);
	manager.ControlNodes.Items[0]->Unit = nullptr;
	delete manager.ControlNodes.Items[0];
	manager.ControlNodes.Clear();
	master.CaptureManager = nullptr;

	// A carrier: its spawn promoted; its target dropped past 10 + 2 cells.
	FakeUnit carrier;
	Place(carrier, carrierType, masters.get(), 1000);
	carrier.Veterancy.Veterancy = 2.0f;
	SpawnManagerClass & spawns = *new SpawnManagerClass(&carrier, &hornet, 0, 0, 0); // kept
	carrier.SpawnManager = &spawns;
	FakeAircraft & plane = *new FakeAircraft; // kept
	plane.Type = &hornet;
	plane.Veterancy.Veterancy = 0.0f;
	SpawnControl & node = *new SpawnControl; // kept
	node.Unit = &plane;
	node.Status = SpawnControl::Idle;
	spawns.SpawnedNodes.AddItem(&node);
	FakeUnit target;
	Place(target, tank, victims.get(), 1000 + 11 * 256);
	spawns.Target = &target;
	Library::Delta2::Update_Controls(&carrier);
	Check("the spawn as veteran as its carrier", plane.Veterancy.Veterancy == 2.0f);
	Check("11 cells, in 12: the target kept", spawns.Target == &target);
	target.Location.X = 1000 + 13 * 256;
	Library::Delta2::Update_Controls(&carrier);
	Check("13 cells: the target dropped", spawns.Target == nullptr && spawns.NewTarget == nullptr);
	node.Unit = nullptr;
	carrier.SpawnManager = nullptr;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestControls();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
