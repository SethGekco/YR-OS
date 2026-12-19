// Library Delta 4 (Phobos 0.4 to 0.4.0.1): attached effects (docs/LIBRARIES.md
// "Delta 4"); delta4.h.
//
// [AttachEffectTypes] lists the types; a type's section:
// - Duration= frames (negative for ever; 0: never attached), Cumulative=
//   with Cumulative.MaxCount= (-1: no limit; at the limit the instance with
//   the least time left starts over instead), Powered= (inactive while the
//   object is deactivated, under EMP or, a building, not working), Groups=.
// - DiscardOn= entry (leaving the map: TechnoClass::Limbo), move, stationary
//   (not buildings), drain (drained), inrange, outofrange (from the current
//   target, by the weapon for it or DiscardOn.RangeOverride= cells), firing
//   (TechnoClass::Fire, spawner and drain weapons too).
// - PenetratesIronCurtain= (no), PenetratesForceShield= (that by default):
//   else not attached by a warhead to an invulnerable object.
// - Animation= looped while the effect lasts (hidden in limbo or cloaked),
//   Animation.ResetOnReapply=, Animation.OfflineAction= (Hides) and
//   Animation.TemporalAction= (None): None, Hides, Temporal, Paused or
//   PausedTemporal; Animation.UseInvokerAsOwner= (the attacker's house and
//   the attacker as its invoker), Animation.HideIfAttachedWith=;
//   CumulativeAnimations= for a cumulative type: one animation, picked by
//   the number of instances (the last for more), kept by the instance with
//   the most time left; CumulativeAnimations.RestartOnChange= (yes; else
//   at the same share of its length).
// - ExpireWeapon= with ExpireWeapon.TriggerOn= (expire; remove, death,
//   discard, all, none) and ExpireWeapon.CumulativeOnlyOnce=: detonated at
//   the object (Delta 3's Detonate_At, the object the firer; at its death
//   none).
// - Tint.Color=, Tint.Intensity=, Tint.VisibleToHouses= (delta4tint.cpp).
// - FirepowerMultiplier=, ArmorMultiplier= (.AllowWarheads=,
//   .DisallowWarheads=), SpeedMultiplier=, ROFMultiplier=
//   (.ApplyOnCurrentTimer=, yes: the running reload timer's time left too):
//   multiplied in with Gamma 4's (Effect_Firepower, Effect_Speed,
//   Effect_Rof; Attached_Armor at the two armour divisions).
// - Cloakable=, ForceDecloak= (uncloaked, and kept from cloaking).
// - WeaponRange.Multiplier=, WeaponRange.ExtraRange= (cells, after every
//   multiplier), .AllowWeapons=, .DisallowWeapons= (TechnoClass::
//   GetWeaponRange); a passenger of an OpenTopped.UseTransportRangeModifiers
//   transport takes the transport's.
// - Crit.Multiplier=, Crit.ExtraChance=, .AllowWarheads=, .DisallowWarheads=
//   (Delta 3's critical hit roll, the firer's).
// - RevengeWeapon=, RevengeWeapon.AffectsHouses= (delta4revenge.cpp).
// - ReflectDamage= with .Warhead= ([CombatDamage] C4Warhead), .Detonate=,
//   .Multiplier=, .AffectsHouses=: the damage taken dealt back to the
//   attacker (TechnoClass::ReceiveDamage), never reflected again; a
//   warhead's SuppressReflectDamage= (.Types=) stops it.
// - DisableWeapons=: no weapon fires (TechnoClass::GetFireError, after
//   the weapon is found: 0.4.0.1's fix leaves weaponless objects alone);
//   OpenTopped.CheckTransportDisableWeapons= on the transport holds its
//   passengers too.
// A TechnoType's AttachEffect.AttachTypes= (.DurationOverrides=, .Delays=
// (0; negative: not again), .InitialDelays= (0), .RecreationDelays= (-1:
// not after a removal or discard)): kept on its objects; the initial and
// recreation delays wait while a DiscardOn= condition holds, and none is
// made while one does. A warhead's AttachEffect.AttachTypes=
// (.DurationOverrides=, .CumulativeRefreshAll=, .CumulativeRefreshAll.OnAttach=,
// .CumulativeRefreshSameSourceOnly= yes), .RemoveTypes=, .RemoveGroups=
// (.CumulativeRemoveMinCounts=, .CumulativeRemoveMaxCounts=; the groups
// counted after the types), removed first, then attached, on each techno
// its other Phobos keys reach (Delta 2's Detonated). A weapon's
// AttachEffect.RequiredTypes=, .DisallowedTypes=, .RequiredGroups=,
// .DisallowedGroups=, .RequiredMinCounts=, .RequiredMaxCounts=,
// .DisallowedMinCounts=, .DisallowedMaxCounts= (cumulative types only),
// .IgnoreFromSameSource=, .CheckOnFirer=: fired only when the effects on
// the target (the firer) allow it (GetFireError, Delta 3's weapon pick).
// Modelled where the docs leave it open: the list index of the
// "Nth" keys runs past the end to the last given; a non-cumulative type
// attached again starts over with the new source; groups in a weapon's
// lists need one instance each.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "foot/footclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

enum : unsigned {
	DiscardEntry = 1,
	DiscardMove = 2,
	DiscardStationary = 4,
	DiscardDrain = 8,
	DiscardInRange = 16,
	DiscardOutOfRange = 32,
	DiscardFiring = 64,
};

enum : unsigned {
	TriggerExpire = 1,
	TriggerRemove = 2,
	TriggerDeath = 4,
	TriggerDiscard = 8,
	TriggerAll = 15,
};

enum : int { ActionNone = 0, ActionHides = 1, ActionTemporal = 2, ActionPaused = 4 };

enum class Why { Expire, Remove, Discard, Quiet };

struct EffectType
{
	std::string Name;
	bool Read = false;
	int Duration = 0;
	bool Cumulative = false;
	int MaxCount = -1;
	bool Powered = false;
	unsigned DiscardOn = 0;
	double RangeOverride = -1.0;
	bool PenetratesCurtain = false;
	int PenetratesShield = -1; // -1: as PenetratesCurtain
	AnimTypeClass * Anim = nullptr;
	bool AnimReset = false;
	int OfflineAction = ActionHides;
	int TemporalAction = ActionNone;
	bool InvokerOwns = false;
	std::vector<EffectType const *> HideWith;
	std::vector<AnimTypeClass *> CumulativeAnims;
	bool RestartOnChange = true;
	WeaponTypeClass * ExpireWeapon = nullptr;
	unsigned TriggerOn = TriggerExpire;
	bool OnlyOnce = false;
	bool HasTint = false;
	int TintColor = -1;
	double TintIntensity = 0.0;
	int TintHouses = Delta3::HousesAll;
	double Firepower = 1.0;
	double Armor = 1.0;
	std::vector<WarheadTypeClass const *> ArmorAllow;
	std::vector<WarheadTypeClass const *> ArmorDisallow;
	double Speed = 1.0;
	double Rof = 1.0;
	bool RofOnTimer = true;
	bool Cloakable = false;
	bool ForceDecloak = false;
	double RangeMultiplier = 1.0;
	double ExtraRange = 0.0;
	std::vector<WeaponTypeClass const *> RangeAllow;
	std::vector<WeaponTypeClass const *> RangeDisallow;
	double CritMultiplier = 1.0;
	double CritExtra = 0.0;
	std::vector<WarheadTypeClass const *> CritAllow;
	std::vector<WarheadTypeClass const *> CritDisallow;
	WeaponTypeClass * Revenge = nullptr;
	int RevengeHouses = Delta3::HousesAll;
	bool Reflect = false;
	WarheadTypeClass * ReflectWarhead = nullptr;
	bool ReflectDetonate = false;
	double ReflectMultiplier = 1.0;
	int ReflectHouses = Delta3::HousesAll;
	bool DisableWeapons = false;
	std::vector<std::string> Groups;
};

