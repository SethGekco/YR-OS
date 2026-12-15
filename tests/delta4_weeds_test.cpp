// Library Delta 4 (Phobos 0.4): weeds and the veinhole monster as in
// Tiberian Sun. A Weeder harvests weeds (Weeds land, OverlayData 48 or
// more) without Harvester=, docks when full and, with the Teleport
// locomotor, stops heading off before it looks for weeds; the
// [AudioVisual] VeinAttack animation's middle frame deals VeinDamage with
// [CombatDamage] VeinholeWarhead (Veinhole=yes) to the technos low in its
// cell that are not immune; the weeds counter shows the player's
// OwnedWeed (RA2MD.INI ShowWeedsCounter=); a UseWeeds= superweapon charges
// from weeds, taking them when it is ready. The calls in LogicClass::Update,
// TacticalClass::Render, DisplayClass::Read_INI, AnimClass::Middle, the
// harvest mission, UnitClass's drawing and the sidebar are checked by the
// code review.

#include "w10a_world.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "saveload/classids.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

struct Hit : FakeUnit
{
	int Height = 0;
	int Taken = 0;
	WarheadTypeClass * By = nullptr;
	int GetHeight() const override { return Height; }
	DamageState ReceiveDamage(int * damage, int, WarheadTypeClass * warhead, ObjectClass *, bool, bool, HouseClass *) override
	{
		Taken += *damage;
		By = warhead;
		return DamageState::Unaffected;
	}
};

} // namespace

