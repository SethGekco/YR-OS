// Library Gamma 8 (Ares 0.C): bounty (new/bounty), SlamSound
// (new/buildings/buidlingslam), RandomCrateMoney (new/crates),
// FactoryPlant.Multiplier (new/factoryplant), UnitLost.Suppress
// (new/warheads/unitlost); gamma8.h.

#include "library/gamma8.h"

#include "library/gamma11.h"
#include "library/gamma7.h"

#include "audio/vocclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Gamma8 {

namespace {

struct BountyKeys
{
	bool Hunter = false;   // Bounty=
	int Display = -1;      // Bounty.Display= (-1: BountyDisplay)
	int Values[3] = {};    // Bounty.RookieValue=, .VeteranValue=, .EliteValue=
};

std::unordered_map<TechnoTypeClass const *, BountyKeys> Bounties;
std::vector<std::string> Enablers;  // [General] BountyEnablers=
bool Display_Default = false;       // [AudioVisual] BountyDisplay=
std::unordered_map<TechnoTypeClass const *, int> Slams;          // SlamSound=
std::unordered_map<TechnoTypeClass const *, double> Multipliers; // FactoryPlant.Multiplier=
int Money_Spread = 900;             // [CrateRules] RandomCrateMoney=
std::unordered_set<WarheadTypeClass const *> Silent; // UnitLost.Suppress=yes

// The last death FootClass::ReceiveDamage saw: whom, by what, when.
FootClass const * Last_Victim = nullptr;
WarheadTypeClass const * Last_Warhead = nullptr;
int Last_Frame = -1;

int Rank(TechnoClass const * techno)
{
	if (techno->Veterancy.IsElite()) {
		return 2;
	}
	return techno->Veterancy.IsVeteran() ? 1 : 0;
}

bool Enabled(HouseClass * house)
{
	if (Enablers.empty()) {
		return true;
	}
	for (std::string const & name : Enablers) {
		int const index = BuildingTypeClass::FindIndex(name.c_str());
		if (index >= 0 && house->OwnedBuildingTypes.GetItemCount(index) > 0) {
			return true;
		}
	}
	return false;
}

void Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x400];
	ini->ReadString(section, key, "", value, sizeof(value));
	names.clear();
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		if (length != 0 && Game_stricmp(piece, "none") != 0) {
			names.emplace_back(piece);
		}
	}
}

} // namespace

void Read_Economy_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const Ranks[3] = {"Bounty.RookieValue", "Bounty.VeteranValue", "Bounty.EliteValue"};
	bool any = ini->Exists(section, "Bounty") || ini->Exists(section, "Bounty.Display")
		|| ini->Exists(section, "Bounty.Value");
	for (char const * key : Ranks) {
		any = any || ini->Exists(section, key);
	}
	if (any) {
		BountyKeys & keys = Bounties[type];
		keys.Hunter = ini->ReadBool(section, "Bounty", keys.Hunter);
		if (ini->Exists(section, "Bounty.Display")) {
			keys.Display = ini->ReadBool(section, "Bounty.Display", false) ? 1 : 0;
		}
		if (ini->Exists(section, "Bounty.Value")) {
			// Given, it sets the three (an earlier INI's too).
			int const value = ini->ReadInteger(section, "Bounty.Value", 0);
			std::fill(std::begin(keys.Values), std::end(keys.Values), value);
		}
		for (int rank = 0; rank < 3; ++rank) {
			keys.Values[rank] = ini->ReadInteger(section, Ranks[rank], keys.Values[rank]);
		}
	}
	if (ini->Exists(section, "SlamSound")) {
		char value[0x40];
		ini->ReadString(section, "SlamSound", "", value, sizeof(value));
		Slams[type] = value[0] != '\0' && Game_stricmp(value, "none") != 0 ? VocClass::FindIndex(value) : -1;
	}
	if (ini->Exists(section, "FactoryPlant.Multiplier")) {
		Multipliers[type] = ini->ReadDouble(section, "FactoryPlant.Multiplier", 1.0);
	}
}

void Read_Economy_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "UnitLost.Suppress")) {
		return;
	}
	if (ini->ReadBool(warhead->ID, "UnitLost.Suppress", false)) {
		Silent.insert(warhead);
	} else {
		Silent.erase(warhead);
	}
}

void Read_Economy_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Names(ini, "General", "BountyEnablers", Enablers);
	Display_Default = ini->ReadBool("AudioVisual", "BountyDisplay", Display_Default);
	Money_Spread = std::max(0, ini->ReadInteger("CrateRules", "RandomCrateMoney", Money_Spread));
}

void Give_Bounty(TechnoClass * victim, TechnoClass * destroyer)
{
	if (!In_Series() || victim == nullptr || destroyer == nullptr) {
		return;
	}
	HouseClass * const earner = destroyer->Owner;
	if (earner == nullptr || victim->Owner == nullptr || earner->IsAlliedWith(victim->Owner)) {
		return;
	}
	// Gamma 11 (Ares 2.0): the victim's country's GivesBounty=.
	if (!Gamma11::Gives_Bounty(victim)) {
		return;
	}
	auto const hunter = Bounties.find(destroyer->GetTechnoType());
	if (hunter == Bounties.end() || !hunter->second.Hunter || !Enabled(earner)) {
		return;
	}
	auto const prey = Bounties.find(victim->GetTechnoType());
	int const value = prey != Bounties.end() ? prey->second.Values[Rank(victim)] : 0;
	if (value == 0) {
		return;
	}
	if (value > 0) {
		earner->GiveMoney(value);
	} else {
		earner->TakeMoney(-value);
	}
	bool const shown = hunter->second.Display < 0 ? Display_Default : hunter->second.Display != 0;
	if (shown) {
		CoordStruct where;
		victim->GetCoords(&where);
		Gamma7::Add_Cash_Text(where.X, where.Y, where.Z, value);
	}
}

int Slam_Sound(TechnoClass const * building, int stock)
{
	if (!In_Series() || building == nullptr) {
		return stock;
	}
	auto const found = Slams.find(building->GetTechnoType());
	return found != Slams.end() ? found->second : stock;
}

int Crate_Money_Spread(int stock)
{
	return In_Series() ? Money_Spread : stock;
}

double Plant_Bonus(TechnoTypeClass const * type, double bonus)
{
	if (!In_Series() || type == nullptr) {
		return bonus;
	}
	auto const found = Multipliers.find(type);
	if (found == Multipliers.end() || found->second == 1.0) {
		return bonus;
	}
	return 1.0 - (1.0 - bonus) * found->second;
}

void Killed_By(FootClass const * victim, WarheadTypeClass const * warhead)
{
	if (!In_Series()) {
		return;
	}
	Last_Victim = victim;
	Last_Warhead = warhead;
	Last_Frame = Unsorted::CurrentFrame;
}

bool Unit_Lost_Suppressed(FootClass const * victim)
{
	return In_Series() && victim != nullptr && victim == Last_Victim && Last_Frame == Unsorted::CurrentFrame
		&& Last_Warhead != nullptr && Silent.count(Last_Warhead) != 0;
}

void Reset_Economy()
{
	Bounties.clear();
	Enablers.clear();
	Display_Default = false;
	Slams.clear();
	Multipliers.clear();
	Money_Spread = 900;
	Silent.clear();
	Last_Victim = nullptr;
	Last_Warhead = nullptr;
	Last_Frame = -1;
}

} // namespace Gamma8
} // namespace Library