struct TechnoKeys
{
	std::vector<EffectType const *> Types;
	std::vector<int> Durations;
	std::vector<int> Delays;
	std::vector<int> InitialDelays;
	std::vector<int> RecreationDelays;
	bool TransportRange = false;   // OpenTopped.UseTransportRangeModifiers=
	bool TransportDisable = false; // OpenTopped.CheckTransportDisableWeapons=
};

struct WarheadKeys
{
	std::vector<EffectType const *> Attach;
	std::vector<int> Durations;
	bool RefreshAll = false;
	bool RefreshOnAttach = false;
	bool SameSourceOnly = true;
	std::vector<EffectType const *> RemoveTypes;
	std::vector<std::string> RemoveGroups;
	std::vector<int> RemoveMin;
	std::vector<int> RemoveMax;
	bool SuppressReflect = false;
	std::vector<EffectType const *> SuppressTypes;
};

struct WeaponKeys
{
	std::vector<EffectType const *> Required;
	std::vector<EffectType const *> Disallowed;
	std::vector<std::string> RequiredGroups;
	std::vector<std::string> DisallowedGroups;
	std::vector<int> RequiredMin;
	std::vector<int> RequiredMax;
	std::vector<int> DisallowedMin;
	std::vector<int> DisallowedMax;
	bool IgnoreSameSource = false;
	bool CheckOnFirer = false;
};

struct Effect
{
	EffectType const * Type = nullptr;
	int Left = 0; // frames left; negative for ever
	TechnoClass * Invoker = nullptr;
	HouseClass * House = nullptr;
	WarheadTypeClass const * Source = nullptr; // null: the type's own
	int Own = -1;                              // AttachTypes= index of the type's own
	AnimClass * Anim = nullptr;
};

// An AttachTypes= entry: waiting (initial, after expiring, after a
// removal), there, or not again.
enum class Slot { Initial, Delay, Recreation, Present, Never };

struct OwnSlot
{
	Slot State = Slot::Initial;
	int Wait = 0;
};

struct Host
{
	std::vector<Effect> Effects;
	TechnoTypeClass const * Type = nullptr; // whose AttachTypes= the slots are
	std::vector<OwnSlot> Slots;
	bool Cloaked = false; // Cloakable set by an effect
	bool WasCloakable = false;
};

struct Pending
{
	WeaponTypeClass * Weapon = nullptr;
	CoordStruct Where{};
	TechnoClass * Firer = nullptr;
	HouseClass * House = nullptr;
};

std::unordered_map<std::string, EffectType> types;
std::unordered_map<TechnoTypeClass const *, TechnoKeys> technos;
std::unordered_map<WarheadTypeClass const *, WarheadKeys> warheads;
std::unordered_map<WeaponTypeClass const *, WeaponKeys> weapons;
std::unordered_map<TechnoClass const *, Host> hosts;
std::unordered_set<AnimClass const *> anims;
std::vector<Pending> pending;
bool reflecting = false;

std::string Upper(std::string text)
{
	for (char & c : text) {
		if (c >= 'a' && c <= 'z') {
			c = static_cast<char>(c - 'a' + 'A');
		}
	}
	return text;
}

// A comma list's words, trimmed; "none" anywhere empties it.
std::vector<std::string> Words(char const * value)
{
	std::vector<std::string> out;
	std::string word;
	auto const flush = [&]() {
		std::size_t begin = 0;
		std::size_t end = word.size();
		while (begin < end && (word[begin] == ' ' || word[begin] == '\t')) {
			++begin;
		}
		while (end > begin && (word[end - 1] == ' ' || word[end - 1] == '\t')) {
			--end;
		}
		if (end > begin) {
			out.push_back(word.substr(begin, end - begin));
		}
		word.clear();
	};
	for (char const * p = value; *p != '\0'; ++p) {
		if (*p == ',') {
			flush();
		} else {
			word += *p;
		}
	}
	flush();
	for (std::string const & each : out) {
		if (Platform_Stricmp(each.c_str(), "none") == 0) {
			out.clear();
			break;
		}
	}
	return out;
}

bool Read_Words(INIClass * ini, char const * section, char const * key, std::vector<std::string> & out)
{
	if (!ini->Exists(section, key)) {
		return false;
	}
	char value[0x800] = {};
	ini->ReadString(section, key, "", value, sizeof(value));
	out = Words(value);
	return true;
}

bool Read_Ints(INIClass * ini, char const * section, char const * key, std::vector<int> & out)
{
	std::vector<std::string> words;
	if (!Read_Words(ini, section, key, words)) {
		return false;
	}
	out.clear();
	for (std::string const & word : words) {
		out.push_back(static_cast<int>(std::strtol(word.c_str(), nullptr, 10)));
	}
	return true;
}

// A number, or a percentage ("50%" is 0.5).
double Read_Share(INIClass * ini, char const * section, char const * key, double value)
{
	char text[0x40] = {};
	if (ini->ReadString(section, key, "", text, sizeof(text)) <= 0) {
		return value;
	}
	double const number = std::strtod(text, nullptr);
	return std::strchr(text, '%') != nullptr ? number / 100.0 : number;
}

template <class Type>
bool Read_Pointers(INIClass * ini, char const * section, char const * key, std::vector<Type const *> & out,
	Type * (*find)(char const *))
{
	std::vector<std::string> words;
	if (!Read_Words(ini, section, key, words)) {
		return false;
	}
	out.clear();
	for (std::string const & word : words) {
		if (Type * const found = find(word.c_str())) {
			out.push_back(found);
		}
	}
	return true;
}

AnimTypeClass * Find_Anim(char const * name)
{
	return AnimTypeClass::FindOrAllocate(name);
}

WeaponTypeClass * Find_Weapon(char const * name)
{
	return WeaponTypeClass::FindOrAllocate(name);
}

WarheadTypeClass * Find_Warhead(char const * name)
{
	return WarheadTypeClass::FindOrAllocate(name);
}

int Action_Of(char const * value, int action)
{
	static struct {
		char const * Name;
		int Action;
	} const names[] = {{"none", ActionNone}, {"hides", ActionHides}, {"temporal", ActionTemporal},
		{"paused", ActionPaused}, {"pausedtemporal", ActionPaused | ActionTemporal}};
	for (auto const & name : names) {
		if (Platform_Stricmp(value, name.Name) == 0) {
			return name.Action;
		}
	}
	return action;
}

void Read_Type(EffectType & type, INIClass * ini);

// The type of that name, made on first use; read from `ini` when no
// [AttachEffectTypes] list named it yet (a map's own).
EffectType * Type_Named(std::string const & name, INIClass * ini)
{
	std::string const key = Upper(name);
	EffectType & type = types[key];
	if (type.Name.empty()) {
		type.Name = key;
	}
	if (!type.Read && ini != nullptr) {
		Read_Type(type, ini);
	}
	return &type;
}

bool Read_Types(INIClass * ini, char const * section, char const * key, std::vector<EffectType const *> & out)
{
	std::vector<std::string> words;
	if (!Read_Words(ini, section, key, words)) {
		return false;
	}
	out.clear();
	for (std::string const & word : words) {
		out.push_back(Type_Named(word, ini));
	}
	return true;
}

