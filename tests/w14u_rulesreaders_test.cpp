// The rules' type lists, [SpecialWeapons] and [Radiation] (wave 14b, upper
// range), and the type look-ups three of the lists use. Expected values by
// hand from the disassembly. The look-ups of other ranges still pending
// (infantry, buildings) and the warheads' own section reader are seams:
// handlers record what they were asked. Countries and overlays are made
// by the converted look-ups (0x512680, 0x5FEC70).
// VERIFIES 0x672280
// VERIFIES 0x6722F0
// VERIFIES 0x6725F0
// VERIFIES 0x672660
// VERIFIES 0x672840
// VERIFIES 0x6728B0
// VERIFIES 0x672920
// VERIFIES 0x672990
// VERIFIES 0x672A00
// VERIFIES 0x672A70
// VERIFIES 0x668FB0
// VERIFIES 0x66CF70
// VERIFIES 0x6CEEF0
// VERIFIES 0x74B960
// VERIFIES 0x645820
#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"
#include "super/superweapontypeclass.h"
#include "types/warheadtypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

class BuildingTypeClass;
class InfantryTypeClass;

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

template<typename T>
bool Named(T const * type, char const * id)
{
	return type != nullptr && std::strcmp(type->ID, id) == 0;
}

RulesClass & Rules()
{
	// Never freed: the rules' destructor tidies the game's lists.
	static RulesClass & rules = *new RulesClass;
	return rules;
}

void TestLookUps()
{
	Check("super: <none>", SuperWeaponTypeClass::FindOrAllocate("<NONE>") == nullptr);
	Check("super: none", SuperWeaponTypeClass::FindOrAllocate("None") == nullptr);
	int const supers = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass * const nuke = SuperWeaponTypeClass::FindOrAllocate("W14UNuke");
	Check("super: made, in Array", Named(nuke, "W14UNuke") && SuperWeaponTypeClass::Array.Count == supers + 1
		&& SuperWeaponTypeClass::Array.Items[supers] == nuke);
	Check("super: found in any case", SuperWeaponTypeClass::FindOrAllocate("w14unuke") == nuke
		&& SuperWeaponTypeClass::Array.Count == supers + 1);

	Check("voxel anim: none", VoxelAnimTypeClass::FindOrAllocate("NONE") == nullptr
		&& VoxelAnimTypeClass::FindOrAllocate("<none>") == nullptr);
	int const voxelAnims = VoxelAnimTypeClass::Array.Count;
	VoxelAnimTypeClass * const debris = VoxelAnimTypeClass::FindOrAllocate("W14UDebris");
	Check("voxel anim: made", Named(debris, "W14UDebris") && VoxelAnimTypeClass::Array.Count == voxelAnims + 1);
	Check("voxel anim: found", VoxelAnimTypeClass::FindOrAllocate("W14UDEBRIS") == debris);

	Check("particle: none", ParticleTypeClass::FindOrMake("none") == nullptr
		&& ParticleTypeClass::FindOrMake("<None>") == nullptr);
	int const particles = ParticleTypeClass::Array.Count;
	ParticleTypeClass * const gas = ParticleTypeClass::FindOrMake("W14UGas");
	Check("particle: made", Named(gas, "W14UGas") && ParticleTypeClass::Array.Count == particles + 1);
	Check("particle: found", ParticleTypeClass::FindOrMake("w14ugas") == gas);
	Check("particle: the same as the index look-up",
		ParticleTypeClass::FindOrAllocate("W14UGAS") == particles);
}

// The section `section` with `values` as the keys 0, 1, ...
void List(CCINIClass & ini, char const * section, std::vector<char const *> const & values)
{
	int i = 0;
	for (char const * value : values) {
		ini.WriteString(section, std::to_string(i++).c_str(), value);
	}
}

