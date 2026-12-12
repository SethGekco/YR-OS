// Library Alpha 4's per-weapon radiation and UseRadColor (RockPatch 1.07,
// radiation.htm and specialcolors.htm), as src/library/alpha4radiation.cpp
// models them, on the wave 10a world: a weapon's own [Radiation] keys make
// sites of its kind, run with its values and hurt with its own delay,
// cap, factor and warhead; plain radiation keeps gamemd's. Lighting is
// switched off (LightSourceClass::LightingEnabled) so the light sources
// only record their levels.
#include "w10a_world.h"
#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/alpha4.h"
#include "library/library.h"
#include "lighting/lightsourceclass.h"
#include "radsite/radsiteclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstring>

using namespace W10a;

namespace {

WarheadTypeClass * Warhead(char const * id)
{
	return WarheadTypeClass::FindOrAllocate(id);
}

WeaponTypeClass * Weapon(char const * id, int level)
{
	WeaponTypeClass * const weapon = new WeaponTypeClass; // never deleted
	std::strcpy(weapon->ID, id);
	weapon->RadLevel = level;
	return weapon;
}

void Set_Rules(RulesClass & rules, WarheadTypeClass * plain)
{
	rules.RadDurationMultiple = 10;
	rules.RadApplicationDelay = 16;
	rules.RadLevelMax = 500;
	rules.RadLevelDelay = 90;
	rules.RadLightDelay = 60;
	rules.RadLevelFactor = 0.2;
	rules.RadLightFactor = 2.0;
	rules.RadTintFactor = 1.0;
	rules.RadColor = ColorStruct{0, 255, 0};
	rules.RadSiteWarhead = plain;
}

bool Rules_Kept(RulesClass const & rules, WarheadTypeClass * plain)
{
	return rules.RadDurationMultiple == 10 && rules.RadApplicationDelay == 16 && rules.RadLevelMax == 500
		&& rules.RadLevelDelay == 90 && rules.RadLightDelay == 60 && rules.RadLevelFactor == 0.2
		&& rules.RadLightFactor == 2.0 && rules.RadTintFactor == 1.0 && rules.RadColor.G == 255
		&& rules.RadColor.B == 0 && rules.RadSiteWarhead == plain;
}

RadSiteClass * Site_On(CellStruct const & cell, bool ofKind)
{
	for (int index = 0; index < RadSiteClass::Array.Count; ++index) {
		RadSiteClass * const site = RadSiteClass::Array.Items[index];
		if (site->BaseCell.X == cell.X && site->BaseCell.Y == cell.Y
			&& (Library::Alpha4::Rad_Site_Kind(site) != nullptr) == ofKind) {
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
	WarheadTypeClass * const plainWarhead = Warhead("A4PLAINWH");
	Set_Rules(rules, plainWarhead);
	WeaponTypeClass * const gun = Weapon("A4RADGUN", 200);
	WeaponTypeClass * const plain = Weapon("A4PLAINGUN", 100);
	WeaponTypeClass * const beam = Weapon("A4BEAM", 0);
	CCINIClass ini;
	ini.WriteString("A4RADGUN", "RadDurationMultiple", "2");
	ini.WriteString("A4RADGUN", "RadApplicationDelay", "5");
	ini.WriteString("A4RADGUN", "RadLevelMax", "100");
	ini.WriteString("A4RADGUN", "RadLevelDelay", "10");
	ini.WriteString("A4RADGUN", "RadLightDelay", "20");
	ini.WriteString("A4RADGUN", "RadLevelFactor", "0.5");
	ini.WriteString("A4RADGUN", "RadColor", "0,0,255");
	ini.WriteString("A4RADGUN", "RadSiteWarhead", "A4RADWH");
	ini.WriteString("A4RADGUN", "UseRadColor", "yes");
	ini.WriteString("A4BEAM", "UseRadColor", "yes");
	CellStruct const base{5, 5};

	// Series 3: nothing read, gamemd's radiation.
	Library::Clear();
	Library::Select(Library::Id::Alpha3);
	Library::Read_Weapon_Type(gun, &ini);
	Library::Read_Weapon_Type(beam, &ini);
	ColorStruct color{};
	Check("alpha3: no UseRadColor", !Library::Alpha4::Rad_Color(gun, &color));
	Check("alpha3: gamemd's ApplyRadiationToCell", !Library::Alpha4::Apply_Radiation(base, 1, gun));

	Library::Clear();
	Library::Select(Library::Id::Alpha4);
	Library::Read_Weapon_Type(gun, &ini);
	Library::Read_Weapon_Type(plain, &ini);
	Library::Read_Weapon_Type(beam, &ini);

	// UseRadColor: the weapon's RadColor, else [Radiation]'s.
	Check("alpha4: the gun's RadColor", Library::Alpha4::Rad_Color(gun, &color) && color.R == 0 && color.G == 0
		&& color.B == 255);
	Check("alpha4: a beam without RadColor: [Radiation]'s",
		Library::Alpha4::Rad_Color(beam, &color) && color.G == 255 && color.B == 0);
	Check("alpha4: no UseRadColor", !Library::Alpha4::Rad_Color(plain, &color));

	// Plain radiation on a cell without a site of a kind: gamemd's.
	Check("plain weapon, no kinds: gamemd's", !Library::Alpha4::Apply_Radiation(base, 1, plain));
	Check("the beam (UseRadColor only) is no kind", !Library::Alpha4::Apply_Radiation(base, 1, beam));

	// The gun's kind: a site run with its values, the rules kept.
	Check("the gun: its own site", Library::Alpha4::Apply_Radiation(base, 1, gun));
	RadSiteClass * const kind = Site_On(base, true);
	Check("a site of the gun's kind, held by the cell", kind != nullptr && world.At(5, 5).GetRadSite() == kind
		&& std::strcmp(Library::Alpha4::Rad_Site_Kind(kind), "A4RADGUN") == 0);
	if (kind == nullptr) {
		return;
	}
	CheckIs("its duration: its multiple 2 times 200", kind->RadDuration, 400);
	CheckIs("its level steps: 400 / its delay 10", kind->LevelSteps, 40);
	CheckIs("its light steps: 400 / its delay 20", kind->IntensitySteps, 20);
	CheckIs("its intensity: [Radiation]'s RadLightFactor 2 times 200", kind->Intensity, 400);
	Check("its tint: its blue", kind->Tint[0] == 0 && kind->Tint[1] == 0 && kind->Tint[2] == 1000);
	Check("its timers: its delays", kind->RadLevelTimer.TimeLeft == 10 && kind->RadLightTimer.TimeLeft == 20);
	Check("the rules kept", Rules_Kept(rules, plainWarhead));
	Check("the base cell: its 200", world.At(5, 5).RadLevel == 200.0);

	// More of the kind: the same site.
	Check("the gun again", Library::Alpha4::Apply_Radiation(base, 1, gun));
	Check("the same site, more level, its multiple", Site_On(base, true) == kind && kind->RadLevel == 400
		&& kind->RadDuration == 800);
	Check("the rules kept after Add", Rules_Kept(rules, plainWarhead));

	// Plain radiation on the kind's cell: a plain site beside it.
	Check("plain weapon on the kind's cell: the library", Library::Alpha4::Apply_Radiation(base, 1, plain));
	RadSiteClass * const plainSite = Site_On(base, false);
	Check("a plain site of [Radiation]'s duration, the cell keeps the kind's", plainSite != nullptr
		&& plainSite->RadDuration == 1000 && plainSite->LevelSteps == 11 && world.At(5, 5).GetRadSite() == kind);
	Check("plain again: the plain site", Library::Alpha4::Apply_Radiation(base, 1, plain)
		&& Site_On(base, false) == plainSite && plainSite->RadLevel == 200);

	// The cell's level split: the kind's 400, the rest plain. gamemd's Add
	// takes one step more than is left off the cell (Deactivate: 400 / 10
	// + 1 = 41 steps of 5 from the kind's 200, the cell kept at 0; 1000 /
	// 90 + 1 = 12 steps of 100 / 11 from the plain 100): 400 + 100 -
	// 109.09 + 200 = 590.9 on the cell, 190.9 of it plain.
	Check("the cell's level", std::fabs(world.At(5, 5).RadLevel - (500.0 - 1200.0 / 11.0 + 200.0)) < 1e-9);
	CheckIs("the plain share of the cell, truncated", Library::Alpha4::Plain_Rad_Level(base, 590), 190);
	CellStruct const outside{9, 9};
	Check("a cell with no kind: the level given", Library::Alpha4::Plain_Rad_Level(outside, 77) == 77);

	// Update: the kind's level timer of 10 frames.
	Unsorted::CurrentFrame = 110;
	kind->Update();
	Check("updated: the kind's timer again 10", kind->RadLevelTimer.TimeLeft == 10 && kind->RadTimeLeft == 799);
	Check("the rules kept after Update", Rules_Kept(rules, plainWarhead));

	// Damage: every 5 frames, at most 100, times 0.5, its warhead.
	static UnitTypeClass * const tank = new UnitTypeClass;
	FakeFoot foot;
	foot.TypePtr = tank;
	foot.IsAlive = true;
	foot.InLimbo = false;
	foot.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	Unsorted::CurrentFrame = 115;
	Check("frame 115: hit", Library::Alpha4::Irradiate(&foot));
	Check("its cap 100 times 0.5 from its warhead", foot.DamagesReceived == 1 && foot.LastDamage == 50
		&& foot.LastDamageWarhead == WarheadTypeClass::FindOrAllocate("A4RADWH") && foot.LastDamageDistance == 0
		&& foot.LastDamageAttacker == nullptr && foot.LastDamagePreventedEscape);
	Unsorted::CurrentFrame = 116;
	Check("frame 116: not its delay", !Library::Alpha4::Irradiate(&foot) && foot.DamagesReceived == 1);
	Unsorted::CurrentFrame = 120;
	foot.Location = CoordStruct{9 * 256 + 128, 9 * 256 + 128, 0};
	Check("off its cells: no hit", !Library::Alpha4::Irradiate(&foot) && foot.DamagesReceived == 1);
	foot.Location = CoordStruct{5 * 256 + 128, 5 * 256 + 128, 0};
	tank->ImmuneToRadiation = true;
	Check("immune: no hit", !Library::Alpha4::Irradiate(&foot) && foot.DamagesReceived == 1);
	tank->ImmuneToRadiation = false;
	foot.InLimbo = true;
	Check("in limbo: no hit", !Library::Alpha4::Irradiate(&foot));
	foot.InLimbo = false;

	// Series 3 chosen: the sites are plain again.
	Library::Select(Library::Id::Alpha3);
	Check("alpha3 chosen: no kinds", Library::Alpha4::Rad_Site_Kind(kind) == nullptr
		&& !Library::Alpha4::Irradiate(&foot) && Library::Alpha4::Plain_Rad_Level(base, 600) == 600);
	Library::Select(Library::Id::Alpha4);

	// The kind's site goes: the plain one is held in its place.
	delete kind;
	Check("the kind's site gone: the plain one held", world.At(5, 5).GetRadSite() == plainSite);
	delete plainSite;
	Check("the plain one gone: nothing held", world.At(5, 5).GetRadSite() == nullptr);
	Check("the rules kept at the end", Rules_Kept(rules, plainWarhead));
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
