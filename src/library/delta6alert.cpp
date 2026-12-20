// Library Delta 6 (Phobos 0.5): an alert when the player's technos take
// damage; delta6.h.
//
// - [AudioVisual] CombatAlert= (no) switches it on. A techno of the player
//   at this computer that takes damage (TechnoClass::ReceiveDamage: some
//   damage, not a heal, and it lives on) raises a radar event at its cell
//   (gamemd's combat kind, 0, whose events close together are one) and
//   may say so, unless:
//   - its type's CombatAlert= is no ([AudioVisual] CombatAlert.Default=
//     when not given; neither: no for an Insignificant= or Spawned= type,
//     yes for the rest);
//   - it is a building and [AudioVisual] CombatAlert.IgnoreBuilding= is
//     yes (the default), unless its type's CombatAlert.NotBuilding= is yes;
//   - [AudioVisual] CombatAlert.SuppressIfInScreen= (yes) and its centre is
//     in the tactical view (modelled: the view's rectangle);
//   - fewer than [AudioVisual] CombatAlert.Interval= (150) frames have
//     passed since the last alert (one clock for the player, modelled);
//   - [AudioVisual] CombatAlert.SuppressIfAllyDamage= (yes) and the firing
//     house (the attacker's owner, else the attacking house) is an ally,
//     its own house too (modelled);
//   - the warhead's CombatAlert.Suppress= is yes; not given, it is when
//     the warhead is not malicious (Ares' Malicious=no, Gamma 2's, with an
//     Ares series chosen) or Nonprovocative= (Delta 4's).
// - The sound, with [AudioVisual] CombatAlert.MakeAVoice= (yes): the first
//   of the type's feedback voice (VoiceFeedback=), its attack voice
//   (VoiceAttack=) and the EVA's CombatAlert.EVA= (EVA_UnitsInCombat)
//   that the type allows (CombatAlert.UseFeedbackVoice=, .UseAttackVoice=,
//   .UseEVA=; [AudioVisual]'s when not given, all yes) and has; a voice of
//   a list by the frame's number (modelled: no random number is drawn, so
//   the alert, which runs on one computer only, cannot change the game's).

#include "library/delta6.h"

#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta4.h"
#include "library/gamma2.h"
#include "radar/radareventclass.h"
#include "tactical/tacticalclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

#include <string>
#include <unordered_map>

namespace Library {
namespace Delta6 {

namespace {

struct AlertKeys
{
	int Alert = -1;        // CombatAlert= (-1: not given)
	bool NotBuilding = false; // CombatAlert.NotBuilding=
	int Feedback = -1;     // CombatAlert.UseFeedbackVoice= (-1: [AudioVisual]'s)
	int Attack = -1;       // CombatAlert.UseAttackVoice=
	int Eva = -1;          // CombatAlert.UseEVA=
	std::string EvaName = "EVA_UnitsInCombat"; // CombatAlert.EVA=
};

struct Settings
{
	bool On = false;              // CombatAlert=
	int Default = -1;             // CombatAlert.Default= (-1: empty)
	bool IgnoreBuilding = true;   // CombatAlert.IgnoreBuilding=
	bool SuppressInScreen = true; // CombatAlert.SuppressIfInScreen=
	int Interval = 150;           // CombatAlert.Interval=
	bool SuppressAlly = true;     // CombatAlert.SuppressIfAllyDamage=
	bool Voice = true;            // CombatAlert.MakeAVoice=
	bool Feedback = true;         // CombatAlert.UseFeedbackVoice=
	bool Attack = true;           // CombatAlert.UseAttackVoice=
	bool Eva = true;              // CombatAlert.UseEVA=
};

Settings settings;
std::unordered_map<TechnoTypeClass const *, AlertKeys> alerts;
std::unordered_map<WarheadTypeClass const *, bool> suppressed; // CombatAlert.Suppress=
int lastAlert = -1; // the frame of the last alert (-1: none yet)

int Read_Tri(INIClass * ini, char const * section, char const * key, int value)
{
	return ini->Exists(section, key) ? (ini->ReadBool(section, key, value == 1) ? 1 : 0) : value;
}

bool Allows(int own, bool general)
{
	return own != -1 ? own == 1 : general;
}

bool In_View(TechnoClass const * techno)
{
	TacticalClass const * const tactical = TacticalClass::Instance;
	if (tactical == nullptr) {
		return false;
	}
	CoordStruct centre;
	techno->GetCenterCoords(&centre);
	Point2D client;
	tactical->CoordsToClient(&centre, &client);
	return client.X >= 0 && client.Y >= 0 && client.X < DSurface::ViewBounds.Width
		&& client.Y < DSurface::ViewBounds.Height;
}

bool Warhead_Suppresses(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr) {
		return false;
	}
	auto const found = suppressed.find(warhead);
	if (found != suppressed.end()) {
		return found->second;
	}
	return !Gamma2::Malicious(warhead) || Delta4::Nonprovocative(warhead);
}

} // namespace

void Read_Alert_Rules(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	char const * const section = "AudioVisual";
	settings.On = ini->ReadBool(section, "CombatAlert", settings.On);
	settings.Default = Read_Tri(ini, section, "CombatAlert.Default", settings.Default);
	settings.IgnoreBuilding = ini->ReadBool(section, "CombatAlert.IgnoreBuilding", settings.IgnoreBuilding);
	settings.SuppressInScreen = ini->ReadBool(section, "CombatAlert.SuppressIfInScreen", settings.SuppressInScreen);
	settings.Interval = ini->ReadInteger(section, "CombatAlert.Interval", settings.Interval);
	settings.SuppressAlly = ini->ReadBool(section, "CombatAlert.SuppressIfAllyDamage", settings.SuppressAlly);
	settings.Voice = ini->ReadBool(section, "CombatAlert.MakeAVoice", settings.Voice);
	settings.Feedback = ini->ReadBool(section, "CombatAlert.UseFeedbackVoice", settings.Feedback);
	settings.Attack = ini->ReadBool(section, "CombatAlert.UseAttackVoice", settings.Attack);
	settings.Eva = ini->ReadBool(section, "CombatAlert.UseEVA", settings.Eva);
}

void Read_Alert_Techno(TechnoTypeClass * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"CombatAlert", "CombatAlert.NotBuilding", "CombatAlert.UseFeedbackVoice",
		"CombatAlert.UseAttackVoice", "CombatAlert.UseEVA", "CombatAlert.EVA"};
	bool any = alerts.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	AlertKeys & keys = alerts[type];
	keys.Alert = Read_Tri(ini, section, "CombatAlert", keys.Alert);
	keys.NotBuilding = ini->ReadBool(section, "CombatAlert.NotBuilding", keys.NotBuilding);
	keys.Feedback = Read_Tri(ini, section, "CombatAlert.UseFeedbackVoice", keys.Feedback);
	keys.Attack = Read_Tri(ini, section, "CombatAlert.UseAttackVoice", keys.Attack);
	keys.Eva = Read_Tri(ini, section, "CombatAlert.UseEVA", keys.Eva);
	char name[0x40];
	if (ini->ReadString(section, "CombatAlert.EVA", "", name, sizeof(name)) > 0) {
		keys.EvaName = name;
	}
}

