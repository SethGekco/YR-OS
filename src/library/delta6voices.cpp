// Library Delta 6 (Phobos 0.5): "Multi VoiceAttack" (the notes' "Units can
// customize the attack voice that plays when using more weapons");
// delta6.h.
//
// gamemd's TechnoClass::VoiceAttack picks VoicePrimaryWeaponAttack= for
// the first weapon and VoiceSecondaryWeaponAttack= for any other (their
// Elite forms for an elite), else a VoiceAttack= one. From Delta 6
// [TechnoType] VoiceWeaponNAttack= is the voice for weapon N (the WeaponN=
// of a multi-weapon type, Weapon1= the first) and VoiceEliteWeaponNAttack=
// an elite's (default VoiceWeaponNAttack=), ahead of the Primary and
// Secondary ones; an IFV's repair voice still goes first.
//
// Modelled: N counts from 1 (the notes' "Weapon1"), the keys read up to
// the type's WeaponCount= (at least 2); as gamemd's voice keys, a name no
// sound has is not given.

#include "library/delta6.h"

#include "audio/vocclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstdio>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta6 {

namespace {

struct Voices
{
	std::vector<int> Rookie; // VoiceWeaponNAttack= (index N - 1; -1 none)
	std::vector<int> Elite;  // VoiceEliteWeaponNAttack=
};

std::unordered_map<TechnoTypeClass const *, Voices> types;

int Read_Voice(INIClass * ini, char const * section, char const * key, int current)
{
	char name[0x80];
	if (ini->ReadString(section, key, "", name, sizeof(name)) != 0) {
		int const index = VocClass::FindIndex(name);
		if (index != -1) {
			return index;
		}
	}
	return current;
}

} // namespace

void Read_Voices_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	int const count = type->WeaponCount > 2 ? type->WeaponCount : 2;
	Voices found;
	auto const known = types.find(type);
	if (known != types.end()) {
		found = known->second;
	}
	found.Rookie.resize(static_cast<std::size_t>(count), -1);
	found.Elite.resize(static_cast<std::size_t>(count), -1);
	bool any = known != types.end();
	for (int n = 1; n <= count; ++n) {
		char key[0x40];
		std::snprintf(key, sizeof(key), "VoiceWeapon%dAttack", n);
		int & rookie = found.Rookie[static_cast<std::size_t>(n - 1)];
		rookie = Read_Voice(ini, section, key, rookie);
		std::snprintf(key, sizeof(key), "VoiceEliteWeapon%dAttack", n);
		int & elite = found.Elite[static_cast<std::size_t>(n - 1)];
		elite = Read_Voice(ini, section, key, elite);
		any = any || rookie != -1 || elite != -1;
	}
	if (any) {
		types[type] = found;
	}
}

bool Weapon_Attack_Voice(TechnoClass const * techno, int weaponIndex, bool elite, int * voice)
{
	if (types.empty() || !In_Series() || techno == nullptr || weaponIndex < 0) {
		return false;
	}
	auto const found = types.find(techno->GetTechnoType());
	if (found == types.end() || weaponIndex >= static_cast<int>(found->second.Rookie.size())) {
		return false;
	}
	std::size_t const at = static_cast<std::size_t>(weaponIndex);
	int const chosen = elite && found->second.Elite[at] != -1 ? found->second.Elite[at] : found->second.Rookie[at];
	if (chosen == -1) {
		return false;
	}
	*voice = chosen;
	return true;
}

void Reset_Voices()
{
	types.clear();
}

} // namespace Delta6
} // namespace Library
