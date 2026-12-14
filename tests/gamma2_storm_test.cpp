// Library Gamma 2 (Ares 0.2): Type=LightningStorm's own keys (SW.Range=,
// SW.Damage=, Lightning.*), run as Alpha 5's storm clones.

#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/alpha5.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "super/lightningstorm.h"
#include "super/superweapontypeclass.h"

#include <climits>
#include <cstdio>

using namespace W10a;

namespace {

void TestStorm()
{
	RulesClass & rules = *RulesClass::Instance;
	int const saved[6] = {rules.LightningDamage, rules.LightningStormDuration, rules.LightningDeferment,
		rules.LightningCellSpread, rules.LightningHitDelay, rules.LightningScatterDelay};
	rules.LightningDamage = 200;
	rules.LightningStormDuration = 900;
	rules.LightningDeferment = 250;
	rules.LightningCellSpread = 10;
	rules.LightningHitDelay = 10;
	rules.LightningScatterDelay = 5;
	// The rules' own clouds and sounds, which a storm without the keys
	// keeps.
	rules.WeatherConClouds.AddItem(AnimTypeClass::FindOrAllocate("G2RULECLOUD"));
	rules.LightningSounds.AddItem(7);
	int const clouds = rules.WeatherConClouds.Count;
	int const sounds = rules.LightningSounds.Count;
	SuperWeaponTypeClass & storm = *new SuperWeaponTypeClass("G2STORM"); // kept, as the other tests' types
	SuperWeaponTypeClass & calm = *new SuperWeaponTypeClass("G2CALM");
	SuperWeaponTypeClass & nuke = *new SuperWeaponTypeClass("G2SNUKE");
	storm.Type = 2;
	calm.Type = 2;
	nuke.Type = 0;
	CCINIClass ini;
	ini.WriteString("G2STORM", "SW.Range", "7");
	ini.WriteString("G2STORM", "SW.Damage", "55");
	ini.WriteString("G2STORM", "SW.Deferment", "0");
	ini.WriteString("G2STORM", "Lightning.Duration", "-1");
	ini.WriteString("G2STORM", "Lightning.RadarOutage", "33");
	ini.WriteString("G2STORM", "Lightning.RadarOutageAffects", "all");
	ini.WriteString("G2STORM", "Lightning.HitDelay", "0");
	ini.WriteString("G2STORM", "Lightning.ScatterCount", "3");
	ini.WriteString("G2STORM", "Lightning.DebrisMin", "5");
	ini.WriteString("G2STORM", "Lightning.DebrisMax", "5");
	ini.WriteString("G2STORM", "Lightning.Debris", "G2DEBRIS");
	ini.WriteString("G2STORM", "Lightning.CloudHeight", "600");
	ini.WriteString("G2STORM", "Lightning.IgnoreLightningRod", "yes");
	ini.WriteString("G2STORM", "Lightning.Clouds", "G2CLOUD");
	ini.WriteString("G2CALM", "Lightning.ScatterCount", "0");
	ini.WriteString("G2SNUKE", "Lightning.Duration", "5");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&storm, &calm, &nuke}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	HouseClass & first = *new HouseClass; // kept
	HouseClass & second = *new HouseClass;
	using namespace Library::Alpha5;

	LightningStorm::Clear();
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Start_Storm(&storm);
	Swap_Storm_Rules(true);
	Check("gamma1: the rules' storm", rules.LightningDamage == 200 && !Storm_Outage(nullptr));
	Swap_Storm_Rules(false);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	read();
	Start_Storm(&storm);
	Swap_Storm_Rules(true);
	Check("the weapon's values in the rules' place", rules.LightningDamage == 55 && rules.LightningCellSpread == 7
		&& rules.LightningStormDuration == -1 && rules.LightningDeferment == 0 && rules.LightningScatterDelay == 5);
	Check("Lightning.HitDelay=0: no direct hits", rules.LightningHitDelay == INT_MAX);
	Check("Lightning.Clouds=", rules.WeatherConClouds.Count == 1
		&& rules.WeatherConClouds.Items[0] == AnimTypeClass::FindOrAllocate("G2CLOUD"));
	int z = -5;
	Check("Lightning.CloudHeight=", Storm_Cloud_Z(&z) && z == 600);
	int fewest = 2;
	int most = 4;
	Storm_Debris_Range(&fewest, &most);
	TypeList<AnimTypeClass *> const * const debris = Storm_Debris(&rules.MetallicDebris);
	Check("Lightning.DebrisMin=, .DebrisMax=, .Debris=", fewest == 5 && most == 5 && debris != &rules.MetallicDebris
		&& debris->Count == 1 && debris->Items[0] == AnimTypeClass::FindOrAllocate("G2DEBRIS"));
	Check("Lightning.IgnoreLightningRod=", Storm_Ignores_Rods());
	first.RadarBlackoutTimer.TimeLeft = 0;
	second.RadarBlackoutTimer.TimeLeft = 0;
	{
		HouseClass * houses[2] = {&first, &second};
		LentArray<HouseClass *> lent(HouseClass::Array, houses, 2);
		Check("Lightning.RadarOutage=, Affects=all", Storm_Outage(&first) && first.RadarBlackoutTimer.TimeLeft == 33
			&& second.RadarBlackoutTimer.TimeLeft == 33);
	}
	Swap_Storm_Rules(false);
	Check("the rules' own back", rules.LightningDamage == 200 && rules.LightningCellSpread == 10
		&& rules.LightningHitDelay == 10 && rules.WeatherConClouds.Count == clouds);
	LightningStorm::Clear();
	Swap_Storm_Rules(false);
	Check("the run ends with the storm", !Storm_Ignores_Rods() && !Storm_Cloud_Z(&z));

	Start_Storm(&calm);
	Swap_Storm_Rules(true);
	Check("no keys: the rules'; ScatterCount=0: no scattered clouds", rules.LightningDamage == 200
		&& rules.LightningCellSpread == 10 && rules.LightningScatterDelay == INT_MAX && rules.LightningHitDelay == 10);
	Check("no keys: the rules' clouds and sounds stand", rules.WeatherConClouds.Count == clouds
		&& rules.LightningSounds.Count == sounds);
	Swap_Storm_Rules(false);
	LightningStorm::Clear();
	Swap_Storm_Rules(false);

	Start_Storm(&nuke);
	Swap_Storm_Rules(true);
	Check("another kind: no storm of its own", rules.LightningStormDuration == 900 && !Storm_Outage(nullptr));
	Swap_Storm_Rules(false);

	Library::Clear();
	LightningStorm::Clear();
	rules.LightningDamage = saved[0];
	rules.LightningStormDuration = saved[1];
	rules.LightningDeferment = saved[2];
	rules.LightningCellSpread = saved[3];
	rules.LightningHitDelay = saved[4];
	rules.LightningScatterDelay = saved[5];
	rules.WeatherConClouds.RemoveItem(rules.WeatherConClouds.Count - 1);
	rules.LightningSounds.RemoveItem(rules.LightningSounds.Count - 1);
}

} // namespace

int main()
{
	static World world;
	TestStorm();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
