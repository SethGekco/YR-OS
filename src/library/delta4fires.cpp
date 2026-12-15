// Library Delta 4 (Phobos 0.4): fire animations spawned by Scorch= and
// Flamer= (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// Tiberian Sun's fires from Scorch=yes and Flamer=yes animations, as Gamma
// 6 (Ares 0.8) brings them back, made customizable; in the series it takes
// Gamma 6's place (Expired_Fires, where AnimClass::Update ends an
// animation after its last loop with no Next=). artmd.ini [Animation]:
// ConstrainFireAnimsToCellSpots= (yes: each fire at the infantry
// sub-position nearest it, CellClass::FindInfantrySubposition);
// FireAnimDisallowedLandTypes= (a list of land types; Scorch=yes:
// water, rock, beach, ice; else none); AttachFireAnimsToParent= (Scorch=
// yes: yes; else no: a fire follows the object the animation follows);
// SmallFireCount= (Flamer=yes: 2; else 1), SmallFireAnims= ([AudioVisual]
// SmallFire=), SmallFireChances= (Flamer: 1.0, 0.5; else 1.0),
// SmallFireDistances= (cells; Flamer: 0.25, 0.625; else 0.0);
// LargeFireCount= (1), LargeFireAnims= ([AudioVisual] LargeFire=),
// LargeFireChances= (0.5), LargeFireDistances= (0.4375) for Flamer=yes
// only. Fire i takes the list's entry i, the last one past its end; a
// chance is a share or a percentage. A Flamer=yes animation in the air
// (ObjectClass::IsInAir) makes none. Scorch=yes with Flamer=yes gives
// Flamer's fires (as Gamma 6's).
// Modelled: an animation picked at random from a list of several; each
// fire in a random direction at its distance (the game's generator, as
// the fires are game objects); the small fires before the large ones.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct FireList
{
	int Count = -1;                        // -1: not given
	std::vector<AnimTypeClass *> Anims;    // empty: the rules' fire
	std::vector<double> Chances;           // empty: the default
	std::vector<double> Distances;         // empty: the default
};

struct FireKeys
{
	int Constrain = -1;  // ConstrainFireAnimsToCellSpots= (-1: yes)
	int Lands = -1;      // FireAnimDisallowedLandTypes= bits (-1: not given)
	int Attach = -1;     // AttachFireAnimsToParent= (-1: not given)
	FireList Small;
	FireList Large;
};

std::unordered_map<AnimTypeClass const *, FireKeys> fireKeys;

char const * const landNames[] = {"clear", "road", "water", "rock", "wall", "tiberium", "beach", "rough", "ice",
	"railroad", "tunnel", "weeds"};

char * Trim(char * word)
{
	while (*word == ' ' || *word == '\t') {
		++word;
	}
	char * end = word + std::strlen(word);
	while (end > word && (end[-1] == ' ' || end[-1] == '\t')) {
		*--end = '\0';
	}
	return word;
}

double Share(char const * text)
{
	char * end = nullptr;
	double const read = Delta_Number(text, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

void Read_List(INIClass * ini, char const * section, char const * prefix, FireList & list)
{
	char key[0x40];
	char value[0x200];
	std::snprintf(key, sizeof(key), "%sCount", prefix);
	if (ini->Exists(section, key)) {
		list.Count = ini->ReadInteger(section, key, 0);
	}
	std::snprintf(key, sizeof(key), "%sAnims", prefix);
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		list.Anims.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			char * const name = Trim(word);
			if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
				list.Anims.push_back(AnimTypeClass::FindOrAllocate(name));
			}
		}
	}
	std::snprintf(key, sizeof(key), "%sChances", prefix);
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		list.Chances.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			list.Chances.push_back(Share(Trim(word)));
		}
	}
	std::snprintf(key, sizeof(key), "%sDistances", prefix);
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		list.Distances.clear();
		for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
			list.Distances.push_back(Delta_Number(Trim(word), nullptr));
		}
	}
}

double Entry(std::vector<double> const & given, std::vector<double> const & stock, int index)
{
	std::vector<double> const & list = given.empty() ? stock : given;
	if (list.empty()) {
		return 0.0;
	}
	return list[static_cast<std::size_t>(index) < list.size() ? static_cast<std::size_t>(index) : list.size() - 1];
}

