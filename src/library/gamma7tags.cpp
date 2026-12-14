// Library Gamma 7 (Ares 0.9 and 0.A): small tags; gamma7.h. [Warhead]
// KillDriver.Owner= (new/killingdrivers), [General] Message.SilosNeeded=
// (new/tiberium/storage), [BuildingType] LostEvaEvent=, Message.Capture=,
// Message.Lost= (new/techstructures), [TechnoType] Passengers.Allowed=,
// Passengers.Disallowed= (new/passengers), uimd.ini's [UISettings]
// QuickExit= (ui-features/exit).

#include "library/gamma7.h"

#include "buildingtype/buildingtypeclass.h"
#include "file/ccfileclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "messagelist/messagelistclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <cctype>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<WarheadTypeClass const *, int> DriverOwner; // KillDriver.Owner=: 1, 2, 3

struct TechKeys
{
	std::string LostEva; // LostEvaEvent=: empty for EVA_TechBuildingLost
	std::string Capture; // Message.Capture=
	std::string Lost;    // Message.Lost=
};

std::unordered_map<TechnoTypeClass const *, TechKeys> Tech;

struct PassengerKeys
{
	std::vector<std::string> Allowed;    // Passengers.Allowed=, upper case
	std::vector<std::string> Disallowed; // Passengers.Disallowed=, upper case
};

std::unordered_map<TechnoTypeClass const *, PassengerKeys> Riders;

std::string SilosLabel; // Message.SilosNeeded=
bool QuickExit = false;  // [UISettings] QuickExit=
bool UIRead = false;

std::string Upper(char const * text)
{
	std::string upper = text != nullptr ? text : "";
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

// A comma list's names in upper case (blanks trimmed; "none" and empty
// pieces left out).
std::vector<std::string> Names(char * value)
{
	std::vector<std::string> names;
	for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
		while (*piece == ' ' || *piece == '\t') {
			++piece;
		}
		std::size_t length = std::strlen(piece);
		while (length > 0 && (piece[length - 1] == ' ' || piece[length - 1] == '\t')) {
			piece[--length] = '\0';
		}
		if (length != 0 && Game_stricmp(piece, "none") != 0) {
			names.push_back(Upper(piece));
		}
	}
	return names;
}

bool Holds(std::vector<std::string> const & names, std::string const & name)
{
	for (std::string const & entry : names) {
		if (entry == name) {
			return true;
		}
	}
	return false;
}

// Prints a CSF label's text in the player's colour (nothing for an empty
// label or text).
void Print_Label(std::string const & label)
{
	if (label.empty()) {
		return;
	}
	WideChar const * const text = StringTable::LoadString(label.c_str(), nullptr, nullptr, 0);
	if (text == nullptr || text[0] == 0) {
		return;
	}
	int const scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3;
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
}

} // namespace

void Read_Tag_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	AbstractType const kind = type->WhatAmI();
	char value[0x200];
	if (kind == AbstractType::BuildingType) {
		TechKeys keys;
		auto const found = Tech.find(type);
		bool const had = found != Tech.end();
		if (had) {
			keys = found->second;
		}
		if (ini->ReadString(section, "LostEvaEvent", "", value, sizeof value) != 0) {
			keys.LostEva = value;
		}
		if (ini->ReadString(section, "Message.Capture", "", value, sizeof value) != 0) {
			keys.Capture = value;
		}
		if (ini->ReadString(section, "Message.Lost", "", value, sizeof value) != 0) {
			keys.Lost = value;
		}
		if (had || !keys.LostEva.empty() || !keys.Capture.empty() || !keys.Lost.empty()) {
			Tech[type] = keys;
		}
	}
	// Gamma 11 (Ares 2.0): any techno type.
	if (kind == AbstractType::UnitType || kind == AbstractType::AircraftType || Gamma11::In_Series()) {
		bool const allowed = ini->Exists(section, "Passengers.Allowed");
		bool const disallowed = ini->Exists(section, "Passengers.Disallowed");
		if (allowed || disallowed) {
			PassengerKeys & keys = Riders[type];
			if (allowed) {
				ini->ReadString(section, "Passengers.Allowed", "", value, sizeof value);
				keys.Allowed = Names(value);
			}
			if (disallowed) {
				ini->ReadString(section, "Passengers.Disallowed", "", value, sizeof value);
				keys.Disallowed = Names(value);
			}
		}
	}
}

