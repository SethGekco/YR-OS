// Library Delta 4 (Phobos 0.4): debris and meteor impacts.
//
// artmd.ini [Animation] (a Bouncer= or IsMeteor= one; AnimClass::Update)
// and rulesmd.ini [VoxelAnim] (VoxelAnimClass::Update):
// ExplodeOnWater= (no): yes makes a piece that lands on water explode as
// on land (its ExpireAnim= and its warhead; no Spawns= or ore on water).
// Warhead.Detonate= (no): yes detonates the warhead fully (Detonate_Full,
// a projectile of its own, the animation's house its owner) in place of
// gamemd's damage area and combat flash. WakeAnim= (gamemd: [General]
// Wake=, none for a meteor), SplashAnims= (gamemd: [CombatDamage]
// SplashList=) and SplashAnims.PickRandom= (no): the wake and the splash a
// piece makes on water. Modelled: without SplashAnims= and
// .PickRandom=, gamemd's pick of the list stays (a meteor's the last,
// other debris the first), as the page's default list does not say
// which; with SplashAnims= its last; .PickRandom= one at random
// (ScenarioClass's randomizer). The splash is as high over the piece as
// gamemd's (3 leptons for an animation; 5 for a voxel meteor, 10 for
// other voxel debris).

#include "library/delta4.h"

#include "animtype/animtypeclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "types/warheadtypeclass.h"

#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

// Delta 4's animation maker and full detonation (delta4warheads.cpp; seams
// for the tests).
extern void (*Anim_Maker)(AnimTypeClass *, CoordStruct const &, HouseClass *, TechnoClass *, bool);
extern bool (*Full_Detonator)(WarheadTypeClass *, int, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *);

namespace {

struct ImpactKeys
{
	bool ExplodeOnWater = false;
	bool Detonate = false;
	bool WakeSet = false;
	AnimTypeClass * Wake = nullptr;
	bool SplashSet = false;
	std::vector<AnimTypeClass *> Splash;
	bool PickRandom = false;
};

// By animation or voxel animation type.
std::unordered_map<void const *, ImpactKeys> impacts;

// The piece whose warhead Impact_Detonated detonated (Flash_Warhead takes
// it, right after).
void const * detonated = nullptr;

char * Trimmed(char * text)
{
	while (*text == ' ' || *text == '\t') {
		++text;
	}
	char * end = text + std::strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return text;
}

bool Is_None(char const * name)
{
	return *name == '\0' || Platform_Stricmp(name, "none") == 0 || Platform_Stricmp(name, "<none>") == 0;
}

ImpactKeys const * Keys_Of(void const * type)
{
	if (impacts.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = impacts.find(type);
	return found != impacts.end() ? &found->second : nullptr;
}

} // namespace

void Read_Impact_Keys(void const * type, char const * section, INIClass * ini)
{
	if (!In_Series() || type == nullptr || section == nullptr || ini == nullptr) {
		return;
	}
	static char const * const names[] = {"ExplodeOnWater", "Warhead.Detonate", "WakeAnim", "SplashAnims",
		"SplashAnims.PickRandom"};
	bool any = impacts.count(type) != 0;
	for (char const * const name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ImpactKeys & keys = impacts[type];
	keys.ExplodeOnWater = ini->ReadBool(section, "ExplodeOnWater", keys.ExplodeOnWater);
	keys.Detonate = ini->ReadBool(section, "Warhead.Detonate", keys.Detonate);
	keys.PickRandom = ini->ReadBool(section, "SplashAnims.PickRandom", keys.PickRandom);
	char value[0x400];
	if (ini->Exists(section, "WakeAnim")) {
		ini->ReadString(section, "WakeAnim", "", value, sizeof(value));
		char * const name = Trimmed(value);
		keys.WakeSet = true;
		keys.Wake = Is_None(name) ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
	if (ini->Exists(section, "SplashAnims")) {
		ini->ReadString(section, "SplashAnims", "", value, sizeof(value));
		keys.SplashSet = true;
		keys.Splash.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			char * const name = Trimmed(word);
			if (!Is_None(name)) {
				keys.Splash.push_back(AnimTypeClass::FindOrAllocate(name));
			}
		}
	}
}

bool Water_Impact(void const * type, bool meteor, CoordStruct const & where, int up)
{
	if (!In_Series()) {
		return false;
	}
	ImpactKeys const * const keys = Keys_Of(type);
	if (keys == nullptr) {
		return false;
	}
	if (keys->ExplodeOnWater) {
		return true;
	}
	if (!keys->WakeSet && !keys->SplashSet && !keys->PickRandom) {
		return false;
	}
	RulesClass const * const rules = RulesClass::Instance;
	AnimTypeClass * const wake = keys->WakeSet ? keys->Wake : meteor ? nullptr : rules->Wake;
	if (wake != nullptr) {
		Anim_Maker(wake, where, nullptr, nullptr, false);
	}
	AnimTypeClass * const * items = keys->SplashSet ? keys->Splash.data() : rules->SplashList.Items;
	int const count = keys->SplashSet ? static_cast<int>(keys->Splash.size()) : rules->SplashList.Count;
	if (count > 0) {
		int const pick = keys->PickRandom ? ScenarioClass::Instance->Random.RandomRanged(0, count - 1)
			: keys->SplashSet || meteor ? count - 1
										: 0;
		if (AnimTypeClass * const splash = items[pick]) {
			Anim_Maker(splash, CoordStruct{where.X, where.Y, where.Z + up}, nullptr, nullptr, false);
		}
	}
	return true;
}

bool Splash_Only(void const * type, bool onWater)
{
	if (!onWater || !In_Series()) {
		return false;
	}
	ImpactKeys const * const keys = Keys_Of(type);
	return keys != nullptr && !keys->ExplodeOnWater && (keys->WakeSet || keys->SplashSet || keys->PickRandom);
}

bool Impact_Detonated(void const * piece, void const * type, WarheadTypeClass * warhead, int damage,
	CoordStruct const & where, HouseClass * house)
{
	detonated = nullptr;
	if (!In_Series() || warhead == nullptr) {
		return false;
	}
	ImpactKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || !keys->Detonate || !Full_Detonator(warhead, damage, nullptr, where, nullptr, house)) {
		return false;
	}
	detonated = piece;
	return true;
}

WarheadTypeClass * Flash_Warhead(void const * piece, WarheadTypeClass * warhead)
{
	bool const done = piece != nullptr && piece == detonated;
	detonated = nullptr;
	return done ? nullptr : warhead;
}

void Reset_Impacts()
{
	impacts.clear();
	detonated = nullptr;
}

} // namespace Delta4
} // namespace Library
