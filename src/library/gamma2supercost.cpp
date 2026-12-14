// Not game functions: library Gamma 2 (Ares 0.2), the superweapons'
// charge/drain, cost, EVA and cameo text keys: SW.ChargeToDrainRatio=,
// SW.Unstoppable=, Money.Amount= (its abort and tip), Money.DrainAmount=,
// Money.DrainDelay=, EVA.Impatient=, EVA.InsufficientFunds=,
// Message.InsufficientFunds=, Message.FirerColor=, Message.Color=,
// Text.Hold=, Text.Ready=, Text.Charging=, Text.Active=, Text.Preparing=,
// and the messages, SW.AnimationVisibility= and SW.Sound= (docs/
// LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/colorscheme.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "library/gamma1.h"
#include "library/gamma6.h"
#include "messagelist/messagelistclass.h"
#include "platform/wprintf.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "sidebar/sidebarclass.h"
#include "super/lightningstorm.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"
#include "text/stricmp.h"
#include "text/stringtable.h"

#include <cctype>
#include <cstdarg>
#include <cstring>
#include <string>
#include <unordered_map>

namespace Library {
namespace Gamma2 {

namespace {

struct CostKeys
{
	double Ratio = 0.0;                              // SW.ChargeToDrainRatio= (0: [General]'s)
	bool Unstoppable = false;                        // SW.Unstoppable=
	int DrainAmount = 0;                             // Money.DrainAmount=
	int DrainDelay = 0;                              // Money.DrainDelay= (frames)
	std::string EvaImpatient;                        // EVA.Impatient=
	std::string EvaFunds = "EVA_InsufficientFunds";  // EVA.InsufficientFunds=
	std::string MessageFunds;                        // Message.InsufficientFunds= (a CSF label)
	bool FirerColor = false;                         // Message.FirerColor=
	std::string MessageColor;                        // Message.Color= (a colour scheme)
	std::string Text[5];                             // Text.Hold=, .Ready=, .Charging=, .Active=, .Preparing=
	std::string Message[5];                          // Message.Detected=, .Ready=, .Launch=, .Activate=, .Abort=
	int Visibility = Affects_Owner | Affects_Allies | Affects_Enemies; // SW.AnimationVisibility=
	bool VisibilityGiven = false;
	int Sound = -1;                                  // SW.Sound= (a sound index)
	bool SoundGiven = false;                         // SW.Sound= given (even a name no sound has)
};
std::unordered_map<std::string, CostKeys> Keys; // by the weapon's ID, upper case

// The frame of each draining weapon's last payment, by house and type.
std::unordered_map<long long, int> Drained;

enum { Hold, Ready, Charging, Active, Preparing };
enum { Detected, Readied, Launch, Activate, Abort };

// The storm launched last, for its Message.Activate= when it strikes.
SuperWeaponTypeClass const * Booked = nullptr;
HouseClass const * BookedBy = nullptr;

std::string Upper(char const * text)
{
	std::string upper(text != nullptr ? text : "");
	for (char & c : upper) {
		c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
	}
	return upper;
}

CostKeys const * Keys_Of(SuperWeaponTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = Keys.find(Upper(type->ID));
	return found != Keys.end() ? &found->second : nullptr;
}

void Read_Line(INIClass * ini, char const * section, char const * key, std::string & line)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof value) > 0) {
		line = value;
	}
}

// "none" says nothing.
void Say(std::string const & line)
{
	if (!line.empty() && Game_stricmp(line.c_str(), "none") != 0) {
		VoxClass::Play(line.c_str(), -1, -1);
	}
}

void Format(WideChar (&out)[0x42], WideChar const * format, ...)
{
	std::va_list args;
	va_start(args, format);
	Platform_Vswprintf(out, 0x42, format, args);
	va_end(args);
}

} // namespace

