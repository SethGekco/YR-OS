// Library Delta 2 (Phobos 0.2 to 0.2.2.2), batch e: radiation types and
// owned radiation (src/library/delta2radiation.cpp) on the wave 10a
// world: a weapon's RadType= makes sites of its type, run with its
// values; radiation is owned by the firer's house (not with
// Rad.NoOwner=), scored to it and spares what its warhead's AffectsAllies=
// spares; RadApplicationDelay.Building= hurts buildings. Lighting is
// switched off so the light sources only record their levels.
#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <memory>

using namespace W10a;

namespace {

WeaponTypeClass * Weapon(char const * id, int level)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	std::strcpy(weapon->ID, id);
	weapon->RadLevel = level;
	return weapon;
}

RadSiteClass * Site_On(CellStruct const & cell, char const * type, HouseClass const * owner)
{
	for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
		RadSiteClass * const site = RadSiteClass::Array.Items[index];
		char const * const name = Library::Delta2::Rad_Site_Type(site);
		bool const sameType = type == nullptr ? name == nullptr : name != nullptr && std::strcmp(name, type) == 0;
		if (site->BaseCell.X == cell.X && site->BaseCell.Y == cell.Y && sameType
			&& Library::Delta2::Rad_Site_Owner(site) == owner) {
			return site;
		}
	}
	return nullptr;
}