void TestOwnLists()
{
	RulesClass & rules = Rules();
	CCINIClass empty;
	Check("lists: none, false", !rules.Read_Animations(&empty) && !rules.Read_VoxelAnims(&empty)
		&& !rules.Read_Warheads(&empty) && !rules.Read_Particles(&empty) && !rules.Read_ParticleSystems(&empty)
		&& !rules.Read_SuperWeaponTypes(&empty));

	CCINIClass ini;
	List(ini, "Animations", {"W14UA1", "W14UA2", "w14ua1"});
	List(ini, "VoxelAnims", {"W14UV1"});
	List(ini, "Warheads", {"W14UW1", "none", "W14UW2"});
	List(ini, "Particles", {"W14UP1", "W14UGas"});
	List(ini, "ParticleSystems", {"W14US1"});
	List(ini, "SuperWeaponTypes", {"W14UNuke", "W14UStorm"});

	int const anims = AnimTypeClass::Array.Count;
	Check("animations: true", rules.Read_Animations(&ini));
	Check("animations: two made, in order", AnimTypeClass::Array.Count == anims + 2
		&& Named(AnimTypeClass::Array.Items[anims], "W14UA1") && Named(AnimTypeClass::Array.Items[anims + 1], "W14UA2"));

	int const voxelAnims = VoxelAnimTypeClass::Array.Count;
	Check("voxel anims: true", rules.Read_VoxelAnims(&ini));
	Check("voxel anims: one made", VoxelAnimTypeClass::Array.Count == voxelAnims + 1
		&& Named(VoxelAnimTypeClass::Array.Items[voxelAnims], "W14UV1"));

	int const warheads = WarheadTypeClass::Array.Count;
	Check("warheads: true", rules.Read_Warheads(&ini));
	Check("warheads: two made, none skipped", WarheadTypeClass::Array.Count == warheads + 2
		&& Named(WarheadTypeClass::Array.Items[warheads + 1], "W14UW2"));

	int const particles = ParticleTypeClass::Array.Count;
	Check("particles: true", rules.Read_Particles(&ini));
	Check("particles: one made, one found", ParticleTypeClass::Array.Count == particles + 1
		&& Named(ParticleTypeClass::Array.Items[particles], "W14UP1"));

	int const systems = ParticleSystemTypeClass::Array.Count;
	Check("particle systems: true", rules.Read_ParticleSystems(&ini));
	// The class is still abstract here: GameNew makes nothing (the
	// out-of-memory answer), the look-up answers null.
	if constexpr (GameNewWorks<ParticleSystemTypeClass>) {
		Check("particle systems: one made", ParticleSystemTypeClass::Array.Count == systems + 1
			&& Named(ParticleSystemTypeClass::Array.Items[systems], "W14US1"));
	} else {
		Check("particle systems: none made yet", ParticleSystemTypeClass::Array.Count == systems);
	}

	int const supers = SuperWeaponTypeClass::Array.Count;
	Check("super weapons: true", rules.Read_SuperWeaponTypes(&ini));
	Check("super weapons: one found, one made", SuperWeaponTypeClass::Array.Count == supers + 1
		&& Named(SuperWeaponTypeClass::Array.Items[supers], "W14UStorm"));

	// An empty value is skipped; a long name is cut to the 31 characters
	// of the buffer (and the type's ID to its own size).
	CCINIClass odd;
	odd.WriteString("Animations", "0", "");
	odd.WriteString("Animations", "1", "W14ULongNameOfThirtyFiveCharacters");
	int const before = AnimTypeClass::Array.Count;
	Check("animations: an empty value and a long one", rules.Read_Animations(&odd)
		&& AnimTypeClass::Array.Count == before + 1
		&& std::strncmp(AnimTypeClass::Array.Items[before]->ID, "W14ULongNameOfThirtyFive", 24) == 0);
}

void TestForwardedLists()
{
	RulesClass & rules = Rules();
	std::vector<std::string> infantry;
	std::vector<std::string> buildings;
	Pending::Handler i(0x524CB0, [&](char const * name) -> InfantryTypeClass * {
		infantry.push_back(name);
		return nullptr;
	});
	Pending::Handler b(0x4653C0, [&](char const * name) -> BuildingTypeClass * {
		buildings.push_back(name);
		return nullptr;
	});
	int const countries = HouseTypeClass::Array.Count;
	int const overlays = OverlayTypeClass::Array.Count;
	CCINIClass empty;
	Check("forwarded lists: none, false", !rules.Read_InfantryTypes(&empty) && !rules.Read_Countries(&empty)
		&& !rules.Read_BuildingTypes(&empty) && !rules.Read_OverlayTypes(&empty) && infantry.empty()
		&& buildings.empty() && HouseTypeClass::Array.Count == countries
		&& OverlayTypeClass::Array.Count == overlays);
	CCINIClass ini;
	List(ini, "InfantryTypes", {"E1", "", "E2"});
	List(ini, "Countries", {"W14UAmericans", "none", "w14uamericans"});
	List(ini, "BuildingTypes", {"GAPOWR", "NAPOWR"});
	List(ini, "OverlayTypes", {"W14UGasand", "", "W14UGem"});
	Check("infantry", rules.Read_InfantryTypes(&ini) && infantry == std::vector<std::string>{"E1", "E2"});
	// One country made: "none" is no type, the third the first again.
	Check("countries", rules.Read_Countries(&ini) && HouseTypeClass::Array.Count == countries + 1
		&& Named(HouseTypeClass::Array.Items[countries], "W14UAmericans"));
	Check("buildings", rules.Read_BuildingTypes(&ini) && buildings == std::vector<std::string>{"GAPOWR", "NAPOWR"});
	// Two overlays made in order; the empty value is skipped.
	Check("overlays", rules.Read_OverlayTypes(&ini) && OverlayTypeClass::Array.Count == overlays + 2
		&& Named(OverlayTypeClass::Array.Items[overlays], "W14UGasand")
		&& Named(OverlayTypeClass::Array.Items[overlays + 1], "W14UGem"));
}

