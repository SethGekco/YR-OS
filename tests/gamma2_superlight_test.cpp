// Library Gamma 2 (Ares 0.2): the superweapons' lighting (Light.Enabled=,
// Light.Ambient=, Light.Red=, Light.Green=, Light.Blue=), through Gamma 2
// and the clone lighting Alpha 5 and Alpha 2 hand the readers.

#include "w10a_world.h"

#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "scenario/scenarioclass.h"
#include "super/nukeflash.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

SuperWeaponTypeClass & Super(char const * id, int kind)
{
	SuperWeaponTypeClass & type = *new SuperWeaponTypeClass(id); // kept, as the other tests' types
	type.Type = kind;
	return type;
}

void TestLighting()
{
	SuperWeaponTypeClass & nuke = Super("G2LNUKE", 0);
	SuperWeaponTypeClass & storm = Super("G2LSTORM", 2);
	SuperWeaponTypeClass & dominator = Super("G2LDOM", 7);
	SuperWeaponTypeClass & dark = Super("G2LDARK", 7);
	SuperWeaponTypeClass & same = Super("G2LSAME", 0);
	CCINIClass ini;
	ini.WriteString("G2LNUKE", "Light.Ambient", "50");
	ini.WriteString("G2LNUKE", "Light.Red", "10");
	ini.WriteString("G2LSTORM", "Light.Enabled", "no");
	ini.WriteString("G2LDARK", "Light.Enabled", "no");
	ini.WriteString("G2LSAME", "Light.Blue", "-1");
	auto const read = [&]() {
		for (SuperWeaponTypeClass * type : {&nuke, &storm, &dominator, &dark, &same}) {
			Library::Read_Super_Weapon_Type(type, &ini);
		}
	};
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.AmbientOriginal = 77;
	unsigned const savedFlash = NukeFlash::Status;
	SuperClass super{};
	using namespace Library::Gamma2;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	super.Type = &nuke;
	Light_Launched(&super);
	NukeFlash::Status = 1;
	Check("gamma1: gamemd's", Super_Lighting(0) == nullptr && Super_Ambient(0, 200) == 200 && Super_Lit(0));

	Library::Select(Library::Id::Gamma2);
	read();
	Light_Launched(&super);
	NukeFlash::Status = 0;
	Check("the nuke's: only while the flash fades in", Super_Lighting(0) == nullptr);
	NukeFlash::Status = 1;
	LightingStruct const * light = Super_Lighting(0);
	Check("Light.Red=; the rest the flash's", light != nullptr && light->Tint.Red == 10
		&& light->Tint.Green == scenario.NukeLighting.Tint.Green && light->Tint.Blue == scenario.NukeLighting.Tint.Blue
		&& light->Level == scenario.NukeLighting.Level && light->Ground == scenario.NukeLighting.Ground);
	Check("Light.Ambient=", Super_Ambient(0, 200) == 50 && Super_Lit(0));
	super.Type = &same;
	Light_Launched(&super);
	light = Super_Lighting(0);
	Check("-1: the scenario's", light != nullptr && light->Tint.Blue == scenario.NukeLighting.Tint.Blue
		&& light->Tint.Red == scenario.NukeLighting.Tint.Red && Super_Ambient(0, 200) == 200);
	NukeFlash::Status = 0;

	// The storm, through Alpha 5's readers: Light.Enabled=no lights nothing.
	super.Type = &storm;
	Light_Launched(&super);
	Check("storm: not lit", !Super_Lit(2) && !Library::Alpha5::Storm_Lit());
	Check("the map's lighting, ambient", Library::Alpha5::Storm_Lighting() == &scenario.NormalLighting
		&& Library::Alpha5::Storm_Ambient(87) == 77);
	NukeFlash::Status = 1;
	Check("the flash's while it fades in", Library::Alpha5::Storm_Lighting() == &scenario.NukeLighting);
	NukeFlash::Status = 0;

	// The Dominator, through Alpha 2's: no key, gamemd's.
	super.Type = &dominator;
	Light_Launched(&super);
	Check("dominator: no key, gamemd's", Library::Alpha2::Dominator_Lighting() == nullptr
		&& Library::Alpha2::Dominator_Lit() && Library::Alpha2::Dominator_Ambient(150) == 150
		&& Library::Alpha2::Dominator_Change_Rate(1) == 1);
	super.Type = &dark;
	Light_Launched(&super);
	int const normalRate = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->AmbientChangeRate, 900.0));
	Check("Light.Enabled=no: the map's rate", !Library::Alpha2::Dominator_Lit()
		&& Library::Alpha2::Dominator_Change_Rate(1) == normalRate
		&& Library::Alpha2::Dominator_Lighting() == &scenario.NormalLighting);

	Library::Clear();
	Check("cleared: gamemd's", Library::Alpha2::Dominator_Lit() && Library::Alpha2::Dominator_Lighting() == nullptr
		&& Library::Alpha5::Storm_Lit() && Super_Lighting(2) == nullptr);
	NukeFlash::Status = savedFlash;
	super.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestLighting();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