void Read_Alert_Warhead(WarheadTypeClass * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr || !ini->Exists(warhead->ID, "CombatAlert.Suppress")) {
		return;
	}
	suppressed[warhead] = ini->ReadBool(warhead->ID, "CombatAlert.Suppress", false);
}

int Combat_Alert(TechnoClass * techno, WarheadTypeClass const * warhead, ObjectClass const * attacker,
	HouseClass const * attackingHouse)
{
	if (!In_Series() || !settings.On || techno == nullptr || techno->Owner == nullptr
		|| techno->Owner != HouseClass::CurrentPlayer) {
		return 0;
	}
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (type == nullptr) {
		return 0;
	}
	auto const found = alerts.find(type);
	AlertKeys const * const keys = found != alerts.end() ? &found->second : nullptr;
	int const own = keys != nullptr ? keys->Alert : -1;
	bool const alert = own != -1 ? own == 1
		: settings.Default != -1 ? settings.Default == 1
								 : !(type->Insignificant || type->Spawned);
	if (!alert) {
		return 0;
	}
	if (settings.IgnoreBuilding && techno->WhatAmI() == AbstractType::Building
		&& !(keys != nullptr && keys->NotBuilding)) {
		return 0;
	}
	int const now = Unsorted::CurrentFrame;
	if (lastAlert >= 0 && now - lastAlert < settings.Interval && now >= lastAlert) {
		return 0;
	}
	if (settings.SuppressAlly) {
		HouseClass const * house = attackingHouse;
		if (attacker != nullptr && (attacker->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
			HouseClass const * const owner = static_cast<TechnoClass const *>(attacker)->Owner;
			house = owner != nullptr ? owner : house;
		}
		if (house != nullptr && techno->Owner->IsAlliedWith(house)) {
			return 0;
		}
	}
	if (Warhead_Suppresses(warhead)) {
		return 0;
	}
	if (settings.SuppressInScreen && In_View(techno)) {
		return 0;
	}
	lastAlert = now;
	CellStruct cell;
	techno->GetMapCoords(&cell);
	RadarEventClass::Create(0, cell);
	if (!settings.Voice) {
		return 1;
	}
	CoordStruct where;
	techno->GetCoords(&where);
	if (Allows(keys != nullptr ? keys->Feedback : -1, settings.Feedback) && type->VoiceFeedback.Count > 0) {
		VocClass::PlayAt(type->VoiceFeedback.Items[static_cast<unsigned>(now) % static_cast<unsigned>(type->VoiceFeedback.Count)],
			where);
		return 2;
	}
	if (Allows(keys != nullptr ? keys->Attack : -1, settings.Attack) && type->VoiceAttack.Count > 0) {
		VocClass::PlayAt(type->VoiceAttack.Items[static_cast<unsigned>(now) % static_cast<unsigned>(type->VoiceAttack.Count)],
			where);
		return 3;
	}
	if (Allows(keys != nullptr ? keys->Eva : -1, settings.Eva)) {
		VoxClass::Play(keys != nullptr ? keys->EvaName.c_str() : "EVA_UnitsInCombat");
		return 4;
	}
	return 1;
}

void Reset_Alert()
{
	settings = Settings{};
	alerts.clear();
	suppressed.clear();
	lastAlert = -1;
}

} // namespace Delta6
} // namespace Library