void Read_Type(EffectType & type, INIClass * ini)
{
	type.Read = true;
	char const * const section = type.Name.c_str();
	char value[0x200] = {};
	type.Duration = ini->ReadInteger(section, "Duration", type.Duration);
	type.Cumulative = ini->ReadBool(section, "Cumulative", type.Cumulative);
	type.MaxCount = ini->ReadInteger(section, "Cumulative.MaxCount", type.MaxCount);
	type.Powered = ini->ReadBool(section, "Powered", type.Powered);
	std::vector<std::string> words;
	if (Read_Words(ini, section, "DiscardOn", words)) {
		static struct {
			char const * Name;
			unsigned Bit;
		} const conditions[] = {{"entry", DiscardEntry}, {"move", DiscardMove}, {"stationary", DiscardStationary},
			{"drain", DiscardDrain}, {"inrange", DiscardInRange}, {"outofrange", DiscardOutOfRange},
			{"firing", DiscardFiring}};
		type.DiscardOn = 0;
		for (std::string const & word : words) {
			for (auto const & condition : conditions) {
				if (Platform_Stricmp(word.c_str(), condition.Name) == 0) {
					type.DiscardOn |= condition.Bit;
				}
			}
		}
	}
	if (ini->Exists(section, "DiscardOn.RangeOverride")) {
		type.RangeOverride = ini->ReadDouble(section, "DiscardOn.RangeOverride", type.RangeOverride);
	}
	type.PenetratesCurtain = ini->ReadBool(section, "PenetratesIronCurtain", type.PenetratesCurtain);
	if (ini->Exists(section, "PenetratesForceShield")) {
		type.PenetratesShield = ini->ReadBool(section, "PenetratesForceShield", type.PenetratesCurtain) ? 1 : 0;
	}
	if (ini->ReadString(section, "Animation", "", value, sizeof(value)) > 0) {
		type.Anim = Platform_Stricmp(value, "none") == 0 ? nullptr : AnimTypeClass::FindOrAllocate(value);
	}
	type.AnimReset = ini->ReadBool(section, "Animation.ResetOnReapply", type.AnimReset);
	if (ini->ReadString(section, "Animation.OfflineAction", "", value, sizeof(value)) > 0) {
		type.OfflineAction = Action_Of(value, type.OfflineAction);
	}
	if (ini->ReadString(section, "Animation.TemporalAction", "", value, sizeof(value)) > 0) {
		type.TemporalAction = Action_Of(value, type.TemporalAction);
	}
	type.InvokerOwns = ini->ReadBool(section, "Animation.UseInvokerAsOwner", type.InvokerOwns);
	Read_Types(ini, section, "Animation.HideIfAttachedWith", type.HideWith);
	std::vector<AnimTypeClass const *> cumulative;
	if (Read_Pointers(ini, section, "CumulativeAnimations", cumulative, &Find_Anim)) {
		type.CumulativeAnims.clear();
		for (AnimTypeClass const * anim : cumulative) {
			type.CumulativeAnims.push_back(const_cast<AnimTypeClass *>(anim));
		}
	}
	type.RestartOnChange = ini->ReadBool(section, "CumulativeAnimations.RestartOnChange", type.RestartOnChange);
	if (ini->ReadString(section, "ExpireWeapon", "", value, sizeof(value)) > 0) {
		type.ExpireWeapon = Platform_Stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	}
	if (ini->Exists(section, "ExpireWeapon.TriggerOn")) {
		ini->ReadString(section, "ExpireWeapon.TriggerOn", "", value, sizeof(value));
		static struct {
			char const * Name;
			unsigned Bits;
		} const triggers[] = {{"expire", TriggerExpire}, {"remove", TriggerRemove}, {"death", TriggerDeath},
			{"discard", TriggerDiscard}, {"all", TriggerAll}};
		type.TriggerOn = 0;
		// "none" empties the list (Words); nothing then.
		for (std::string const & word : Words(value)) {
			for (auto const & trigger : triggers) {
				if (Platform_Stricmp(word.c_str(), trigger.Name) == 0) {
					type.TriggerOn |= trigger.Bits;
				}
			}
		}
	}
	type.OnlyOnce = ini->ReadBool(section, "ExpireWeapon.CumulativeOnlyOnce", type.OnlyOnce);
	if (Read_Tint(ini, section, &type.TintColor, &type.TintIntensity, &type.TintHouses)) {
		type.HasTint = true;
	}
	type.Firepower = ini->ReadDouble(section, "FirepowerMultiplier", type.Firepower);
	// Modelled: an armour multiplier of 0 or less is not taken (the
	// damage is divided by it), as Gamma 4's.
	double const armor = ini->ReadDouble(section, "ArmorMultiplier", type.Armor);
	type.Armor = armor > 0.0 ? armor : type.Armor;
	Read_Pointers(ini, section, "ArmorMultiplier.AllowWarheads", type.ArmorAllow, &Find_Warhead);
	Read_Pointers(ini, section, "ArmorMultiplier.DisallowWarheads", type.ArmorDisallow, &Find_Warhead);
	type.Speed = ini->ReadDouble(section, "SpeedMultiplier", type.Speed);
	type.Rof = ini->ReadDouble(section, "ROFMultiplier", type.Rof);
	type.RofOnTimer = ini->ReadBool(section, "ROFMultiplier.ApplyOnCurrentTimer", type.RofOnTimer);
	type.Cloakable = ini->ReadBool(section, "Cloakable", type.Cloakable);
	type.ForceDecloak = ini->ReadBool(section, "ForceDecloak", type.ForceDecloak);
	type.RangeMultiplier = ini->ReadDouble(section, "WeaponRange.Multiplier", type.RangeMultiplier);
	type.ExtraRange = ini->ReadDouble(section, "WeaponRange.ExtraRange", type.ExtraRange);
	Read_Pointers(ini, section, "WeaponRange.AllowWeapons", type.RangeAllow, &Find_Weapon);
	Read_Pointers(ini, section, "WeaponRange.DisallowWeapons", type.RangeDisallow, &Find_Weapon);
	type.CritMultiplier = ini->ReadDouble(section, "Crit.Multiplier", type.CritMultiplier);
	type.CritExtra = Read_Share(ini, section, "Crit.ExtraChance", type.CritExtra);
	Read_Pointers(ini, section, "Crit.AllowWarheads", type.CritAllow, &Find_Warhead);
	Read_Pointers(ini, section, "Crit.DisallowWarheads", type.CritDisallow, &Find_Warhead);
	if (ini->ReadString(section, "RevengeWeapon", "", value, sizeof(value)) > 0) {
		type.Revenge = Platform_Stricmp(value, "none") == 0 ? nullptr : WeaponTypeClass::FindOrAllocate(value);
	}
	// LIBRARY Delta6 (Phobos 0.5): the two AffectsHouses keys renamed.
	if (ini->ReadString(section, Delta6::Key(ini, section, "RevengeWeapon.AffectsHouse", "RevengeWeapon.AffectsHouses"), "",
			value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		type.RevengeHouses = mask >= 0 ? mask : type.RevengeHouses;
	}
	type.Reflect = ini->ReadBool(section, "ReflectDamage", type.Reflect);
	if (ini->ReadString(section, "ReflectDamage.Warhead", "", value, sizeof(value)) > 0) {
		type.ReflectWarhead = Platform_Stricmp(value, "none") == 0 ? nullptr : WarheadTypeClass::FindOrAllocate(value);
	}
	type.ReflectDetonate = ini->ReadBool(section, "ReflectDamage.Warhead.Detonate", type.ReflectDetonate);
	type.ReflectMultiplier = Read_Share(ini, section, "ReflectDamage.Multiplier", type.ReflectMultiplier);
	if (ini->ReadString(section, Delta6::Key(ini, section, "ReflectDamage.AffectsHouse", "ReflectDamage.AffectsHouses"), "",
			value, sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		type.ReflectHouses = mask >= 0 ? mask : type.ReflectHouses;
	}
	type.DisableWeapons = ini->ReadBool(section, "DisableWeapons", type.DisableWeapons);
	if (Read_Words(ini, section, "Groups", words)) {
		type.Groups.clear();
		for (std::string const & word : words) {
			type.Groups.push_back(Upper(word));
		}
	}
}

int Nth(std::vector<int> const & list, std::size_t index, int fallback)
{
	if (list.empty()) {
		return fallback;
	}
	return index < list.size() ? list[index] : list.back();
}

template <class Type>
bool Listed(std::vector<Type const *> const & list, Type const * item)
{
	return std::find(list.begin(), list.end(), item) != list.end();
}

template <class Type>
bool Allowed(std::vector<Type const *> const & allow, std::vector<Type const *> const & disallow, Type const * item)
{
	return (allow.empty() || Listed(allow, item)) && !Listed(disallow, item);
}

bool In_Group(EffectType const & type, std::string const & group)
{
	return std::find(type.Groups.begin(), type.Groups.end(), group) != type.Groups.end();
}

bool Offline(TechnoClass const * techno)
{
	if (techno->WhatAmI() == AbstractType::Building) {
		return !static_cast<BuildingClass const *>(techno)->IsPowerOnline();
	}
	return techno->Deactivated || techno->IsUnderEMP();
}

bool Temporal(TechnoClass const * techno)
{
	return techno->TemporalTargetingMe != nullptr || techno->BeingWarpedOut;
}

// At work: not a Powered= one while the object is offline.
bool Working(TechnoClass const * techno, Effect const & effect, int & offline)
{
	if (!effect.Type->Powered) {
		return true;
	}
	if (offline < 0) {
		offline = Offline(techno) ? 1 : 0;
	}
	return offline == 0;
}

Host * Host_Of(TechnoClass const * techno)
{
	if (hosts.empty() || techno == nullptr) {
		return nullptr;
	}
	auto const found = hosts.find(techno);
	return found != hosts.end() ? &found->second : nullptr;
}

TechnoKeys const * Keys_Of(TechnoTypeClass const * type)
{
	if (technos.empty() || type == nullptr) {
		return nullptr;
	}
	auto const found = technos.find(type);
	return found != technos.end() ? &found->second : nullptr;
}

int Count(Host const & host, EffectType const * type)
{
	int count = 0;
	for (Effect const & effect : host.Effects) {
		count += effect.Type == type ? 1 : 0;
	}
	return count;
}

// The move/stationary/drain states the object is in.
unsigned States(TechnoClass * techno)
{
	unsigned states = 0;
	if (techno->WhatAmI() != AbstractType::Building && (techno->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) {
		ILocomotion * const locomotor = static_cast<FootClass *>(techno)->Locomotor;
		states |= locomotor != nullptr && locomotor->Is_Moving() ? DiscardMove : DiscardStationary;
	}
	if (techno->DrainingMe != nullptr) {
		states |= DiscardDrain;
	}
	return states;
}

bool Discarded(TechnoClass * techno, EffectType const & type, unsigned states)
{
	if ((type.DiscardOn & states) != 0) {
		return true;
	}
	if ((type.DiscardOn & (DiscardInRange | DiscardOutOfRange)) == 0 || techno->Target == nullptr) {
		return false;
	}
	int const range = type.RangeOverride >= 0.0 ? FPU::Ftol(type.RangeOverride * 256.0)
		: techno->GetWeaponRange(techno->SelectWeapon(techno->Target));
	bool const near = techno->DistanceFrom(techno->Target) <= range;
	return near ? (type.DiscardOn & DiscardInRange) != 0 : (type.DiscardOn & DiscardOutOfRange) != 0;
}

void Kill_Anim(Effect & effect)
{
	if (effect.Anim != nullptr) {
		anims.erase(effect.Anim);
		if (effect.Anim->IsAlive) {
			effect.Anim->UnInit(); // its destructor's Forget_Attached_Anim forgets it
		}
		effect.Anim = nullptr;
	}
}

void Queue_Weapon(TechnoClass * techno, EffectType const & type, bool dead)
{
	if (type.ExpireWeapon == nullptr || type.ExpireWeapon->Warhead == nullptr) {
		return;
	}
	Pending shot;
	shot.Weapon = type.ExpireWeapon;
	techno->GetCoords(&shot.Where);
	shot.Firer = dead ? nullptr : techno;
	shot.House = techno->Owner;
	pending.push_back(shot);
}

// The weapons queued go off, once nothing is being walked.
void Flush()
{
	while (!pending.empty()) {
		std::vector<Pending> shots;
		shots.swap(pending);
		for (Pending const & shot : shots) {
			Delta3::Detonate_At(shot.Weapon->Warhead, shot.Weapon->Damage, shot.Where, shot.Firer, shot.House, shot.Firer);
		}
	}
}

void Refresh_Cloak(TechnoClass * techno, Host & host)
{
	int offline = -1;
	bool want = false;
	for (Effect const & effect : host.Effects) {
		want = want || (effect.Type->Cloakable && Working(techno, effect, offline));
	}
	if (want && !host.Cloaked) {
		host.Cloaked = true;
		host.WasCloakable = techno->Cloakable;
		techno->Cloakable = true; // +0x3D2, as a crate's cloak
	} else if (!want && host.Cloaked) {
		host.Cloaked = false;
		techno->Cloakable = host.WasCloakable;
	}
}

bool Has_Anims(EffectType const & type)
{
	return type.Cumulative && !type.CumulativeAnims.empty();
}

// The animations' pictures and states.
void Show(TechnoClass * techno, Host & host)
{
	bool const visible = techno->IsOnMap && !techno->InLimbo && techno->CloakState == 0;
	bool const temporal = Temporal(techno);
	int offline = -1;
	for (std::size_t i = 0; i < host.Effects.size(); ++i) {
		Effect & effect = host.Effects[i];
		EffectType const & type = *effect.Type;
		AnimTypeClass * picture = type.Anim;
		if (Has_Anims(type)) {
			// One for the type, on the instance with the most time left (for
			// ever the most).
			std::size_t holder = i;
			int count = 0;
			for (std::size_t j = 0; j < host.Effects.size(); ++j) {
				Effect const & other = host.Effects[j];
				if (other.Type != &type) {
					continue;
				}
				++count;
				int const left = other.Left < 0 ? 0x7FFFFFFF : other.Left;
				int const best = host.Effects[holder].Left < 0 ? 0x7FFFFFFF : host.Effects[holder].Left;
				if (left > best) {
					holder = j;
				}
			}
			if (holder != i) {
				if (effect.Anim != nullptr && host.Effects[holder].Anim == nullptr) {
					// Handed on.
					host.Effects[holder].Anim = effect.Anim;
					effect.Anim = nullptr;
				}
				Kill_Anim(effect);
				continue;
			}
			std::size_t const index = static_cast<std::size_t>(count) < type.CumulativeAnims.size()
				? static_cast<std::size_t>(count) - 1 : type.CumulativeAnims.size() - 1;
			picture = type.CumulativeAnims[index];
		}
		if (picture == nullptr || !visible) {
			Kill_Anim(effect);
			continue;
		}
		int frame = -1;
		if (effect.Anim != nullptr && effect.Anim->Type != picture) {
			if (!type.RestartOnChange && effect.Anim->Type != nullptr) {
				// At the same share of its length.
				AnimTypeClass const * const old = effect.Anim->Type;
				int const span = old->End > 0 ? old->End : 1;
				frame = static_cast<int>(static_cast<long long>(effect.Anim->Animation.Value) * 1000 / span);
			}
			Kill_Anim(effect);
		}
		if (effect.Anim == nullptr) {
			CoordStruct where;
			techno->GetCoords(&where); // slot 18
			AnimClass * const anim = new AnimClass(picture, where, 0, 1, 0x600, 0, false);
			if (anim == nullptr) {
				continue;
			}
			anim->SetOwnerObject(techno);
			bool const invoker = type.InvokerOwns && effect.House != nullptr;
			anim->Owner = invoker ? effect.House : techno->Owner;
			if (type.InvokerOwns && effect.Invoker != nullptr) {
				Delta3::Anim_Invoker(anim, effect.Invoker, effect.House);
			}
			if (frame >= 0 && picture->End > 0) {
				anim->Animation.Value = static_cast<int>(static_cast<long long>(frame) * picture->End / 1000);
			}
			effect.Anim = anim;
			anims.insert(anim);
		}
		if (effect.Anim->RemainingIterations < 2) {
			effect.Anim->RemainingIterations = 2;
		}
		bool hidden = false;
		for (EffectType const * other : type.HideWith) {
			hidden = hidden || Count(host, other) > 0;
		}
		int action = ActionNone;
		if (!Working(techno, effect, offline)) {
			action |= type.OfflineAction;
		}
		if (temporal) {
			action |= type.TemporalAction;
		}
		effect.Anim->Invisible = hidden || (action & ActionHides) != 0;
		bool const paused = (action & ActionPaused) != 0;
		if (paused && !effect.Anim->Paused) {
			effect.Anim->PausedAnimFrame = effect.Anim->Animation.Value;
		}
		effect.Anim->Paused = paused;
		effect.Anim->UnderTemporal = (action & ActionTemporal) != 0;
	}
}

// After an instance went: its slot waits, its weapon is queued.
void Ended(TechnoClass * techno, Host & host, Effect const & effect, Why why)
{
	EffectType const & type = *effect.Type;
	if (effect.Own >= 0 && static_cast<std::size_t>(effect.Own) < host.Slots.size()) {
		OwnSlot & slot = host.Slots[static_cast<std::size_t>(effect.Own)];
		TechnoKeys const * const keys = Keys_Of(host.Type);
		std::size_t const index = static_cast<std::size_t>(effect.Own);
		int const wait = keys == nullptr ? -1
			: why == Why::Expire ? Nth(keys->Delays, index, 0) : Nth(keys->RecreationDelays, index, -1);
		if (why == Why::Quiet || wait < 0) {
			slot.State = Slot::Never;
		} else {
			slot.State = why == Why::Expire ? Slot::Delay : Slot::Recreation;
			slot.Wait = wait;
		}
	}
	unsigned const bit = why == Why::Expire ? static_cast<unsigned>(TriggerExpire)
		: why == Why::Remove ? static_cast<unsigned>(TriggerRemove)
		: why == Why::Discard ? static_cast<unsigned>(TriggerDiscard) : 0u;
	if ((type.TriggerOn & bit) == 0) {
		return;
	}
	if (type.Cumulative && type.OnlyOnce && Count(host, &type) > 0) {
		return; // only after the last of them
	}
	Queue_Weapon(techno, type, false);
}

void Remove_At(TechnoClass * techno, Host & host, std::size_t index, Why why)
{
	Effect effect = host.Effects[index];
	host.Effects.erase(host.Effects.begin() + static_cast<std::ptrdiff_t>(index));
	if (effect.Anim != nullptr && Has_Anims(*effect.Type) && Count(host, effect.Type) > 0) {
		// The type's animation goes on with another instance.
		for (Effect & other : host.Effects) {
			if (other.Type == effect.Type && other.Anim == nullptr) {
				other.Anim = effect.Anim;
				effect.Anim = nullptr;
				break;
			}
		}
	}
	Kill_Anim(effect);
	Ended(techno, host, effect, why);
}

void Scale_Rearm(TechnoClass * techno, double rof)
{
	int const left = techno->RearmTimer.GetTimeLeft();
	if (left <= 0) {
		return;
	}
	techno->RearmTimer.StartTime = Unsorted::CurrentFrame;
	techno->RearmTimer.TimeLeft = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(left), rof));
}

void Started(TechnoClass * techno, Effect const & effect)
{
	if (effect.Type->ForceDecloak) {
		techno->Uncloak(false);
	}
	if (effect.Type->RofOnTimer && effect.Type->Rof != 1.0) {
		Scale_Rearm(techno, effect.Type->Rof);
	}
}

void Refresh(Effect & effect, int duration, TechnoClass * invoker, HouseClass * house, WarheadTypeClass const * source)
{
	effect.Left = duration;
	effect.Invoker = invoker;
	effect.House = house;
	effect.Source = source;
}

// A warhead's attaching; true when a new instance was made.
bool Attach(TechnoClass * techno, Host & host, EffectType const & type, int duration, TechnoClass * invoker,
	HouseClass * house, WarheadTypeClass const * source, WarheadKeys const * keys)
{
	if (duration == 0) {
		return false;
	}
	if (!type.Cumulative) {
		for (Effect & effect : host.Effects) {
			if (effect.Type == &type) {
				Refresh(effect, duration, invoker, house, source);
				if (type.ForceDecloak) {
					techno->Uncloak(false);
				}
				if (type.AnimReset) {
					Kill_Anim(effect);
				}
				return false;
			}
		}
	} else {
		bool const sameSource = keys == nullptr || keys->SameSourceOnly;
		auto const eligible = [&](Effect const & effect) {
			return effect.Type == &type && (!sameSource || (effect.Source == source && effect.Invoker == invoker));
		};
		bool const all = keys != nullptr && keys->RefreshAll;
		int const count = Count(host, &type);
		if (type.MaxCount >= 0 && count >= type.MaxCount) {
			// At the limit: the one with the least time left (for ever the
			// most) starts over, or all of them.
			auto const rank = [](Effect const & effect) { return effect.Left < 0 ? 0x7FFFFFFF : effect.Left; };
			Effect * shortest = nullptr;
			for (Effect & effect : host.Effects) {
				if (!eligible(effect)) {
					continue;
				}
				if (all) {
					Refresh(effect, duration, invoker, house, source);
				} else if (shortest == nullptr || rank(effect) < rank(*shortest)) {
					shortest = &effect;
				}
			}
			if (shortest != nullptr) {
				Refresh(*shortest, duration, invoker, house, source);
			}
			return false;
		}
		if (all && keys->RefreshOnAttach) {
			for (Effect & effect : host.Effects) {
				if (eligible(effect)) {
					Refresh(effect, duration, invoker, house, source);
				}
			}
		}
	}
	Effect effect;
	effect.Type = &type;
	Refresh(effect, duration, invoker, house, source);
	host.Effects.push_back(effect);
	Started(techno, effect);
	return true;
}

bool Penetrates(EffectType const & type, TechnoClass const * techno)
{
	if (!techno->IsIronCurtained()) {
		return true;
	}
	if (techno->ForceShielded == 1 && type.PenetratesShield >= 0) {
		return type.PenetratesShield != 0;
	}
	return type.PenetratesCurtain;
}

// Removes up to `most` (negative: all) instances of the type, the least
// time left first, when at least `least` are there.
void Remove_Type(TechnoClass * techno, Host & host, EffectType const * type, int least, int most)
{
	int const count = Count(host, type);
	if (count == 0 || (type->Cumulative && count < least)) {
		return;
	}
	int removed = 0;
	while (most < 0 || removed < most || !type->Cumulative) {
		std::size_t pick = host.Effects.size();
		for (std::size_t i = 0; i < host.Effects.size(); ++i) {
			Effect const & effect = host.Effects[i];
			if (effect.Type != type) {
				continue;
			}
			int const left = effect.Left < 0 ? 0x7FFFFFFF : effect.Left;
			int const best = pick == host.Effects.size() ? 0 : (host.Effects[pick].Left < 0 ? 0x7FFFFFFF : host.Effects[pick].Left);
			if (pick == host.Effects.size() || left < best) {
				pick = i;
			}
		}
		if (pick == host.Effects.size()) {
			break;
		}
		Remove_At(techno, host, pick, Why::Remove);
		++removed;
	}
}

// The type's slots made anew when the object's type changed.
void Fit_Slots(TechnoClass * techno, Host & host, TechnoKeys const * keys)
{
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (host.Type == type && host.Slots.size() == (keys != nullptr ? keys->Types.size() : 0)) {
		return;
	}
	for (std::size_t i = 0; i < host.Effects.size();) {
		if (host.Effects[i].Own >= 0) {
			Effect effect = host.Effects[i];
			host.Effects.erase(host.Effects.begin() + static_cast<std::ptrdiff_t>(i));
			Kill_Anim(effect);
			continue;
		}
		++i;
	}
	host.Type = type;
	host.Slots.assign(keys != nullptr ? keys->Types.size() : 0, OwnSlot{});
	for (std::size_t i = 0; i < host.Slots.size(); ++i) {
		host.Slots[i].State = Slot::Initial;
		host.Slots[i].Wait = Nth(keys->InitialDelays, i, 0);
	}
}

void Own_Effects(TechnoClass * techno, Host & host, TechnoKeys const & keys, unsigned states)
{
	for (std::size_t i = 0; i < host.Slots.size() && i < keys.Types.size(); ++i) {
		OwnSlot & slot = host.Slots[i];
		if (slot.State == Slot::Present || slot.State == Slot::Never) {
			continue;
		}
		EffectType const & type = *keys.Types[i];
		bool const blocked = Discarded(techno, type, states);
		if (slot.Wait > 0) {
			// The initial and recreation delays wait while it could not be.
			if (!blocked || slot.State == Slot::Delay) {
				--slot.Wait;
			}
			continue;
		}
		if (blocked) {
			continue;
		}
		int const duration = Nth(keys.Durations, i, type.Duration);
		if (duration == 0) {
			slot.State = Slot::Never;
			continue;
		}
		slot.State = Slot::Present;
		// A non-cumulative one already there (a warhead's) becomes the
		// type's own.
		bool taken = false;
		if (!type.Cumulative) {
			for (Effect & effect : host.Effects) {
				if (effect.Type == &type) {
					Refresh(effect, duration, techno, techno->Owner, nullptr);
					effect.Own = static_cast<int>(i);
					taken = true;
					break;
				}
			}
		}
		if (!taken) {
			Effect effect;
			effect.Type = &type;
			Refresh(effect, duration, techno, techno->Owner, nullptr);
			effect.Own = static_cast<int>(i);
			host.Effects.push_back(effect);
			Started(techno, effect);
		}
	}
}

// The effects at work on the object, by `each(effect)`.
template <class Each>
void At_Work(TechnoClass const * techno, Each each)
{
	Host const * const host = Host_Of(techno);
	if (host == nullptr) {
		return;
	}
	int offline = -1;
	for (Effect const & effect : host->Effects) {
		if (Working(techno, effect, offline)) {
			each(*effect.Type, effect);
		}
	}
}

} // namespace