// One kind of fire (small or large): up to `count`, each on its chance.
void Spawn(AnimClass * parent, CoordStruct const & here, FireList const & list, int count, AnimTypeClass * rulesFire,
	std::vector<double> const & chances, std::vector<double> const & distances, int lands, bool constrain,
	bool attach)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	for (int i = 0; i < count; ++i) {
		double const chance = Entry(list.Chances, chances, i);
		if (chance < 1.0) {
			int const draw = random.RandomRanged(0, 99999);
			if (static_cast<double>(draw) >= chance * 100000.0) {
				continue;
			}
		}
		AnimTypeClass * fire = rulesFire;
		if (!list.Anims.empty()) {
			int const pick = list.Anims.size() == 1 ? 0
				: random.RandomRanged(0, static_cast<int>(list.Anims.size()) - 1);
			fire = list.Anims[static_cast<std::size_t>(pick)];
		}
		if (fire == nullptr) {
			continue;
		}
		CoordStruct at = here;
		int const distance = FPU::Ftol(FPU::Chop_Multiply(Entry(list.Distances, distances, i), 256.0));
		if (distance != 0) {
			double const angle = FPU::Chop_Multiply(static_cast<double>(random.RandomRanged(0, 255)),
				6.283185307179586 / 256.0);
			at.X += FPU::Ftol(FPU::Chop_Multiply(Math::cos(angle), static_cast<double>(distance)));
			at.Y += FPU::Ftol(FPU::Chop_Multiply(Math::sin(angle), static_cast<double>(distance)));
		}
		CellStruct const position{static_cast<short>(at.X / 256), static_cast<short>(at.Y / 256)};
		CellClass * const cell = MapClass::Instance.GetCellAt(position);
		if (cell == nullptr) {
			continue;
		}
		int const land = static_cast<int>(cell->Land);
		if (land >= 0 && land < 12 && (lands & (1 << land)) != 0) {
			continue;
		}
		if (constrain) {
			CoordStruct spot;
			cell->FindInfantrySubposition(&spot, at, true, false, false);
			at.X = spot.X;
			at.Y = spot.Y;
		}
		AnimClass * const made = new AnimClass(fire, at, 0, 1, 0x600, 0, false);
		made->Owner = parent->Owner; // +0x180
		if (attach && parent->OwnerObject != nullptr) { // +0xCC
			made->SetOwnerObject(parent->OwnerObject);
		}
	}
}

} // namespace

void Read_Fire_Keys(AnimTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const keys[] = {"ConstrainFireAnimsToCellSpots", "FireAnimDisallowedLandTypes",
		"AttachFireAnimsToParent", "SmallFireCount", "SmallFireAnims", "SmallFireChances", "SmallFireDistances",
		"LargeFireCount", "LargeFireAnims", "LargeFireChances", "LargeFireDistances"};
	bool any = false;
	for (char const * key : keys) {
		any = any || ini->Exists(section, key);
	}
	if (!any) {
		return;
	}
	FireKeys & fire = fireKeys[type];
	if (ini->Exists(section, "ConstrainFireAnimsToCellSpots")) {
		fire.Constrain = ini->ReadBool(section, "ConstrainFireAnimsToCellSpots", true) ? 1 : 0;
	}
	if (ini->Exists(section, "AttachFireAnimsToParent")) {
		fire.Attach = ini->ReadBool(section, "AttachFireAnimsToParent", false) ? 1 : 0;
	}
	char value[0x100];
	if (ini->Exists(section, "FireAnimDisallowedLandTypes")) {
		int lands = 0;
		if (ini->ReadString(section, "FireAnimDisallowedLandTypes", "", value, sizeof(value)) > 0) {
			for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
				char * const name = Trim(word);
				for (int land = 0; land < 12; ++land) {
					if (Platform_Stricmp(name, landNames[land]) == 0) {
						lands |= 1 << land;
					}
				}
			}
		}
		fire.Lands = lands;
	}
	Read_List(ini, section, "SmallFire", fire.Small);
	Read_List(ini, section, "LargeFire", fire.Large);
}

bool Expired_Fires(AnimClass * anim)
{
	if (!In_Series() || anim == nullptr || anim->Type == nullptr) {
		return false;
	}
	AnimTypeClass const * const type = anim->Type;
	if (!type->Scorch && !type->Flamer) {
		return true; // none, and none of Gamma 6's
	}
	static FireKeys const none;
	auto const found = fireKeys.empty() ? fireKeys.end() : fireKeys.find(type);
	FireKeys const & keys = found != fireKeys.end() ? found->second : none;
	bool const flamer = type->Flamer;
	if (flamer && anim->IsInAir()) {
		return true;
	}
	CoordStruct here;
	anim->GetCoords(&here);
	static int const waterRockBeachIce = (1 << 2) | (1 << 3) | (1 << 6) | (1 << 8);
	int const lands = keys.Lands >= 0 ? keys.Lands : flamer ? 0 : waterRockBeachIce;
	bool const constrain = keys.Constrain != 0;
	bool const attach = keys.Attach >= 0 ? keys.Attach != 0 : !flamer;
	RulesClass const * const rules = RulesClass::Instance;
	static std::vector<double> const flamerChances{1.0, 0.5};
	static std::vector<double> const flamerDistances{0.25, 0.625};
	static std::vector<double> const one{1.0};
	static std::vector<double> const zero{0.0};
	static std::vector<double> const largeChances{0.5};
	static std::vector<double> const largeDistances{0.4375};
	int const smallCount = keys.Small.Count >= 0 ? keys.Small.Count : flamer ? 2 : 1;
	Spawn(anim, here, keys.Small, smallCount, rules->SmallFire, flamer ? flamerChances : one,
		flamer ? flamerDistances : zero, lands, constrain, attach);
	if (flamer) {
		int const largeCount = keys.Large.Count >= 0 ? keys.Large.Count : 1;
		Spawn(anim, here, keys.Large, largeCount, rules->LargeFire, largeChances, largeDistances, lands, constrain,
			attach);
	}
	return true;
}

void Reset_Fires()
{
	fireKeys.clear();
}

} // namespace Delta4
} // namespace Library