void TestSpecialWeapons()
{
	RulesClass & rules = Rules();
	std::vector<WarheadTypeClass *> loaded;
	Pending::Handler load(0x75D3A0, [&](WarheadTypeClass * self, INIClass *) {
		loaded.push_back(self);
		return true;
	});
	CCINIClass empty;
	Check("special weapons: no section", !rules.Read_SpecialWeapons(&empty) && loaded.empty());

	WarheadTypeClass * const kept = WarheadTypeClass::FindOrAllocate("W14UKept");
	BulletTypeClass * const keptBullet = BulletTypeClass::FindOrAllocate("W14UKeptB");
	rules.NukeWarhead = kept;
	rules.MutateWarhead = kept;
	rules.NukeDown = keptBullet;
	rules.EMPulseWarhead = kept;
	CCINIClass ini;
	ini.WriteString("SpecialWeapons", "NukeWarhead", "W14UNukeWH");
	ini.WriteString("SpecialWeapons", "NukeProjectile", "W14UNukeP");
	ini.WriteString("SpecialWeapons", "MutateExplosionWarhead", "W14UMutX");
	ini.WriteString("SpecialWeapons", "EMPulseWarhead", "none");
	ini.WriteString("SpecialWeapons", "EMPulseProjectile", "W14UEmpP");
	ini.WriteString("SpecialWeapons", "MutateWarhead", "");
	Check("special weapons: true", rules.Read_SpecialWeapons(&ini));
	Check("special weapons: NukeWarhead", Named(rules.NukeWarhead, "W14UNukeWH"));
	Check("special weapons: NukeProjectile a bullet", Named(rules.NukeProjectile, "W14UNukeP")
		&& BulletTypeClass::FindOrAllocate("W14UNukeP") == rules.NukeProjectile);
	Check("special weapons: NukeDown missing, kept", rules.NukeDown == keptBullet);
	Check("special weapons: MutateWarhead empty, kept", rules.MutateWarhead == kept);
	Check("special weapons: MutateExplosionWarhead", Named(rules.MutateExplosionWarhead, "W14UMutX"));
	Check("special weapons: none clears", rules.EMPulseWarhead == nullptr);
	Check("special weapons: EMPulseProjectile a bullet", Named(rules.EMPulseProjectile, "W14UEmpP"));
	bool inOrder = static_cast<int>(loaded.size()) == WarheadTypeClass::Array.Count;
	for (std::size_t n = 0; inOrder && n < loaded.size(); ++n) {
		inOrder = loaded[n] == WarheadTypeClass::Array.Items[n];
	}
	Check("special weapons: every warhead read its section, in order", inOrder);
}

void TestRadiation()
{
	RulesClass & rules = Rules();
	CCINIClass empty;
	rules.RadLevelMax = 77;
	Check("radiation: no section", !rules.Read_Radiation(&empty) && rules.RadLevelMax == 77);
	rules.RadDurationMultiple = 1;
	rules.RadApplicationDelay = 2;
	rules.RadLevelDelay = 4;
	rules.RadLightDelay = 5;
	rules.RadLevelFactor = 0.25;
	rules.RadLightFactor = 0.5;
	rules.RadTintFactor = 0.75;
	rules.RadColor = ColorStruct{9, 8, 7};
	WarheadTypeClass * const site = WarheadTypeClass::FindOrAllocate("W14URadSite");
	rules.RadSiteWarhead = site;
	CCINIClass ini;
	ini.WriteString("Radiation", "RadDurationMultiple", "3");
	ini.WriteString("Radiation", "RadLevelMax", "500");
	ini.WriteString("Radiation", "RadLevelFactor", "0.2");
	ini.WriteString("Radiation", "RadTintFactor", "1.5");
	ini.WriteString("Radiation", "RadColor", "0,255,12");
	Check("radiation: true", rules.Read_Radiation(&ini));
	Check("radiation: the ints", rules.RadDurationMultiple == 3 && rules.RadApplicationDelay == 2
		&& rules.RadLevelMax == 500 && rules.RadLevelDelay == 4 && rules.RadLightDelay == 5);
	// ReadDouble scans a float.
	Check("radiation: the doubles", rules.RadLevelFactor == static_cast<double>(0.2f) && rules.RadLightFactor == 0.5
		&& rules.RadTintFactor == 1.5);
	Check("radiation: the color", rules.RadColor.R == 0 && rules.RadColor.G == 255 && rules.RadColor.B == 12);
	Check("radiation: the warhead kept", rules.RadSiteWarhead == site);
	CCINIClass other;
	other.WriteString("Radiation", "RadSiteWarhead", "W14URadOther");
	Check("radiation: the warhead read", rules.Read_Radiation(&other) && Named(rules.RadSiteWarhead, "W14URadOther")
		&& rules.RadColor.G == 255 && rules.RadLevelMax == 500);
}

} // namespace

int main()
{
	TestLookUps();
	TestOwnLists();
	TestForwardedLists();
	TestSpecialWeapons();
	TestRadiation();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
