// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch b: the warheads' keys
// read (and none without the series), the splash and anim list picks,
// MindControl.Anim='s ring outside a capture, and a detonation: the
// disguise taken off, the mind control broken, the critical damage by
// kind and ImmuneToCrit=, and the reach (CellSpread=, else the target).
// The hooks (BulletClass::Detonate, MapClass::SelectDamageAnimation,
// CaptureManagerClass::CaptureUnit's ring) are checked by the code
// review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "capture/capturemanagerclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <memory>
#include <vector>

using namespace W12n;

namespace {

struct Blow
{
	void const * Victim;
	int Damage;
	WarheadTypeClass * Warhead;
};
std::vector<Blow> blows;

struct Struck : FakeUnit
{
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool,
		HouseClass *) override
	{
		blows.push_back(Blow{this, *damage, warhead});
		return DamageState::Unaffected;
	}
};

void Place(Struck & unit, UnitTypeClass & type, int x, int y)
{
	unit.Type = &type;
	unit.IsAlive = true;
	unit.IsOnMap = true;
	unit.InLimbo = false;
	unit.Health = 100;
	unit.Location = CoordStruct{x, y, 0};
}

int Blows_On(void const * victim)
{
	int count = 0;
	for (Blow const & blow : blows) {
		count += blow.Victim == victim ? 1 : 0;
	}
	return count;
}

void TestRead()
{
	WarheadTypeClass & wet = *new WarheadTypeClass("D2WET"); // kept
	AnimTypeClass & small = *new AnimTypeClass("D2SPLSM");    // kept
	AnimTypeClass & medium = *new AnimTypeClass("D2SPLMD");   // kept
	AnimTypeClass & large = *new AnimTypeClass("D2SPLLG");    // kept
	AnimTypeClass & ring = *new AnimTypeClass("D2RING");      // kept
	CCINIClass ini;
	ini.WriteString("D2WET", "SplashList", "D2SPLSM, D2SPLMD,none, D2SPLLG");
	ini.WriteString("D2WET", "MindControl.Anim", "D2RING");

	Library::Clear();
	Library::Read_Warhead_Type(&wet, &ini);
	AnimTypeClass * chosen = nullptr;
	Check("not chosen: no splash list", !Library::Delta2::Splash(&wet, 0, chosen));
	wet.EMEffect = true;
	Check("not chosen: EMEffect picks at random", Library::Delta2::Anim_List_Random(&wet));

	Library::Select(Library::Id::Delta2);
	Library::Read_Warhead_Type(&wet, &ini);
	Check("EMEffect no longer picks", !Library::Delta2::Anim_List_Random(&wet));
	Check("small damage: the first", Library::Delta2::Splash(&wet, 10, chosen) && chosen == &small);
	Check("35: the second", Library::Delta2::Splash(&wet, 35, chosen) && chosen == &medium);
	Check("much: the last", Library::Delta2::Splash(&wet, 5000, chosen) && chosen == &large);
	Check("below 0: the first", Library::Delta2::Splash(&wet, -100, chosen) && chosen == &small);
	Check("outside a capture: the rules' ring", Library::Delta2::Control_Anim(&ring) == &ring
		&& Library::Delta2::Control_Anim(nullptr) == nullptr);

	ini.WriteString("D2WET", "SplashList.PickRandom", "yes");
	ini.WriteString("D2WET", "AnimList.PickRandom", "yes");
	Library::Read_Warhead_Type(&wet, &ini);
	Check("AnimList.PickRandom", Library::Delta2::Anim_List_Random(&wet));
	bool listed = true;
	for (int i = 0; i < 20; ++i) {
		listed = listed && Library::Delta2::Splash(&wet, 0, chosen) && (chosen == &small || chosen == &medium || chosen == &large);
	}
	Check("at random: one of the list", listed);

	Library::Clear();
	Check("cleared: no splash list", !Library::Delta2::Splash(&wet, 0, chosen));
	wet.EMEffect = false;
}

