// Library Delta 4 (Phobos 0.4): more of Kill Object Automatically
// (docs/LIBRARIES.md "Delta 4"); delta4.h. Delta 3's AutoDeath.Behavior=
// must be given (delta3transports.cpp asks these).
//
// AutoDeath.TechnosExist= (a list of TechnoTypes): the object dies when
// one of them exists (.Any=yes, the default) or all do (.Any=no).
// AutoDeath.TechnosDontExist=: it dies when all of them are gone
// (.Any=no, the default) or one is (.Any=yes). .AllowLimboed= (no):
// technos in limbo (passengers, delivered buildings) count. .Houses=
// (owner): the houses looked at, from the object's own. A techno counts
// while alive. AutoDeath.VanishAnimation=: played where an object that
// vanishes stood (not from limbo). Delta 6 (Phobos 0.5): a list, one
// played at random.

#include "library/delta4.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta6anims.h"
#include "platform/stricmp.h"
#include "runtime/gamenew.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct Exist {
	std::vector<TechnoTypeClass const *> Types;
	bool Any = true;
	bool Limboed = false;
	int Houses = Delta3::HousesOwner;
};

struct Death_Keys {
	Exist Exists;     // AutoDeath.TechnosExist=
	Exist DontExists; // AutoDeath.TechnosDontExist=
	AnimTypeClass * Vanish = nullptr; // AutoDeath.VanishAnimation=
	std::vector<AnimTypeClass *> Vanishes; // Delta 6: as a list, one at random
};

std::unordered_map<TechnoTypeClass const *, Death_Keys> deaths;

Death_Keys const * Keys_Of(TechnoClass const * techno)
{
	if (deaths.empty() || !In_Series() || techno == nullptr) {
		return nullptr;
	}
	auto const found = deaths.find(techno->GetTechnoType());
	return found != deaths.end() ? &found->second : nullptr;
}

bool Present(TechnoClass const * techno, Exist const & keys, TechnoTypeClass const * type)
{
	for (int index = 0; index < TechnoClass::Array.Count; ++index) {
		TechnoClass const * const other = TechnoClass::Array.Items[index];
		if (other == nullptr || other->GetTechnoType() != type || !other->IsAlive || other->Health <= 0) {
			continue;
		}
		if (other->InLimbo && !keys.Limboed) {
			continue;
		}
		if (Delta3::House_Affected(keys.Houses, techno->Owner, other->Owner)) {
			return true;
		}
	}
	return false;
}

// `exist`: the requirement is that the types are there.
bool Met(TechnoClass const * techno, Exist const & keys, bool exist)
{
	if (keys.Types.empty()) {
		return false;
	}
	bool any = false;
	bool all = true;
	for (TechnoTypeClass const * type : keys.Types) {
		bool const satisfied = Present(techno, keys, type) == exist;
		any = any || satisfied;
		all = all && satisfied;
	}
	return keys.Any ? any : all;
}

TechnoTypeClass const * Named(char const * name)
{
	int index = UnitTypeClass::FindIndex(name);
	if (index >= 0) {
		return UnitTypeClass::Array.Items[index];
	}
	index = InfantryTypeClass::FindIndex(name);
	if (index >= 0) {
		return InfantryTypeClass::Array.Items[index];
	}
	index = AircraftTypeClass::FindIndex(name);
	if (index >= 0) {
		return AircraftTypeClass::Array.Items[index];
	}
	index = BuildingTypeClass::FindIndex(name);
	return index >= 0 ? BuildingTypeClass::Array.Items[index] : nullptr;
}

void Read_Types(INIClass * ini, char const * section, char const * key, std::vector<TechnoTypeClass const *> & list)
{
	char value[1024];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	list.clear();
	for (char * name = std::strtok(value, ","); name != nullptr; name = std::strtok(nullptr, ",")) {
		while (*name == ' ' || *name == '\t') {
			++name;
		}
		std::size_t length = std::strlen(name);
		while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '\t')) {
			name[--length] = '\0';
		}
		if (*name == '\0' || Platform_Stricmp(name, "none") == 0) {
			continue;
		}
		if (TechnoTypeClass const * const type = Named(name)) {
			list.push_back(type);
		}
	}
}

void Read_Exist(INIClass * ini, char const * section, char const * base, Exist & keys)
{
	std::string const name(base);
	Read_Types(ini, section, base, keys.Types);
	keys.Any = ini->ReadBool(section, (name + ".Any").c_str(), keys.Any);
	keys.Limboed = ini->ReadBool(section, (name + ".AllowLimboed").c_str(), keys.Limboed);
	char value[128];
	if (ini->ReadString(section, (name + ".Houses").c_str(), "", value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask != -1) {
			keys.Houses = mask;
		}
	}
}

} // namespace

bool Technos_Due(TechnoClass const * techno)
{
	Death_Keys const * const keys = Keys_Of(techno);
	return keys != nullptr && (Met(techno, keys->Exists, true) || Met(techno, keys->DontExists, false));
}

void Vanish_Anim(TechnoClass const * techno)
{
	Death_Keys const * const keys = Keys_Of(techno);
	if (keys == nullptr || keys->Vanish == nullptr || techno->InLimbo) {
		return;
	}
	CoordStruct buffer;
	CoordStruct const where = *techno->GetCoords(&buffer);
	GameNew<AnimClass>(Delta6::One_Of(keys->Vanish, keys->Vanishes), where, 0, 1, 0x600u, 0, false);
}

void Read_Death_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"AutoDeath.TechnosExist", "AutoDeath.TechnosExist.Any",
		"AutoDeath.TechnosExist.AllowLimboed", "AutoDeath.TechnosExist.Houses", "AutoDeath.TechnosDontExist",
		"AutoDeath.TechnosDontExist.Any", "AutoDeath.TechnosDontExist.AllowLimboed", "AutoDeath.TechnosDontExist.Houses",
		"AutoDeath.VanishAnimation"};
	bool any = deaths.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	bool const fresh = deaths.count(type) == 0;
	Death_Keys & keys = deaths[type];
	if (fresh) {
		keys.DontExists.Any = false;
	}
	Read_Exist(ini, section, "AutoDeath.TechnosExist", keys.Exists);
	Read_Exist(ini, section, "AutoDeath.TechnosDontExist", keys.DontExists);
	// Delta 6 (Phobos 0.5): a list, one played at random.
	Delta6::Read_Anim_Or_List(ini, section, "AutoDeath.VanishAnimation", keys.Vanish, keys.Vanishes);
}

void Reset_Death()
{
	deaths.clear();
}

} // namespace Delta4
} // namespace Library