void Read_Tag_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char value[0x40];
	if (ini->ReadString(warhead->ID, "KillDriver.Owner", "", value, sizeof value) != 0) {
		int const kind = Game_stricmp(value, "neutral") == 0 ? 1
			: Game_stricmp(value, "special") == 0 ? 2
			: Game_stricmp(value, "civilian") == 0 ? 3
			: 0;
		if (kind != 0) {
			DriverOwner[warhead] = kind;
		}
	}
}

void Read_Tag_General(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char value[0x40];
	// A blank value leaves the label (the documentation: it cannot be unset).
	if (ini->ReadString("General", "Message.SilosNeeded", "", value, sizeof value) != 0) {
		SilosLabel = value;
	}
}

int Driver_Owner_Kind(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warhead == nullptr || DriverOwner.empty()) {
		return 2;
	}
	auto const found = DriverOwner.find(warhead);
	return found != DriverOwner.end() ? found->second : 2;
}

HouseClass * Driver_Owner(WarheadTypeClass const * warhead, HouseClass * special)
{
	int const kind = Driver_Owner_Kind(warhead);
	return kind == 2 ? special : Gamma1::Delivery_Owner(kind, special);
}

void Silos_Message()
{
	if (In_Series()) {
		Print_Label(SilosLabel);
	}
}

char const * Silos_Label()
{
	return In_Series() ? SilosLabel.c_str() : "";
}

char const * Lost_Eva(BuildingTypeClass const * type, char const * fallback)
{
	if (!In_Series() || type == nullptr || Tech.empty()) {
		return fallback;
	}
	auto const found = Tech.find(type);
	return found != Tech.end() && !found->second.LostEva.empty() ? found->second.LostEva.c_str() : fallback;
}

char const * Tech_Label(BuildingTypeClass const * type, bool captured)
{
	if (!In_Series() || type == nullptr || Tech.empty()) {
		return "";
	}
	auto const found = Tech.find(type);
	if (found == Tech.end()) {
		return "";
	}
	return captured ? found->second.Capture.c_str() : found->second.Lost.c_str();
}

void Tech_Messages(BuildingTypeClass const * type, HouseClass * loser, HouseClass * taker)
{
	if (!In_Series() || type == nullptr) {
		return;
	}
	if (loser != nullptr && loser->IsControlledByCurrentPlayer()) {
		Print_Label(Tech_Label(type, false));
	}
	if (taker != nullptr && taker->IsControlledByCurrentPlayer()) {
		Print_Label(Tech_Label(type, true));
	}
}

bool Passenger_Allowed(TechnoTypeClass const * transport, TechnoClass const * passenger)
{
	if (!In_Series() || transport == nullptr || passenger == nullptr || Riders.empty()) {
		return true;
	}
	auto const found = Riders.find(transport);
	if (found == Riders.end()) {
		return true;
	}
	std::string const name = Upper(passenger->GetTechnoType()->ID);
	if (!found->second.Allowed.empty() && !Holds(found->second.Allowed, name)) {
		return false;
	}
	return !Holds(found->second.Disallowed, name);
}

void Read_UI_Settings(INIClass * ui)
{
	UIRead = true;
	QuickExit = ui != nullptr && ui->ReadBool("UISettings", "QuickExit", false);
}

bool Quick_Exit()
{
	if (!In_Series()) {
		return false;
	}
	if (!UIRead) {
		CCINIClass ui;
		CCFileClass file("UIMD.INI");
		if (file.Exists(false)) {
			ui.ReadCCFile(&file, false, false);
		}
		Read_UI_Settings(&ui);
	}
	return QuickExit;
}

void Reset_Tags()
{
	DriverOwner.clear();
	Tech.clear();
	Riders.clear();
	SilosLabel.clear();
	QuickExit = false;
	UIRead = false;
}

} // namespace Gamma7
} // namespace Library