void Read_Effect_Types(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	int const count = ini->GetKeyCount("AttachEffectTypes");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("AttachEffectTypes", i);
		char value[0x100] = {};
		if (key == nullptr || ini->ReadString("AttachEffectTypes", key, "", value, sizeof(value)) <= 0) {
			continue;
		}
		for (std::string const & name : Words(value)) {
			EffectType * const type = Type_Named(name, nullptr);
			Read_Type(*type, ini);
		}
	}
}

void Read_Effect_Techno(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"AttachEffect.AttachTypes", "AttachEffect.DurationOverrides",
		"AttachEffect.Delays", "AttachEffect.InitialDelays", "AttachEffect.RecreationDelays",
		"OpenTopped.UseTransportRangeModifiers", "OpenTopped.CheckTransportDisableWeapons"};
	bool any = technos.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	TechnoKeys & keys = technos[type];
	Read_Types(ini, section, "AttachEffect.AttachTypes", keys.Types);
	Read_Ints(ini, section, "AttachEffect.DurationOverrides", keys.Durations);
	Read_Ints(ini, section, "AttachEffect.Delays", keys.Delays);
	Read_Ints(ini, section, "AttachEffect.InitialDelays", keys.InitialDelays);
	Read_Ints(ini, section, "AttachEffect.RecreationDelays", keys.RecreationDelays);
	keys.TransportRange = ini->ReadBool(section, "OpenTopped.UseTransportRangeModifiers", keys.TransportRange);
	keys.TransportDisable = ini->ReadBool(section, "OpenTopped.CheckTransportDisableWeapons", keys.TransportDisable);
}

