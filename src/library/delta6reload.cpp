// Library Delta 6 (Phobos 0.5): reload speed on promotion; delta6.h.
//
// A TechnoType's VeteranAbilities= and EliteAbilities= may list RELOAD and
// EMPTY_RELOAD (gamemd's own parser passes over names it does not know).
// A veteran with RELOAD among its veteran abilities, or an elite with it
// among either list (veteran abilities keep working at elite), has its
// ordinary reload (Reload= and ReloadIncrement=) scaled by VeteranReload=
// ([General]'s, 1.0, and the type's own over it); EMPTY_RELOAD scales the
// empty clip's reload (EmptyReload=, when it is not -1) by
// VeteranEmptyReload= (the type's, else [General]'s, which defaults to
// [General] VeteranReload=). TechnoClass::StartReloading.
//
// Modelled: the scaled frames are truncated toward zero; a multiplier is
// applied once, however many lists name the ability.
//
// Before Delta 6 none of the keys is read and gamemd's rules hold.

#include "library/delta6.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/library.h"
#include "platform/stricmp.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

#include <cstring>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct Keys
{
	bool VeteranReload = false; // RELOAD in VeteranAbilities=
	bool EliteReload = false;   // RELOAD in EliteAbilities=
	bool VeteranEmpty = false;  // EMPTY_RELOAD in VeteranAbilities=
	bool EliteEmpty = false;    // EMPTY_RELOAD in EliteAbilities=
	bool HasReload = false;
	double Reload = 1.0;        // VeteranReload=
	bool HasEmpty = false;
	double Empty = 1.0;         // VeteranEmptyReload=
};

std::unordered_map<TechnoTypeClass const *, Keys> types;
double reloadGeneral = 1.0; // [General] VeteranReload=
bool hasEmptyGeneral = false;
double emptyGeneral = 1.0;  // [General] VeteranEmptyReload= (VeteranReload='s when not given)

// Whether the list key names the ability; `known` when the key is not given.
bool Lists(INIClass * ini, char const * section, char const * key, char const * ability, bool known)
{
	char buffer[512];
	if (ini->ReadString(section, key, "", buffer, sizeof buffer) <= 0) {
		return known;
	}
	for (char * token = std::strtok(buffer, ","); token != nullptr; token = std::strtok(nullptr, ",")) {
		while (*token == ' ' || *token == '\t') {
			++token;
		}
		std::size_t length = std::strlen(token);
		while (length > 0 && (token[length - 1] == ' ' || token[length - 1] == '\t')) {
			token[--length] = '\0';
		}
		if (Platform_Stricmp(token, ability) == 0) {
			return true;
		}
	}
	return false;
}

double Empty_General()
{
	return hasEmptyGeneral ? emptyGeneral : reloadGeneral;
}

} // namespace

void Read_Reload_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	reloadGeneral = ini->ReadDouble("General", "VeteranReload", reloadGeneral);
	if (ini->Exists("General", "VeteranEmptyReload")) {
		emptyGeneral = ini->ReadDouble("General", "VeteranEmptyReload", Empty_General());
		hasEmptyGeneral = true;
	}
}

void Read_Reload_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	auto const found = types.find(type);
	if (found == types.end() && !ini->Exists(section, "VeteranAbilities") && !ini->Exists(section, "EliteAbilities")
		&& !ini->Exists(section, "VeteranReload") && !ini->Exists(section, "VeteranEmptyReload")) {
		return;
	}
	Keys keys = found != types.end() ? found->second : Keys{};
	keys.VeteranReload = Lists(ini, section, "VeteranAbilities", "RELOAD", keys.VeteranReload);
	keys.EliteReload = Lists(ini, section, "EliteAbilities", "RELOAD", keys.EliteReload);
	keys.VeteranEmpty = Lists(ini, section, "VeteranAbilities", "EMPTY_RELOAD", keys.VeteranEmpty);
	keys.EliteEmpty = Lists(ini, section, "EliteAbilities", "EMPTY_RELOAD", keys.EliteEmpty);
	if (ini->Exists(section, "VeteranReload")) {
		keys.Reload = ini->ReadDouble(section, "VeteranReload", keys.HasReload ? keys.Reload : reloadGeneral);
		keys.HasReload = true;
	}
	if (ini->Exists(section, "VeteranEmptyReload")) {
		keys.Empty = ini->ReadDouble(section, "VeteranEmptyReload", keys.HasEmpty ? keys.Empty : Empty_General());
		keys.HasEmpty = true;
	}
	if (!keys.VeteranReload && !keys.EliteReload && !keys.VeteranEmpty && !keys.EliteEmpty) {
		types.erase(type);
		return;
	}
	types[type] = keys;
}

int Reload_Time(TechnoClass const * techno, int frames, bool empty)
{
	if (types.empty() || !In_Series() || techno == nullptr) {
		return frames;
	}
	auto const found = types.find(techno->GetTechnoType());
	if (found == types.end()) {
		return frames;
	}
	Keys const & keys = found->second;
	bool const veteran = techno->Veterancy.IsVeteran();
	bool const elite = techno->Veterancy.IsElite();
	bool applies;
	double multiplier;
	if (empty) {
		applies = (veteran && keys.VeteranEmpty) || (elite && (keys.VeteranEmpty || keys.EliteEmpty));
		multiplier = keys.HasEmpty ? keys.Empty : Empty_General();
	} else {
		applies = (veteran && keys.VeteranReload) || (elite && (keys.VeteranReload || keys.EliteReload));
		multiplier = keys.HasReload ? keys.Reload : reloadGeneral;
	}
	if (!applies) {
		return frames;
	}
	return static_cast<int>(static_cast<double>(frames) * multiplier);
}

void Reset_Reload()
{
	types.clear();
	reloadGeneral = 1.0;
	hasEmptyGeneral = false;
	emptyGeneral = 1.0;
}

} // namespace Delta6
} // namespace Library