int main()
{
	static World world;
	world.Reset();
	CCINIClass rules;
	auto const read = [&](Library::Id id) {
		Library::Clear();
		Library::Select(id);
		Library::Read_General(&rules);
	};

	// Weeders.
	static UnitTypeClass weeder("D4WDWEEDER");
	weeder.Weeder = true;
	weeder.Harvester = false;
	weeder.Storage = 10;
	static UnitTypeClass harvester("D4WDHARV");
	harvester.Harvester = true;
	harvester.Storage = 10;
	FakeUnit pick;
	pick.Type = &weeder;
	FakeUnit ore;
	ore.Type = &harvester;
	CellClass & weeds = world.At(5, 5);
	weeds.Land = LandType::Weeds;
	weeds.OverlayData = 0x30;
	CellClass & tiberium = world.At(6, 6);
	tiberium.Land = LandType::Tiberium;

	read(Library::Id::Delta3);
	Check("delta3: a weeder takes no weeds", !Library::Delta4::Harvest_Cell(&pick, &weeds)
		&& !Library::Delta4::Weeder_Docks(&pick));
	Check("delta3: a harvester on ore", Library::Delta4::Harvest_Cell(&ore, &tiberium)
		&& !Library::Delta4::Harvest_Cell(&ore, &weeds));

	read(Library::Id::Delta4);
	Check("a weeder takes weeds", Library::Delta4::Harvest_Cell(&pick, &weeds));
	Check("a weeder takes no ore", !Library::Delta4::Harvest_Cell(&pick, &tiberium));
	weeds.OverlayData = 0x2F;
	Check("a weeds edge: nothing", !Library::Delta4::Harvest_Cell(&pick, &weeds));
	weeds.OverlayData = 0x30;
	pick.Tiberium.Tiberiums[0] = 10.0f;
	Check("a full weeder: nothing", !Library::Delta4::Harvest_Cell(&pick, &weeds));
	pick.Tiberium.Tiberiums[0] = 0.0f;
	Check("a harvester as gamemd's", Library::Delta4::Harvest_Cell(&ore, &tiberium)
		&& !Library::Delta4::Harvest_Cell(&ore, &weeds));
	Check("a weeder docks when full, a harvester as gamemd's", Library::Delta4::Weeder_Docks(&pick)
		&& !Library::Delta4::Weeder_Docks(&ore));

	// The Teleport locomotor: the destination dropped first (the fake
	// records SetDestination). A type starts with Teleport's id.
	weeder.Locomotor = ClassIds::DriveLocomotion;
	harvester.Locomotor = ClassIds::DriveLocomotion;
	pick.Destination = &world.At(9, 9);
	int const set = pick.DestinationsSet;
	Library::Delta4::Weeder_Teleport(&pick);
	Check("teleport: not that locomotor, kept", pick.DestinationsSet == set);
	weeder.Locomotor = ClassIds::TeleportLocomotion;
	Library::Delta4::Weeder_Teleport(&pick);
	Check("teleport: the destination dropped", pick.DestinationsSet == set + 1 && pick.LastDestinationSet == nullptr);
	pick.Destination = nullptr;
	Library::Delta4::Weeder_Teleport(&pick);
	Check("teleport: nowhere to go, nothing", pick.DestinationsSet == set + 1);
	ore.Destination = &world.At(9, 9);
	harvester.Locomotor = ClassIds::TeleportLocomotion;
	int const oreSet = ore.DestinationsSet;
	Library::Delta4::Weeder_Teleport(&ore);
	Check("teleport: a harvester left to gamemd", ore.DestinationsSet == oreSet);
	ore.Destination = nullptr;

	// The vein attack.
	static AnimTypeClass attack;
	static AnimTypeClass other;
	world.Rules.VeinAttack = &attack;
	world.Rules.VeinDamage = 7;
	WarheadTypeClass & warhead = *WarheadTypeClass::FindOrAllocate("D4WDVEINWH");
	rules.WriteString("CombatDamage", "VeinholeWarhead", "D4WDVEINWH");
	static UnitTypeClass victimType("D4WDVICTIM");
	static UnitTypeClass immuneType("D4WDIMMUNE");
	immuneType.ImmuneToVeins = true;
	CellClass & veins = world.At(7, 7);
	Hit low;
	low.Type = &victimType;
	Hit high;
	high.Type = &victimType;
	high.Height = 6;
	Hit immune;
	immune.Type = &immuneType;
	veins.FirstObject = &low;
	low.NextObject = &high;
	high.NextObject = &immune;
	FakeAnim anim;
	anim.Type = &attack;
	anim.Location = CoordStruct{7 * 256, 7 * 256, 0};
	auto const strike = [&]() {
		low.Taken = high.Taken = immune.Taken = 0;
		Library::Delta4::Vein_Attack(&anim);
	};

	read(Library::Id::Delta4);
	strike();
	Check("vein attack: no Veinhole=yes, no damage", low.Taken == 0);
	warhead.Veinhole = true;
	strike();
	Check("vein attack: VeinDamage with the warhead", low.Taken == 7 && low.By == &warhead);
	Check("vein attack: not too high, not immune", high.Taken == 0 && immune.Taken == 0);
	anim.Type = &other;
	strike();
	Check("vein attack: another animation, nothing", low.Taken == 0);
	anim.Type = &attack;
	read(Library::Id::Delta3);
	strike();
	Check("vein attack: delta3, nothing", low.Taken == 0);
	veins.FirstObject = nullptr;

	// The weeds counter (uimd.ini WeedsCounter.Show= is not read here:
	// with it off the counter is off).
	read(Library::Id::Delta4);
	HouseClass house;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = &house;
	house.OwnedWeed.Tiberiums[0] = 12.0f;
	Check("counter: off without WeedsCounter.Show=yes", !Library::Delta4::Weeds_Changed());
	HouseClass::CurrentPlayer = savedPlayer;

	// Weed superweapons.
	Unsorted::CurrentFrame = 1000;
	Unsorted::CurrentSWType = -1;
	world.Rules.WeedCapacity = 20;
	SuperWeaponTypeClass & chem = *new SuperWeaponTypeClass("D4WDCHEM"); // kept
	chem.RechargeTime = 300;
	rules.WriteString("D4WDCHEM", "UseWeeds", "yes");
	rules.WriteString("D4WDCHEM", "UseWeeds.Amount", "10");
	rules.WriteString("D4WDCHEM", "UseWeeds.StorageTimer", "yes");
	rules.WriteString("D4WDCHEM", "UseWeeds.ReadinessAnimationPercentage", "0.5");
	SuperWeaponTypeClass & timed = *new SuperWeaponTypeClass("D4WDTIMED"); // kept
	timed.RechargeTime = 300;
	HouseClass owner;
	auto const make = [&](SuperWeaponTypeClass * type) {
		SuperClass * const super = new SuperClass{}; // kept
		super->Type = type;
		super->Owner = &owner;
		super->IsPresent = true;
		super->CustomChargeTime = -1;
		super->CameoChargeState = -1;
		super->SpecialSoundDuration = -1;
		super->RechargeTimer = CDTimerClass{1000, 0, 300};
		return super;
	};
	auto const readSuper = [&](Library::Id id) {
		read(id);
		Library::Read_Super_Weapon_Type(&chem, &rules);
		Library::Read_Super_Weapon_Type(&timed, &rules);
	};
	readSuper(Library::Id::Delta4);
	SuperClass & weed = *make(&chem);
	SuperClass & clock = *make(&timed);
	owner.OwnedWeed.Tiberiums[0] = 4.0f;
	Check("weed super: 4 of 10, stage 21", weed.AnimStage() == 21);
	Check("weed super: picture changed", weed.HasChargeProgressed(false) && weed.CameoChargeState == 21);
	Check("weed super: the same picture", !weed.HasChargeProgressed(false));
	Check("weed super: building not ready below 50%", Library::Delta4::Weeds_Far(&weed, false)
		&& !Library::Delta4::Weeds_Near(&weed, true));
	Unsorted::CurrentFrame = 1400; // the time is long past
	Check("weed super: time alone does not ready it", !weed.HasChargeProgressed(false) && !weed.IsReady);
	Check("a timed super as gamemd's", clock.HasChargeProgressed(false) && clock.IsReady
		&& Library::Delta4::Weeds_Stage(&clock) == -1 && Library::Delta4::Weeds_Charge(&clock) == -1
		&& Library::Delta4::Weeds_Far(&clock, true) && !Library::Delta4::Weeds_Near(&clock, false));
	owner.OwnedWeed.Tiberiums[0] = 5.0f;
	Check("weed super: 50%, the building shows it ready", !Library::Delta4::Weeds_Far(&weed, true)
		&& Library::Delta4::Weeds_Near(&weed, false));
	owner.OwnedWeed.Tiberiums[0] = 7.0f;
	owner.OwnedWeed.Tiberiums[1] = 5.0f;
	Check("weed super: 12 held, ready", weed.HasChargeProgressed(false) && weed.IsReady && weed.AnimStage() == 54);
	Check("weed super: 10 taken", owner.OwnedWeed.GetTotalAmount() == 2.0f && owner.OwnedWeed.Tiberiums[0] == 0.0f);
	Check("weed super: ready on the building", !Library::Delta4::Weeds_Far(&weed, true));
	// Fired: charging again from what is left.
	weed.IsReady = false;
	weed.RechargeTimer = CDTimerClass{1400, 0, 300};
	Check("weed super: again, 2 of 10", weed.HasChargeProgressed(false) && weed.CameoChargeState == 10 && !weed.IsReady);
	// Exactly the amount is enough; a ready one shows ready when placed,
	// though nothing is held.
	owner.OwnedWeed.Tiberiums[0] = 10.0f;
	owner.OwnedWeed.Tiberiums[1] = 0.0f;
	Check("weed super: exactly 10, ready", weed.HasChargeProgressed(false) && weed.IsReady
		&& owner.OwnedWeed.GetTotalAmount() == 0.0f);
	Check("weed super: ready when placed", Library::Delta4::Weeds_Near(&weed, false));
	weed.IsReady = false;
	// Without StorageTimer the clock is the time's.
	rules.WriteString("D4WDCHEM", "UseWeeds.StorageTimer", "no");
	readSuper(Library::Id::Delta4);
	Check("weed super: no StorageTimer, the time's stage", Library::Delta4::Weeds_Stage(&weed) == -1);
	readSuper(Library::Id::Delta3);
	Check("weed super: delta3 as gamemd's", Library::Delta4::Weeds_Charge(&weed) == -1);
	owner.OwnedWeed = StorageClass();

	Library::Clear();
	world.Rules.VeinAttack = nullptr;
	RetireVehicle(pick);
	RetireVehicle(ore);
	RetireVehicle(low);
	RetireVehicle(high);
	RetireVehicle(immune);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