void Read_Effect_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"AttachEffect.AttachTypes", "AttachEffect.CumulativeRefreshAll",
		"AttachEffect.CumulativeRefreshAll.OnAttach", "AttachEffect.CumulativeRefreshSameSourceOnly",
		"AttachEffect.RemoveTypes", "AttachEffect.RemoveGroups", "AttachEffect.CumulativeRemoveMinCounts",
		"AttachEffect.CumulativeRemoveMaxCounts", "AttachEffect.DurationOverrides", "SuppressReflectDamage",
		"SuppressReflectDamage.Types"};
	bool any = warheads.count(warhead) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	WarheadKeys & keys = warheads[warhead];
	Read_Types(ini, section, "AttachEffect.AttachTypes", keys.Attach);
	Read_Ints(ini, section, "AttachEffect.DurationOverrides", keys.Durations);
	keys.RefreshAll = ini->ReadBool(section, "AttachEffect.CumulativeRefreshAll", keys.RefreshAll);
	keys.RefreshOnAttach = ini->ReadBool(section, "AttachEffect.CumulativeRefreshAll.OnAttach", keys.RefreshOnAttach);
	keys.SameSourceOnly = ini->ReadBool(section, "AttachEffect.CumulativeRefreshSameSourceOnly", keys.SameSourceOnly);
	Read_Types(ini, section, "AttachEffect.RemoveTypes", keys.RemoveTypes);
	std::vector<std::string> groups;
	if (Read_Words(ini, section, "AttachEffect.RemoveGroups", groups)) {
		keys.RemoveGroups.clear();
		for (std::string const & group : groups) {
			keys.RemoveGroups.push_back(Upper(group));
		}
	}
	Read_Ints(ini, section, "AttachEffect.CumulativeRemoveMinCounts", keys.RemoveMin);
	Read_Ints(ini, section, "AttachEffect.CumulativeRemoveMaxCounts", keys.RemoveMax);
	keys.SuppressReflect = ini->ReadBool(section, "SuppressReflectDamage", keys.SuppressReflect);
	Read_Types(ini, section, "SuppressReflectDamage.Types", keys.SuppressTypes);
}

