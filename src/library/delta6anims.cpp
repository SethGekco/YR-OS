// Library Delta 6 (Phobos 0.5): promotion animations per type and the
// spawns' facing; delta6.h.
//
// - [AudioVisual] Promote.VeteranAnimation=, Promote.EliteAnimation=
//   and a TechnoType's own (the [AudioVisual] ones when not given): lists
//   of AnimTypes from Delta 6 (Delta 4 and 5 read one name). A techno
//   promoted to veteran plays one of the veteran list, to elite one of the
//   elite list (no elite list anywhere: the veteran one's), following it
//   (Delta 4's Promote_Anim, asked from TechnoClass::Update). With more
//   than one, one at random from the scenario's numbers (modelled); a
//   single entry takes no number. "none" is no animation.
// - [General] Spawner.UseTurretFacing= (no) and a TechnoType's own: yes, a
//   spawn launched by a carrier with a turret faces the way the turret
//   does (SpawnManagerClass's launch; gamemd: the carrier's body).
// - A building's art IsAnimDelayedBurst= (yes): no, an IsAnimDelayedFire
//   building plays its charge before the first shot of a burst only and
//   fires the rest at once (BuildingClass::Mission_Attack; gamemd charges
//   before every shot). A prism tower charges as before.
// - Randomized animations (delta6anims.h): Read_Anim_List, Read_Anim_Or_List,
//   Pick_Anim and One_Of for the other files' animation lists.

#include "library/delta6.h"
#include "library/delta6anims.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct Promotions
{
	bool HasVeteran = false;
	std::vector<AnimTypeClass *> Veteran; // Promote.VeteranAnimation=
	bool HasElite = false;
	std::vector<AnimTypeClass *> Elite;   // Promote.EliteAnimation=
};

Promotions general;
std::unordered_map<TechnoTypeClass const *, Promotions> promotions;
bool turretFacing = false; // [General] Spawner.UseTurretFacing=
std::unordered_map<BuildingTypeClass const *, bool> delayedBursts; // IsAnimDelayedBurst=
std::unordered_map<TechnoTypeClass const *, bool> turretFacings;

char * Trim(char * text)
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

// A list of animations; `has` set when the key is given.
void Read_Anims(INIClass * ini, char const * section, char const * key, bool & has, std::vector<AnimTypeClass *> & list)
{
	char value[0x400];
	if (!ini->Exists(section, key)) {
		return;
	}
	ini->ReadString(section, key, "", value, sizeof(value));
	has = true;
	list.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
			list.push_back(AnimTypeClass::FindOrAllocate(name));
		}
	}
}

void Read_Promotions(INIClass * ini, char const * section, Promotions & keys)
{
	Read_Anims(ini, section, "Promote.VeteranAnimation", keys.HasVeteran, keys.Veteran);
	Read_Anims(ini, section, "Promote.EliteAnimation", keys.HasElite, keys.Elite);
}

AnimTypeClass * Pick(std::vector<AnimTypeClass *> const & list)
{
	if (list.empty()) {
		return nullptr;
	}
	if (list.size() == 1 || ScenarioClass::Instance == nullptr) {
		return list[0];
	}
	int const index = ScenarioClass::Instance->Random.RandomRanged(0, static_cast<int>(list.size()) - 1);
	return list[static_cast<std::size_t>(index)];
}

} // namespace

bool Read_Anim_List(INIClass * ini, char const * section, char const * key, std::vector<AnimTypeClass *> & list)
{
	// As the one-name keys before: an empty value is not given.
	char value[0x400];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	list.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		char * const name = Trim(word);
		if (*name != '\0' && Platform_Stricmp(name, "none") != 0) {
			list.push_back(AnimTypeClass::FindOrAllocate(name));
		}
	}
	return true;
}

void Read_Anim_Or_List(INIClass * ini, char const * section, char const * key, AnimTypeClass *& one,
	std::vector<AnimTypeClass *> & list)
{
	if (In_Series()) {
		if (Read_Anim_List(ini, section, key, list)) {
			one = list.empty() ? nullptr : list.front();
		}
		return;
	}
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		one = *name == '\0' || Platform_Stricmp(name, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(name);
	}
}

AnimTypeClass * Pick_Anim(std::vector<AnimTypeClass *> const & list)
{
	return Pick(list);
}

AnimTypeClass * One_Of(AnimTypeClass * one, std::vector<AnimTypeClass *> const & list)
{
	return list.size() > 1 ? Pick(list) : one;
}

void Read_Anims_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Promotions(ini, "AudioVisual", general);
	turretFacing = ini->ReadBool("General", "Spawner.UseTurretFacing", turretFacing);
}

void Read_Anims_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (ini->Exists(section, "Promote.VeteranAnimation") || ini->Exists(section, "Promote.EliteAnimation")) {
		Read_Promotions(ini, section, promotions[type]);
	}
	if (ini->Exists(section, "Spawner.UseTurretFacing")) {
		auto const found = turretFacings.find(type);
		turretFacings[type] = ini->ReadBool(section, "Spawner.UseTurretFacing",
			found != turretFacings.end() ? found->second : turretFacing);
	}
}

AnimTypeClass * Promote_Anim_Type(TechnoTypeClass const * type, bool elite)
{
	Promotions const * own = nullptr;
	auto const found = promotions.find(type);
	if (found != promotions.end()) {
		own = &found->second;
	}
	if (elite) {
		if (own != nullptr && own->HasElite) {
			return Pick(own->Elite);
		}
		if (general.HasElite) {
			return Pick(general.Elite);
		}
	}
	if (own != nullptr && own->HasVeteran) {
		return Pick(own->Veteran);
	}
	return Pick(general.Veteran);
}

bool Promote_Anim(TechnoClass * techno, bool elite)
{
	if (!In_Series()) {
		return false;
	}
	if (techno == nullptr) {
		return true;
	}
	AnimTypeClass * const type = Promote_Anim_Type(techno->GetTechnoType(), elite);
	if (type == nullptr) {
		return true;
	}
	CoordStruct buffer;
	CoordStruct const where = *techno->GetCoords(&buffer);
	if (AnimClass * const anim = GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false)) {
		anim->SetOwnerObject(techno);
	}
	return true;
}

unsigned Spawn_Facing(TechnoClass const * owner, unsigned raw)
{
	if (!In_Series() || owner == nullptr || !owner->GetTechnoType()->Turret) {
		return raw;
	}
	auto const found = turretFacings.find(owner->GetTechnoType());
	if (!(found != turretFacings.end() ? found->second : turretFacing)) {
		return raw;
	}
	DirStruct turret;
	return owner->TurretFacing(&turret)->Raw;
}

void Read_Anims_Art(BuildingTypeClass const * type, INIClass * art, char const * image)
{
	if (!In_Series() || type == nullptr || art == nullptr || image == nullptr
		|| !art->Exists(image, "IsAnimDelayedBurst")) {
		return;
	}
	auto const found = delayedBursts.find(type);
	delayedBursts[type] = art->ReadBool(image, "IsAnimDelayedBurst", found != delayedBursts.end() ? found->second : true);
}

bool Burst_Uncharged(BuildingClass const * building)
{
	if (delayedBursts.empty() || !In_Series() || building == nullptr || building->CurrentBurstIndex == 0) {
		return false;
	}
	auto const found = delayedBursts.find(building->Type);
	return found != delayedBursts.end() && !found->second;
}

void Reset_Anims()
{
	general = Promotions{};
	promotions.clear();
	turretFacing = false;
	turretFacings.clear();
	delayedBursts.clear();
}

} // namespace Delta6
} // namespace Library