void TestDetonation()
{
	UnitTypeClass & tank = *new UnitTypeClass("D2CTANK");     // kept
	UnitTypeClass & armored = *new UnitTypeClass("D2CARMOR"); // kept
	WarheadTypeClass & crit = *new WarheadTypeClass("D2CRIT"); // kept
	WarheadTypeClass & point = *new WarheadTypeClass("D2POINT"); // kept
	WarheadTypeClass & none = *new WarheadTypeClass("D2NONE");   // kept
	crit.CellSpread = 2.0f;
	CCINIClass ini;
	ini.WriteString("D2CRIT", "RemoveDisguise", "yes");
	ini.WriteString("D2CRIT", "RemoveMindControl", "yes");
	ini.WriteString("D2CRIT", "Crit.Chance", "1.0");
	ini.WriteString("D2CRIT", "Crit.ExtraDamage", "50");
	ini.WriteString("D2CRIT", "Crit.Affects", "units");
	ini.WriteString("D2POINT", "Crit.Chance", "1.0");
	ini.WriteString("D2POINT", "Crit.ExtraDamage", "7");
	ini.WriteString("D2NONE", "Crit.Chance", "1.0");
	ini.WriteString("D2NONE", "Crit.ExtraDamage", "9");
	ini.WriteString("D2NONE", "Crit.Affects", "infantry, buildings");
	ini.WriteString("D2CARMOR", "ImmuneToCrit", "yes");

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	for (WarheadTypeClass * warhead : {&crit, &point, &none}) {
		Library::Read_Warhead_Type(warhead, &ini);
	}
	Library::Read_Techno_Type(&tank, &ini);
	Library::Read_Techno_Type(&armored, &ini);

	HouseTypeClass & land = *new HouseTypeClass("D2CLAND"); // kept
	auto victims = std::make_unique<HouseClass>();
	auto controllers = std::make_unique<HouseClass>();
	victims->Type = controllers->Type = &land;
	victims->ArrayIndex = 0;
	controllers->ArrayIndex = 1;

	Struck near;
	Place(near, tank, 1000, 1000);
	near.Owner = victims.get();
	near.Disguised = true;
	Struck shielded;
	Place(shielded, armored, 1100, 1000);
	shielded.Owner = victims.get();
	Struck far;
	Place(far, tank, 1000 + 3 * 256, 1000);
	far.Owner = victims.get();

	// `near` mind controlled by a master of the other house.
	FakeInfantry master;
	master.Owner = controllers.get();
	CaptureManagerClass manager(&master, 3, false);
	master.CaptureManager = &manager;
	ControlNode * const node = new ControlNode;
	node->Unit = &near;
	node->OriginalOwner = victims.get();
	manager.ControlNodes.AddItem(node);
	near.MindControlledBy = &master;
	near.Owner = controllers.get();

	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("disguise taken off", !near.Disguised);
	Check("mind control broken", near.MindControlledBy == nullptr && manager.ControlNodes.Count == 0
		&& near.LastOwningHouseSet == victims.get());
	Check("critical damage in the spread", Blows_On(&near) == 1 && blows.front().Damage == 50
		&& blows.front().Warhead == &crit);
	Check("immune to crits", Blows_On(&shielded) == 0);
	Check("outside the spread", Blows_On(&far) == 0);

	// No spread: only the target.
	blows.clear();
	Library::Delta2::Detonated(&point, CoordStruct{1000, 1000, 0}, nullptr, &far);
	Check("no spread: the target only", Blows_On(&far) == 1 && Blows_On(&near) == 0 && blows.front().Damage == 7);
	blows.clear();
	Library::Delta2::Detonated(&point, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("no spread, no target: none", blows.empty());

	// Affects no vehicles.
	blows.clear();
	Library::Delta2::Detonated(&none, CoordStruct{1000, 1000, 0}, nullptr, &near);
	Check("a kind not named: none", blows.empty());

	// Not chosen: nothing.
	Library::Clear();
	near.Disguised = true;
	blows.clear();
	Library::Delta2::Detonated(&crit, CoordStruct{1000, 1000, 0}, nullptr, nullptr);
	Check("not chosen: nothing", near.Disguised && blows.empty());

	master.CaptureManager = nullptr;
	near.Owner = shielded.Owner = far.Owner = nullptr;
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestRead();
	TestDetonation();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