void Read_Effect_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	static char const * const names[] = {"AttachEffect.RequiredTypes", "AttachEffect.DisallowedTypes",
		"AttachEffect.RequiredGroups", "AttachEffect.DisallowedGroups", "AttachEffect.RequiredMinCounts",
		"AttachEffect.RequiredMaxCounts", "AttachEffect.DisallowedMinCounts", "AttachEffect.DisallowedMaxCounts",
		"AttachEffect.IgnoreFromSameSource", "AttachEffect.CheckOnFirer"};
	bool any = weapons.count(weapon) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	WeaponKeys & keys = weapons[weapon];
	Read_Types(ini, section, "AttachEffect.RequiredTypes", keys.Required);
	Read_Types(ini, section, "AttachEffect.DisallowedTypes", keys.Disallowed);
	std::vector<std::string> groups;
	if (Read_Words(ini, section, "AttachEffect.RequiredGroups", groups)) {
		keys.RequiredGroups.clear();
		for (std::string const & group : groups) {
			keys.RequiredGroups.push_back(Upper(group));
		}
	}
	if (Read_Words(ini, section, "AttachEffect.DisallowedGroups", groups)) {
		keys.DisallowedGroups.clear();
		for (std::string const & group : groups) {
			keys.DisallowedGroups.push_back(Upper(group));
		}
	}
	Read_Ints(ini, section, "AttachEffect.RequiredMinCounts", keys.RequiredMin);
	Read_Ints(ini, section, "AttachEffect.RequiredMaxCounts", keys.RequiredMax);
	Read_Ints(ini, section, "AttachEffect.DisallowedMinCounts", keys.DisallowedMin);
	Read_Ints(ini, section, "AttachEffect.DisallowedMaxCounts", keys.DisallowedMax);
	keys.IgnoreSameSource = ini->ReadBool(section, "AttachEffect.IgnoreFromSameSource", keys.IgnoreSameSource);
	keys.CheckOnFirer = ini->ReadBool(section, "AttachEffect.CheckOnFirer", keys.CheckOnFirer);
}