void Read_Super_Cost_Keys(SuperWeaponTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	CostKeys & keys = Keys[Upper(section)];
	double const ratio = ini->ReadDouble(section, "SW.ChargeToDrainRatio", keys.Ratio);
	if (ratio != 0.0) {
		keys.Ratio = ratio; // "must not be 0"
	}
	keys.Unstoppable = ini->ReadBool(section, "SW.Unstoppable", keys.Unstoppable);
	keys.DrainAmount = ini->ReadInteger(section, "Money.DrainAmount", keys.DrainAmount);
	keys.DrainDelay = ini->ReadInteger(section, "Money.DrainDelay", keys.DrainDelay);
	Read_Line(ini, section, "EVA.Impatient", keys.EvaImpatient);
	Read_Line(ini, section, "EVA.InsufficientFunds", keys.EvaFunds);
	Read_Line(ini, section, "Message.InsufficientFunds", keys.MessageFunds);
	keys.FirerColor = ini->ReadBool(section, "Message.FirerColor", keys.FirerColor);
	Read_Line(ini, section, "Message.Color", keys.MessageColor);
	static char const * const Texts[5] = {"Text.Hold", "Text.Ready", "Text.Charging", "Text.Active", "Text.Preparing"};
	for (int i = 0; i < 5; ++i) {
		Read_Line(ini, section, Texts[i], keys.Text[i]);
	}
	static char const * const Messages[5] = {"Message.Detected", "Message.Ready", "Message.Launch", "Message.Activate",
		"Message.Abort"};
	for (int i = 0; i < 5; ++i) {
		Read_Line(ini, section, Messages[i], keys.Message[i]);
	}
	char value[0x40];
	if (ini->ReadString(section, "SW.AnimationVisibility", "", value, sizeof value) > 0) {
		static char const * const Houses[6] = {"none", "owner", "allies", "team", "enemies", "all"};
		static int const Bits[6] = {0, Affects_Owner, Affects_Allies, Affects_Owner | Affects_Allies, Affects_Enemies,
			Affects_Owner | Affects_Allies | Affects_Enemies};
		int mask = -1;
		for (char * piece = std::strtok(value, ","); piece != nullptr; piece = std::strtok(nullptr, ",")) {
			while (*piece == ' ' || *piece == '\t') {
				++piece;
			}
			char * end = piece + std::strlen(piece);
			while (end > piece && (end[-1] == ' ' || end[-1] == '\t')) {
				*--end = '\0';
			}
			for (int i = 0; i < 6; ++i) {
				if (Game_stricmp(piece, Houses[i]) == 0) {
					mask = (mask == -1 ? 0 : mask) | Bits[i];
				}
			}
		}
		if (mask != -1) {
			keys.Visibility = mask;
			keys.VisibilityGiven = true;
		}
	}
	if (ini->ReadString(section, "SW.Sound", "", value, sizeof value) > 0) {
		keys.Sound = VocClass::FindIndex(value);
		keys.SoundGiven = true;
	}
}

double Drain_Ratio(SuperWeaponTypeClass const * type, double fallback)
{
	CostKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Ratio != 0.0 ? keys->Ratio : fallback;
}

bool Unstoppable(SuperWeaponTypeClass const * type)
{
	CostKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->Unstoppable;
}

void Print_Message(SuperWeaponTypeClass const * type, HouseClass const * firer, char const * label)
{
	CostKeys const * const keys = Keys_Of(type);
	if (keys == nullptr || label == nullptr || label[0] == 0) {
		return;
	}
	int scheme = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3;
	if (keys->FirerColor && firer != nullptr) {
		scheme = firer->ColorSchemeIndex;
	} else if (!keys->MessageColor.empty()) {
		int const named = ColorScheme::FindIndex(keys->MessageColor.c_str(), 0x35);
		if (named >= 0) {
			scheme = named;
		}
	}
	WideChar const * const text = StringTable::LoadString(label, nullptr, nullptr, 0);
	int const timeout = FPU::Ftol(FPU::Chop_Multiply(RulesClass::Instance->MessageDelay, 900.0));
	MessageListClass::Instance.AddMessage(nullptr, 0, text, scheme, 0x4046, timeout, false);
}

bool Cannot_Afford(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr || super->Owner == nullptr) {
		return false;
	}
	int const amount = Gamma1::Money_Amount(super->Type);
	if (amount >= 0 || super->Owner->Available_Money() >= -amount) {
		return false;
	}
	if (super->Owner == HouseClass::CurrentPlayer) {
		Say(keys->EvaFunds);
		Print_Message(super->Type, super->Owner, keys->MessageFunds.c_str());
	}
	return true;
}

void Drain_Money(HouseClass * house, SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr || house == nullptr || keys->DrainAmount == 0) {
		return;
	}
	long long const key = static_cast<long long>(house->ArrayIndex) * 0x10000 + super->Type->ArrayIndex;
	if (!super->Type->UseChargeDrain || super->ChargeDrainState != 2) {
		Drained.erase(key);
		return;
	}
	auto const found = Drained.find(key);
	if (found == Drained.end()) {
		Drained[key] = Unsorted::CurrentFrame; // switched on now
		return;
	}
	if (Unsorted::CurrentFrame - found->second < (keys->DrainDelay > 0 ? keys->DrainDelay : 1)) {
		return;
	}
	found->second = Unsorted::CurrentFrame;
	if (keys->DrainAmount > 0) {
		house->GiveMoney(keys->DrainAmount);
	} else {
		house->TakeMoney(-keys->DrainAmount);
	}
}