void Test(World & world)
{
	world.Reset();
	Unsorted::CurrentFrame = 100;
	world.Scenario.Theater = 0;
	RulesClass & rules = world.Rules;
	WarheadTypeClass * const plainWarhead = WarheadTypeClass::FindOrAllocate("D2EPLAINWH");
	rules.RadDurationMultiple = 10;
	rules.RadApplicationDelay = 16;
	rules.RadLevelMax = 500;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLevelFactor = 0.2;
	rules.RadLightFactor = 2.0;
	rules.RadTintFactor = 1.0;
	rules.RadColor = ColorStruct{0, 255, 0};
	rules.RadSiteWarhead = plainWarhead;
	WeaponTypeClass * const gun = Weapon("D2EGUN", 200);
	WeaponTypeClass * const plain = Weapon("D2EPLAIN", 100);
	WeaponTypeClass * const anon = Weapon("D2EANON", 100);
	CCINIClass ini;
	ini.WriteString("RadiationTypes", "0", "D2EGREEN");
	ini.WriteString("D2EGREEN", "RadDurationMultiple", "2");
	ini.WriteString("D2EGREEN", "RadApplicationDelay", "5");
	ini.WriteString("D2EGREEN", "RadApplicationDelay.Building", "4");
	ini.WriteString("D2EGREEN", "RadLevelMax", "100");
	ini.WriteString("D2EGREEN", "RadLevelDelay", "10");
	ini.WriteString("D2EGREEN", "RadLightDelay", "20");
	ini.WriteString("D2EGREEN", "RadLevelFactor", "0.5");
	ini.WriteString("D2EGREEN", "RadColor", "0,0,255");
	ini.WriteString("D2EGREEN", "RadSiteWarhead", "D2ERADWH");
	ini.WriteString("D2EGUN", "RadType", "D2EGREEN");
	ini.WriteString("D2EANON", "Rad.NoOwner", "yes");
	WarheadTypeClass * const typed = WarheadTypeClass::FindOrAllocate("D2ERADWH");

	HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ArrayIndex = 0;
	auto enemy = std::make_unique<HouseClass>();
	enemy->Type = &country;
	enemy->ArrayIndex = 1;
	static UnitTypeClass * const tank = new UnitTypeClass;
	FakeFoot firer;
	firer.TypePtr = tank;
	firer.Owner = house.get();
	CellStruct const base{5, 5};

	// Not chosen: gamemd's radiation.
	Library::Clear();
	Library::Delta2::Read_Radiation_Types(&ini);
	Library::Read_Weapon_Type(gun, &ini);
	Check("not chosen: gamemd's ApplyRadiationToCell", !Library::Delta2::Apply_Radiation(base, 1, gun, &firer));

	Library::Select(Library::Id::Delta2);
	Library::Delta2::Read_Radiation_Types(&ini);
	for (WeaponTypeClass * weapon : {gun, plain, anon}) {
		Library::Read_Weapon_Type(weapon, &ini);
	}

	// Ownerless plain radiation on a cell without tracked sites: gamemd's.
	Check("Rad.NoOwner, no type: gamemd's", !Library::Delta2::Apply_Radiation(base, 1, anon, &firer));
	Check("no firer, no type: gamemd's", !Library::Delta2::Apply_Radiation(base, 1, plain, nullptr));

	// The gun's type, owned: a site run with its values.
	Check("the gun: its own site", Library::Delta2::Apply_Radiation(base, 1, gun, &firer));
	RadSiteClass * const green = Site_On(base, "D2EGREEN", house.get());
	Check("a site of the type, owned, held by the cell", green != nullptr && world.At(5, 5).GetRadSite() == green);
	if (green == nullptr) {
		return;
	}
	CheckIs("its duration: its multiple 2 times 200", green->RadDuration, 400);
	CheckIs("its level steps: 400 / its delay 10", green->LevelSteps, 40);
	Check("its tint: its blue", green->Tint[0] == 0 && green->Tint[1] == 0 && green->Tint[2] == 1000);
	Check("the rules kept", rules.RadDurationMultiple == 10 && rules.RadSiteWarhead == plainWarhead
		&& rules.RadColor.G == 255);
	Check("the gun again: the same site", Library::Delta2::Apply_Radiation(base, 1, gun, &firer)
		&& Site_On(base, "D2EGREEN", house.get()) == green && green->RadLevel == 400);

	// Plain radiation with an owner: tracked, [Radiation]'s values.
	Check("plain, owned: tracked", Library::Delta2::Apply_Radiation(base, 1, plain, &firer));
	RadSiteClass * const owned = Site_On(base, nullptr, house.get());
	Check("an owned plain site of [Radiation]'s duration, the cell keeps the gun's",
		owned != nullptr && owned->RadDuration == 1000 && world.At(5, 5).GetRadSite() == green);
	Check("ownerless plain on a tracked cell: its own site",
		Library::Delta2::Apply_Radiation(base, 1, anon, &firer) && Site_On(base, nullptr, nullptr) != nullptr);

	// Damage: the type's every 5 frames, at most 100, times 0.5, its
	// warhead, the owner scored.
	FakeFoot victim;
	victim.TypePtr = tank;
	victim.IsAlive = true;
	victim.InLimbo = false;
	victim.Owner = enemy.get();
	victim.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Unsorted::CurrentFrame = 115;
	Check("frame 115: hit", Library::Delta2::Irradiate(&victim));
	Check("its cap 100 times 0.5 from its warhead, the owner's house", victim.DamagesReceived == 1
		&& victim.LastDamage == 50 && victim.LastDamageWarhead == typed && victim.LastDamageAttacker == nullptr
		&& victim.LastDamageHouse == house.get());
	Unsorted::CurrentFrame = 116;
	Check("frame 116: not its delay", !Library::Delta2::Irradiate(&victim) && victim.DamagesReceived == 1);
	Unsorted::CurrentFrame = 112;
	Check("frame 112: the owned plain one's 16", Library::Delta2::Irradiate(&victim)
		&& victim.LastDamageWarhead == plainWarhead && victim.LastDamageHouse == house.get());

	// AffectsAllies=: the owner's own spared without it.
	FakeFoot own;
	own.TypePtr = tank;
	own.IsAlive = true;
	own.InLimbo = false;
	own.Owner = house.get();
	own.Location = victim.Location;
	Unsorted::CurrentFrame = 115;
	typed->AffectsAllies = false;
	Check("AffectsAllies=no: the owner's own spared", !Library::Delta2::Irradiate(&own) && own.DamagesReceived == 0);
	typed->AffectsAllies = true;
	Check("AffectsAllies=yes: hurt", Library::Delta2::Irradiate(&own) && own.DamagesReceived == 1);

	// Plain level: the tracked shares left to the library.
	Check("a cell with no tracked site: the level given", Library::Delta2::Plain_Rad_Level(CellStruct{9, 9}, 77) == 77);
	Check("the tracked share taken off", Library::Delta2::Plain_Rad_Level(base, 500) < 500);

	// Buildings: every RadApplicationDelay.Building= (4) frames.
	BuildingTypeClass & hutType = *new BuildingTypeClass; // kept
	auto * const hut = new FakeBuilding;
	hut->Type = &hutType;
	hut->IsAlive = true;
	hut->InLimbo = false;
	hut->Owner = enemy.get();
	hut->Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	CellStruct at{};
	hut->GetMapCoords(&at);
	Unsorted::CurrentFrame = 116;
	bool const hit = Library::Delta2::Irradiate_Building(hut);
	CheckIs("the building's cell X", at.X, 5);
	CheckIs("the building's cell Y", at.Y, 5);
	Check("a building on the type's cell: hurt at frame 116", hit && hut->DamagesReceived == 1
		&& hut->LastDamageWarhead == typed && hut->LastDamageHouse == house.get());
	Unsorted::CurrentFrame = 117;
	Check("frame 117: not its delay", !Library::Delta2::Irradiate_Building(hut));
	FakeFoot * const notBuilding = &victim;
	Check("a foot: no building damage", !Library::Delta2::Irradiate_Building(notBuilding));

	// Delta 4 (Phobos 0.4): every cell of a 2x2 foundation is hit by each
	// site there, at most RadBuildingDamageMaxCount= times a site.
	static CellStruct square[] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}, {0x7FFF, 0x7FFF}};
	hutType.FoundationData = square;
	Library::Select(Library::Id::Delta4);
	// The type's own delays (Delta 3 uses [Radiation]'s by default).
	ini.WriteString("Radiation", "UseGlobalRadApplicationDelay", "no");
	Library::Delta2::Read_Radiation_Types(&ini);
	Unsorted::CurrentFrame = 116;
	int const before = hut->DamagesReceived;
	Check("delta4: hurt cell by cell", Library::Delta2::Irradiate_Building(hut));
	int const everyCell = hut->DamagesReceived - before;
	ini.WriteString("D2EGREEN", "RadBuildingDamageMaxCount", "1");
	Library::Delta2::Read_Radiation_Types(&ini);
	int const middle = hut->DamagesReceived;
	Library::Delta2::Irradiate_Building(hut);
	int const capped = hut->DamagesReceived - middle;
	Check("delta4: RadBuildingDamageMaxCount=1: fewer hits", everyCell > capped && capped >= 1);
	hutType.FoundationData = nullptr;
	Retire(*hut);
	delete hut;

	// The sites go: the cell keeps another.
	RadSiteClass * const ownerless = Site_On(base, nullptr, nullptr);
	delete green;
	Check("the gun's site gone: another held", world.At(5, 5).GetRadSite() != nullptr
		&& world.At(5, 5).GetRadSite() != green);
	delete owned;
	delete ownerless;
	Check("all gone: nothing held", world.At(5, 5).GetRadSite() == nullptr);
	Check("the rules kept at the end", rules.RadDurationMultiple == 10 && rules.RadSiteWarhead == plainWarhead);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	LightSourceClass::LightingEnabled = false;
	Test(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