bool Warhead_Effects(WarheadTypeClass const * warhead)
{
	if (!In_Series() || warheads.empty() || warhead == nullptr) {
		return false;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end()
		&& (!found->second.Attach.empty() || !found->second.RemoveTypes.empty() || !found->second.RemoveGroups.empty());
}

void Warhead_Effect_Hit(WarheadTypeClass const * warhead, TechnoClass * firer, HouseClass * house, TechnoClass * techno)
{
	if (!Warhead_Effects(warhead) || techno == nullptr) {
		return;
	}
	WarheadKeys const & keys = warheads.find(warhead)->second;
	Host & host = hosts[techno];
	if (host.Type == nullptr) {
		host.Type = techno->GetTechnoType();
		Fit_Slots(techno, host, Keys_Of(host.Type));
	}
	for (std::size_t i = 0; i < keys.RemoveTypes.size(); ++i) {
		Remove_Type(techno, host, keys.RemoveTypes[i], Nth(keys.RemoveMin, i, 0), Nth(keys.RemoveMax, i, -1));
	}
	for (std::size_t j = 0; j < keys.RemoveGroups.size(); ++j) {
		std::size_t const index = keys.RemoveTypes.size() + j;
		for (auto & [name, type] : types) {
			if (In_Group(type, keys.RemoveGroups[j])) {
				Remove_Type(techno, host, &type, Nth(keys.RemoveMin, index, 0), Nth(keys.RemoveMax, index, -1));
			}
		}
	}
	HouseClass * const by = house != nullptr ? house : (firer != nullptr ? firer->Owner : nullptr);
	for (std::size_t i = 0; i < keys.Attach.size(); ++i) {
		EffectType const & type = *keys.Attach[i];
		if (!Penetrates(type, techno)) {
			continue;
		}
		Attach(techno, host, type, Nth(keys.Durations, i, type.Duration), firer, by, warhead, &keys);
	}
	Refresh_Cloak(techno, host);
	Show(techno, host);
	Flush();
}

void Update_Attached(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || (hosts.empty() && technos.empty())) {
		return;
	}
	TechnoKeys const * const keys = Keys_Of(techno->GetTechnoType());
	auto at = hosts.find(techno);
	if (at == hosts.end()) {
		if (keys == nullptr || keys->Types.empty()) {
			return;
		}
		at = hosts.emplace(techno, Host()).first;
	}
	Host & host = at->second;
	Fit_Slots(techno, host, keys);
	unsigned const states = States(techno);
	for (std::size_t i = 0; i < host.Effects.size();) {
		Effect & effect = host.Effects[i];
		if (Discarded(techno, *effect.Type, states)) {
			Remove_At(techno, host, i, Why::Discard);
			continue;
		}
		if (effect.Left > 0 && --effect.Left == 0) {
			Remove_At(techno, host, i, Why::Expire);
			continue;
		}
		++i;
	}
	if (keys != nullptr) {
		Own_Effects(techno, host, *keys, states);
	}
	Refresh_Cloak(techno, host);
	Show(techno, host);
	if (host.Effects.empty() && (keys == nullptr || keys->Types.empty())) {
		hosts.erase(at);
	}
	Flush();
}

namespace {

void Discard_By(TechnoClass * techno, unsigned condition)
{
	Host * const host = Host_Of(techno);
	if (host == nullptr) {
		return;
	}
	for (std::size_t i = 0; i < host->Effects.size();) {
		if ((host->Effects[i].Type->DiscardOn & condition) != 0) {
			Remove_At(techno, *host, i, Why::Discard);
			continue;
		}
		++i;
	}
	Refresh_Cloak(techno, *host);
	Flush();
}

} // namespace

void Attached_Entered(TechnoClass * techno)
{
	if (In_Series()) {
		Discard_By(techno, DiscardEntry);
	}
}

void Attached_Fired(TechnoClass * techno)
{
	if (In_Series()) {
		Discard_By(techno, DiscardFiring);
	}
}

void Attached_Died(TechnoClass * techno)
{
	if (!In_Series() || hosts.empty()) {
		return;
	}
	auto const found = hosts.find(techno);
	if (found == hosts.end()) {
		return;
	}
	Host host = found->second;
	hosts.erase(found);
	std::vector<EffectType const *> once;
	for (Effect & effect : host.Effects) {
		Kill_Anim(effect);
		EffectType const & type = *effect.Type;
		if ((type.TriggerOn & TriggerDeath) == 0) {
			continue;
		}
		if (type.Cumulative && type.OnlyOnce) {
			if (Listed(once, &type)) {
				continue;
			}
			once.push_back(&type);
		}
		Queue_Weapon(techno, type, true);
	}
	if (host.Cloaked) {
		techno->Cloakable = host.WasCloakable;
	}
	Flush();
}

void Forget_Attached(TechnoClass const * techno)
{
	if (hosts.empty()) {
		return;
	}
	auto const found = hosts.find(techno);
	if (found != hosts.end()) {
		// The object is going: its animations end with their loop (nothing
		// is removed while the game deletes its objects).
		for (Effect & effect : found->second.Effects) {
			if (effect.Anim != nullptr) {
				anims.erase(effect.Anim);
				effect.Anim->RemainingIterations = 0;
				effect.Anim = nullptr;
			}
		}
		hosts.erase(found);
	}
	for (auto & [other, host] : hosts) {
		for (Effect & effect : host.Effects) {
			if (effect.Invoker == techno) {
				effect.Invoker = nullptr;
			}
		}
	}
}

void Forget_Attached_Anim(AnimClass const * anim)
{
	if (anims.empty() || anims.erase(anim) == 0) {
		return;
	}
	for (auto & [techno, host] : hosts) {
		for (Effect & effect : host.Effects) {
			if (effect.Anim == anim) {
				effect.Anim = nullptr;
			}
		}
	}
}

double Attached_Firepower(TechnoClass const * techno)
{
	double product = 1.0;
	At_Work(techno, [&](EffectType const & type, Effect const &) { product = FPU::Chop_Multiply(product, type.Firepower); });
	return product;
}

double Attached_Speed(TechnoClass const * techno)
{
	double product = 1.0;
	At_Work(techno, [&](EffectType const & type, Effect const &) { product = FPU::Chop_Multiply(product, type.Speed); });
	return product;
}

double Attached_Rof(TechnoClass const * techno)
{
	double product = 1.0;
	At_Work(techno, [&](EffectType const & type, Effect const &) { product = FPU::Chop_Multiply(product, type.Rof); });
	return product;
}

double Attached_Armor(TechnoClass const * techno, WarheadTypeClass const * warhead)
{
	double product = 1.0;
	At_Work(techno, [&](EffectType const & type, Effect const &) {
		if (Allowed(type.ArmorAllow, type.ArmorDisallow, warhead)) {
			product = FPU::Chop_Multiply(product, type.Armor);
		}
	});
	return product;
}

int Attached_Range(TechnoClass const * techno, WeaponTypeClass const * weapon, int range)
{
	if (hosts.empty() || techno == nullptr) {
		return range;
	}
	// A passenger of a transport that lends its own.
	TechnoClass const * holder = techno;
	if (techno->Transporter != nullptr) {
		TechnoKeys const * const keys = Keys_Of(techno->Transporter->GetTechnoType());
		if (keys != nullptr && keys->TransportRange && techno->Transporter->GetTechnoType()->OpenTopped) {
			holder = techno->Transporter;
		}
	}
	double multiplier = 1.0;
	double extra = 0.0;
	bool any = false;
	At_Work(holder, [&](EffectType const & type, Effect const &) {
		if (Allowed(type.RangeAllow, type.RangeDisallow, weapon)) {
			multiplier = FPU::Chop_Multiply(multiplier, type.RangeMultiplier);
			extra += type.ExtraRange;
			any = true;
		}
	});
	if (!any) {
		return range;
	}
	return FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(range), multiplier)) + FPU::Ftol(extra * 256.0);
}