WideChar const * Super_Tip(SuperWeaponTypeClass const * type)
{
	if (Keys_Of(type) == nullptr) {
		return nullptr;
	}
	int const amount = Gamma1::Money_Amount(type);
	if (amount >= 0) {
		return nullptr;
	}
	// As a techno's tip: the name and cost, each space a line break; cut to
	// the buffer (0.2p2's "SW tooltip length").
	WideChar (&buffer)[0x42] = SidebarClass::TooltipBuffer;
	Format(buffer, StringTable::LoadString("TXT_MONEY_FORMAT_2", nullptr, nullptr, 0), type->UIName, -amount);
	for (int i = 0; i < 0x42 && buffer[i] != 0; ++i) {
		if (buffer[i] == u' ') {
			buffer[i] = u'\n';
		}
	}
	return buffer;
}

void Impatient(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys != nullptr) {
		Say(keys->EvaImpatient);
	}
}

WideChar const * Readiness_Text(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	// Gamma 6 (0.7): a new kind's Text.Ready= default.
	char const * const kindReady = super != nullptr ? Gamma6::Kind_Ready_Text(super->Type) : nullptr;
	if (keys == nullptr && kindReady == nullptr) {
		return nullptr;
	}
	int which = Preparing;
	if (super->IsSuspended) {
		which = Hold;
	} else if (super->Type->UseChargeDrain) {
		which = super->ChargeDrainState == 2 ? Active
			: super->ChargeDrainState == 1 ? (super->RechargeTimer.GetTimeLeft() != 0 ? Charging : Ready)
			: Preparing;
	} else if (super->IsReady) {
		which = Ready;
	}
	char const * label = keys != nullptr && !keys->Text[which].empty() ? keys->Text[which].c_str() : nullptr;
	if (label == nullptr && which == Ready) {
		label = kindReady;
	}
	return label == nullptr ? nullptr : StringTable::LoadString(label, nullptr, nullptr, 0);
}

void Detected_Messages(BuildingTypeClass const * type, HouseClass const * owner)
{
	if (type == nullptr) {
		return;
	}
	for (int index : {type->SuperWeapon, type->SuperWeapon2}) {
		if (index < 0 || index >= SuperWeaponTypeClass::ArrayCount) {
			continue;
		}
		SuperWeaponTypeClass const * const super = SuperWeaponTypeClass::ArrayItems[index];
		CostKeys const * const keys = Keys_Of(super);
		if (keys != nullptr) {
			Print_Message(super, owner, keys->Message[Detected].c_str());
		}
	}
}

void Ready_Message(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys != nullptr) {
		Print_Message(super->Type, super->Owner, keys->Message[Readied].c_str());
	}
}

bool Abort_Message(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr || keys->Message[Abort].empty()) {
		return false;
	}
	Print_Message(super->Type, super->Owner, keys->Message[Abort].c_str());
	return true;
}

bool Sound_Given(SuperWeaponTypeClass const * type)
{
	CostKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->SoundGiven;
}

void Launched(SuperClass const * super, CellStruct const & cell)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	if (keys == nullptr) {
		return;
	}
	Print_Message(super->Type, super->Owner, keys->Message[Launch].c_str());
	if (keys->Sound != -1) {
		CoordStruct const where{cell.X * 256 + 128, cell.Y * 256 + 128, 0};
		VocClass::PlayAt(keys->Sound, where, nullptr);
	}
	// A storm: activated when it strikes (now, without a deferment).
	if (super->Type->Type == 2) {
		Booked = super->Type;
		BookedBy = super->Owner;
		if (LightningStorm::Deferment <= 0 && LightningStorm::Active) {
			Storm_Activated();
		}
	}
}

void Storm_Activated()
{
	SuperWeaponTypeClass const * const type = Booked;
	HouseClass const * const by = BookedBy;
	Booked = nullptr;
	BookedBy = nullptr;
	CostKeys const * const keys = Keys_Of(type);
	if (keys != nullptr) {
		Print_Message(type, by, keys->Message[Activate].c_str());
	}
}

bool Anim_Visible(SuperClass const * super)
{
	CostKeys const * const keys = super != nullptr ? Keys_Of(super->Type) : nullptr;
	return keys == nullptr || House_Allowed(keys->Visibility, super->Owner, HouseClass::CurrentPlayer);
}

bool Visibility_Given(SuperWeaponTypeClass const * type)
{
	CostKeys const * const keys = Keys_Of(type);
	return keys != nullptr && keys->VisibilityGiven;
}

void Reset_Super_Cost()
{
	Keys.clear();
	Drained.clear();
	Booked = nullptr;
	BookedBy = nullptr;
}

} // namespace Gamma2
} // namespace Library