double Attached_Crit(TechnoClass const * firer, WarheadTypeClass const * warhead, double chance)
{
	double multiplier = 1.0;
	double extra = 0.0;
	At_Work(firer, [&](EffectType const & type, Effect const &) {
		if (Allowed(type.CritAllow, type.CritDisallow, warhead)) {
			multiplier *= type.CritMultiplier;
			extra += type.CritExtra;
		}
	});
	return chance * multiplier + extra;
}

bool Attached_Decloaks(TechnoClass const * techno)
{
	bool decloaks = false;
	At_Work(techno, [&](EffectType const & type, Effect const &) { decloaks = decloaks || type.ForceDecloak; });
	return decloaks;
}

bool Attached_Disables(TechnoClass const * techno)
{
	if (hosts.empty() || techno == nullptr) {
		return false;
	}
	bool disabled = false;
	At_Work(techno, [&](EffectType const & type, Effect const &) { disabled = disabled || type.DisableWeapons; });
	TechnoClass const * const transport = techno->Transporter;
	if (!disabled && transport != nullptr && transport->GetTechnoType()->OpenTopped) {
		TechnoKeys const * const keys = Keys_Of(transport->GetTechnoType());
		if (keys != nullptr && keys->TransportDisable) {
			At_Work(transport, [&](EffectType const & type, Effect const &) { disabled = disabled || type.DisableWeapons; });
		}
	}
	return disabled;
}

bool Attached_Filters_Any()
{
	return In_Series() && !weapons.empty();
}

bool Attached_Allows(TechnoClass const * firer, WeaponTypeClass const * weapon, AbstractClass * target)
{
	if (!In_Series() || weapons.empty() || weapon == nullptr) {
		return true;
	}
	auto const found = weapons.find(weapon);
	if (found == weapons.end()) {
		return true;
	}
	WeaponKeys const & keys = found->second;
	TechnoClass const * const subject = keys.CheckOnFirer ? firer : AbstractClass::AsTechno(target);
	Host const * const host = Host_Of(subject);
	auto const count = [&](auto const & match) {
		int counted = 0;
		if (host == nullptr) {
			return 0;
		}
		for (Effect const & effect : host->Effects) {
			if (!match(*effect.Type)) {
				continue;
			}
			if (keys.IgnoreSameSource && effect.Invoker == firer && firer != nullptr && effect.Source == weapon->Warhead) {
				continue;
			}
			++counted;
		}
		return counted;
	};
	for (std::size_t i = 0; i < keys.Required.size(); ++i) {
		EffectType const * const type = keys.Required[i];
		int const counted = count([&](EffectType const & each) { return &each == type; });
		int const least = type->Cumulative ? Nth(keys.RequiredMin, i, 1) : 1;
		int const most = type->Cumulative ? Nth(keys.RequiredMax, i, -1) : -1;
		if (counted < least || (most >= 0 && counted > most)) {
			return false;
		}
	}
	for (std::string const & group : keys.RequiredGroups) {
		if (count([&](EffectType const & each) { return In_Group(each, group); }) == 0) {
			return false;
		}
	}
	for (std::size_t i = 0; i < keys.Disallowed.size(); ++i) {
		EffectType const * const type = keys.Disallowed[i];
		int const counted = count([&](EffectType const & each) { return &each == type; });
		int const least = type->Cumulative ? Nth(keys.DisallowedMin, i, 1) : 1;
		int const most = type->Cumulative ? Nth(keys.DisallowedMax, i, -1) : -1;
		if (counted > 0 && counted >= least && (most < 0 || counted <= most)) {
			return false;
		}
	}
	for (std::string const & group : keys.DisallowedGroups) {
		if (count([&](EffectType const & each) { return In_Group(each, group); }) > 0) {
			return false;
		}
	}
	return true;
}

WeaponTypeClass * Attached_Revenge(TechnoClass const * victim, int index, int * houses)
{
	WeaponTypeClass * found = nullptr;
	int seen = 0;
	At_Work(victim, [&](EffectType const & type, Effect const &) {
		if (type.Revenge != nullptr && found == nullptr && seen++ == index) {
			found = type.Revenge;
			*houses = type.RevengeHouses;
		}
	});
	return found;
}

void Reflect_Damage(TechnoClass * victim, int damage, WarheadTypeClass const * warhead, ObjectClass * attacker)
{
	if (!In_Series() || hosts.empty() || reflecting || damage <= 0 || victim == nullptr || attacker == nullptr) {
		return;
	}
	TechnoClass * const killer = AbstractClass::AsTechno(attacker);
	if (killer == nullptr || killer == victim || !killer->IsAlive) {
		return;
	}
	WarheadKeys const * suppress = nullptr;
	if (warhead != nullptr) {
		auto const found = warheads.find(warhead);
		suppress = found != warheads.end() && found->second.SuppressReflect ? &found->second : nullptr;
	}
	// Gathered first: the damage dealt back may end the victim's effects.
	std::vector<EffectType const *> reflected;
	At_Work(victim, [&](EffectType const & type, Effect const &) {
		if (!type.Reflect) {
			return;
		}
		if (suppress != nullptr && (suppress->SuppressTypes.empty() || Listed(suppress->SuppressTypes, &type))) {
			return;
		}
		if (!Delta3::House_Affected(type.ReflectHouses, victim->Owner, killer->Owner)) {
			return;
		}
		reflected.push_back(&type);
	});
	for (EffectType const * type : reflected) {
		if (!killer->IsAlive) {
			break;
		}
		int amount = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), type->ReflectMultiplier));
		if (amount <= 0) {
			continue;
		}
		WarheadTypeClass * const by = type->ReflectWarhead != nullptr ? type->ReflectWarhead
			: (RulesClass::Instance != nullptr ? RulesClass::Instance->C4Warhead : nullptr);
		if (by == nullptr) {
			continue;
		}
		reflecting = true;
		if (type->ReflectDetonate) {
			Delta3::Detonate_On(by, amount, killer, victim);
		} else {
			killer->ReceiveDamage(&amount, 0, by, victim, false, false, victim->Owner);
		}
		reflecting = false;
	}
}

bool Attached_Tint(TechnoClass const * techno, int index, int * color, double * intensity, int * houses)
{
	int seen = 0;
	bool found = false;
	At_Work(techno, [&](EffectType const & type, Effect const &) {
		if (type.HasTint && !found && seen++ == index) {
			found = true;
			*color = type.TintColor;
			*intensity = type.TintIntensity;
			*houses = type.TintHouses;
		}
	});
	return found;
}

int Attached_Count(TechnoClass const * techno, char const * name)
{
	Host const * const host = Host_Of(techno);
	if (host == nullptr || name == nullptr) {
		return 0;
	}
	auto const found = types.find(Upper(name));
	return found != types.end() ? Count(*host, &found->second) : 0;
}

int Attached_Left(TechnoClass const * techno, char const * name)
{
	Host const * const host = Host_Of(techno);
	if (host == nullptr || name == nullptr) {
		return 0;
	}
	std::string const key = Upper(name);
	for (Effect const & effect : host->Effects) {
		if (effect.Type->Name == key) {
			return effect.Left;
		}
	}
	return 0;
}

AnimClass * Attached_Anim(TechnoClass const * techno, char const * name)
{
	Host const * const host = Host_Of(techno);
	if (host == nullptr || name == nullptr) {
		return nullptr;
	}
	std::string const key = Upper(name);
	for (Effect const & effect : host->Effects) {
		if (effect.Type->Name == key && effect.Anim != nullptr) {
			return effect.Anim;
		}
	}
	return nullptr;
}

void Reset_Attached()
{
	for (auto & [techno, host] : hosts) {
		for (Effect & effect : host.Effects) {
			effect.Anim = nullptr;
		}
	}
	hosts.clear();
	anims.clear();
	pending.clear();
	reflecting = false;
	technos.clear();
	warheads.clear();
	weapons.clear();
	types.clear();
}

} // namespace Delta4
} // namespace Library
