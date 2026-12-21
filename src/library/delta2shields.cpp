// Library Delta 2 (Phobos 0.2 to 0.2.2.2): shields ([ShieldTypes],
// [TechnoType] ShieldType=, [Warhead] PenetratesShield=, BreaksShield=,
// [AudioVisual] Pips.Shield=, Pips.Shield.Building=); delta2.h. Delta 3
// (Phobos 0.3, by Delta_Series()): the new type keys (InitialStrength=,
// the pips, the condition animations, BreakWeapon=, AbsorbPercent=,
// PassPercent=, AllowTransfer=, ImmuneToBerserk=), the warhead's Shield.*
// keys (what a hit does to the shield, timed respawn and self-healing,
// shields attached, removed and replaced) and 0.3's shield fixes. Delta 4
// (Phobos 0.4): InheritArmorFromTechno=, ConditionYellow=/Red= (and
// [AudioVisual] Shield.ConditionYellow=/Red=), SelfHealing.RestartInCombat=
// and .RestartInCombatDelay=, ReceivedDamage.Minimum=/Maximum=, HitFlash=
// and its colours; the warhead's Shield.SkipHitAnim=, Shield.HitFlash=,
// Shield.ReceivedDamage.*, Shield.SelfHealing.RestartInCombat(Delay)=,
// Shield.Penetrate.Types=, .Break.Types=, .Respawn.Types=,
// .SelfHealing.Types=, Shield.RemoveAll=; the timed rates' timers kept in
// proportion, Shield.Respawn.ResetTimer= and .SelfHealing.ResetTimer=
// named RestartTimer=. Delta 6 (Phobos 0.5): BreakAnim=, HitAnim= and the
// warhead's Shield.BreakAnim=/.HitAnim= as lists; Respawn.Anim=, Respawn.Weapon=
// and the warhead's Shield.Respawn.Anim=/.Weapon= for its duration;
// SelfHealing.EnabledBy=, Pips.HideIfNoStrength=.

#include "library/delta2.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "drawing/shapedraw.h"
#include "file/filesystem.h"
#include "game/fpscounter.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/pipshapes.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/delta6anims.h"
#include "library/gamma10.h"
#include "library/gamma4.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/gamenew.h"
#include "spotlight/spotlightclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "ui/shapebuttonclass.h"

#include <climits>
#include <cmath>
#include <cstring>
#include <new>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta2 {

namespace {

// IdleAnim.OfflineAction=, IdleAnim.TemporalAction=: Phobos' attached
// animation flags.
enum AnimAction : unsigned {
	ActionNone = 0,
	ActionHides = 1,
	ActionTemporal = 2,
	ActionPaused = 4,
};

struct ShieldType
{
	std::string Name;
	int Strength = 0;
	int Armor = 0;
	bool Powered = false;
	bool AbsorbOverDamage = false;
	double SelfHealing = 0.0;
	double SelfHealingRate = 0.0;
	double Respawn = 0.0;
	double RespawnRate = 0.0;
	int BracketDelta = 0;
	AnimTypeClass * IdleAnim = nullptr;
	unsigned Offline = ActionHides;
	unsigned Temporal = ActionHides;
	AnimTypeClass * BreakAnim = nullptr;
	AnimTypeClass * HitAnim = nullptr;
	std::vector<AnimTypeClass *> BreakAnims; // Delta 6: BreakAnim= as a list
	std::vector<AnimTypeClass *> HitAnims;   // Delta 6: HitAnim= as a list
	// Delta 3 (Phobos 0.3).
	int InitialStrength = 0;
	int Pips[3] = {-1, -1, -1};
	int BuildingPips[3] = {-1, -1, -1};
	std::string Background;  // Pips.Background=
	int BuildingEmpty = -1;  // Pips.Building.Empty=
	AnimTypeClass * IdleYellow = nullptr;
	AnimTypeClass * IdleRed = nullptr;
	AnimTypeClass * Damaged = nullptr;
	AnimTypeClass * DamagedYellow = nullptr;
	AnimTypeClass * DamagedRed = nullptr;
	WeaponTypeClass * BreakWeapon = nullptr;
	double AbsorbPercent = 1.0;
	double PassPercent = 0.0;
	int AllowTransfer = -1; // unset: yes for a shield a warhead attached
	bool ImmuneToBerserk = false;
	// Delta 4 (Phobos 0.4).
	bool InheritArmor = false;    // InheritArmorFromTechno=
	double Yellow = -1.0;         // ConditionYellow= (unset: [AudioVisual]'s)
	double Red = -1.0;            // ConditionRed=
	bool RestartInCombat = true;  // SelfHealing.RestartInCombat=
	int RestartDelay = 0;         // SelfHealing.RestartInCombatDelay=
	int MinimumDamage = INT_MIN;  // ReceivedDamage.Minimum=
	int MaximumDamage = INT_MAX;  // ReceivedDamage.Maximum=
	bool HitFlash = false;        // HitFlash=
	int FlashSize = -1;           // HitFlash.FixedSize= (unset: the damage)
	bool FlashRed = true;         // HitFlash.Red=
	bool FlashGreen = true;       // HitFlash.Green=
	bool FlashBlue = true;        // HitFlash.Blue=
	bool FlashBlack = false;      // HitFlash.Black=
	int TintColor = -1;           // Tint.Color= (0xRRGGBB)
	double TintIntensity = 0.0;   // Tint.Intensity=
	int TintHouses = Delta3::HousesAll; // Tint.VisibleToHouses=
	// Delta 6 (Phobos 0.5).
	std::vector<std::string> InheritAllowed;    // InheritArmor.Allowed=
	std::vector<std::string> InheritDisallowed; // InheritArmor.Disallowed=
	int ApplyArmorMult = -1; // ApplyArmorMult= (unset: [CombatDamage] ShieldApplyArmorMult=)
	std::vector<AnimTypeClass *> RespawnAnims;   // Respawn.Anim= (one at random)
	WeaponTypeClass * RespawnWeapon = nullptr;   // Respawn.Weapon=
	std::vector<BuildingTypeClass *> EnabledBy;  // SelfHealing.EnabledBy=
	bool HideIfNoStrength = false;               // Pips.HideIfNoStrength=
};

// A warhead's timed Shield.Respawn.* or Shield.SelfHealing.* (Delta 3):
// until the frame, its rate (negative: the type's) and amount (0 or less:
// the type's).
struct Timed
{
	int Until = -1;
	double Rate = -1.0;
	double Amount = 0.0;
	// Delta 6 (Phobos 0.5): Shield.Respawn.Anim=, .Weapon= (empty or null:
	// the type's).
	std::vector<AnimTypeClass *> Anims;
	WeaponTypeClass * Weapon = nullptr;
};

struct Shield
{
	ShieldType const * Type = nullptr;
	int Strength = 0;
	bool Broken = false;
	int HealFrame = 0;    // the next self-healing
	int RespawnFrame = 0; // the respawn after a break
	AnimClass * Idle = nullptr;
	bool Offline = false;
	// Delta 3 (Phobos 0.3).
	bool Attached = false; // by a warhead's Shield.AttachTypes= (or carried over)
	bool Removed = false;  // by a warhead's Shield.RemoveTypes=: none now
	int BrokenFrame = -1;
	int HealStart = 0;
	int RespawnStart = 0;
	Timed HealBy;
	Timed RespawnBy;
	AnimTypeClass * IdleType = nullptr;
	WeaponTypeClass * Pending = nullptr; // BreakWeapon= on the next update
};

// A warhead's Shield.* keys of Delta 3 (beyond Penetrate and Break).
struct WarheadShield
{
	AnimTypeClass * BreakAnim = nullptr;
	AnimTypeClass * HitAnim = nullptr;
	std::vector<AnimTypeClass *> BreakAnims; // Delta 6: Shield.BreakAnim= as a list
	std::vector<AnimTypeClass *> HitAnims;   // Delta 6: Shield.HitAnim= as a list
	WeaponTypeClass * BreakWeapon = nullptr;
	double AbsorbPercent = -1.0; // unset
	double PassPercent = -1.0;   // unset
	int RespawnDuration = 0;
	double RespawnAmount = 0.0;
	double RespawnRate = -1.0;
	bool RespawnReset = false;
	int HealDuration = 0;
	double HealAmount = 0.0;
	double HealRate = -1.0;
	bool HealReset = false;
	std::vector<ShieldType const *> Affect;
	std::vector<ShieldType const *> Attach;
	std::vector<ShieldType const *> Remove;
	bool ReplaceOnly = false;
	bool ReplaceNonRespawning = false;
	int MinimumReplaceDelay = 0;
	bool InheritState = false;
	// Delta 4 (Phobos 0.4).
	bool SkipHitAnim = false;    // Shield.SkipHitAnim=
	bool HitFlash = true;        // Shield.HitFlash=
	bool MinimumSet = false;
	int Minimum = 0;             // Shield.ReceivedDamage.Minimum=
	bool MaximumSet = false;
	int Maximum = 0;             // Shield.ReceivedDamage.Maximum=
	double MinMultiplier = 1.0;  // Shield.ReceivedDamage.MinMultiplier=
	double MaxMultiplier = 1.0;  // Shield.ReceivedDamage.MaxMultiplier=
	int RestartInCombat = -1;    // Shield.SelfHealing.RestartInCombat= (-1 unset)
	int RestartDelay = -1;       // Shield.SelfHealing.RestartInCombatDelay=
	std::vector<ShieldType const *> PenetrateTypes; // Shield.Penetrate.Types=
	std::vector<ShieldType const *> BreakTypes;     // Shield.Break.Types=
	std::vector<ShieldType const *> RespawnTypes;   // Shield.Respawn.Types=
	std::vector<ShieldType const *> HealTypes;      // Shield.SelfHealing.Types=
	bool RemoveAll = false;      // Shield.RemoveAll=
	// Delta 6 (Phobos 0.5).
	std::vector<AnimTypeClass *> RespawnAnims;  // Shield.Respawn.Anim=
	WeaponTypeClass * RespawnWeapon = nullptr;  // Shield.Respawn.Weapon=
};

std::vector<std::unique_ptr<ShieldType>> Types;
std::unordered_map<TechnoTypeClass const *, ShieldType const *> Owners;
std::unordered_map<WarheadTypeClass const *, unsigned> WarheadBits; // 1 PenetratesShield=, 2 BreaksShield=
std::unordered_map<TechnoClass const *, Shield> Shields;
// A shield's fraction kept across a conversion to a type without one.
std::unordered_map<TechnoClass const *, double> Kept;
int PipFrames[3] = {-1, -1, -1};
int BuildingPipFrames[3] = {-1, -1, -1};
// Delta 3 (Phobos 0.3).
std::unordered_map<WarheadTypeClass const *, WarheadShield> WarheadShields;
std::string PipBackground;  // [AudioVisual] Pips.Shield.Background=
int BuildingEmptyFrame = 0; // [AudioVisual] Pips.Shield.Building.Empty=
std::unordered_map<std::string, SHPStruct *> Backgrounds;
// Delta 4 (Phobos 0.4): [AudioVisual] Shield.ConditionYellow=/Red= (-1:
// the plain ConditionYellow=/Red=).
double ShieldYellow = -1.0;
double ShieldRed = -1.0;
bool ShieldArmorMult = false; // [CombatDamage] ShieldApplyArmorMult= (Delta 6)

bool Series_3()
{
	return Delta_Series() >= 3;
}

bool Series_4()
{
	return Delta_Series() >= 4;
}

bool Series_6()
{
	return Delta_Series() >= 6;
}

void Read_Names(INIClass * ini, char const * section, char const * key, std::vector<std::string> & names)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	char value[0x400];
	ini->ReadString(section, key, "", value, sizeof(value));
	names.clear();
	for (char * word = std::strtok(value, ","); word != nullptr; word = std::strtok(nullptr, ",")) {
		while (*word == ' ' || *word == '\t') {
			++word;
		}
		std::string name(word);
		while (!name.empty() && (name.back() == ' ' || name.back() == '\t')) {
			name.pop_back();
		}
		if (!name.empty()) {
			names.push_back(name);
		}
	}
}

bool Named(std::vector<std::string> const & names, char const * id)
{
	for (std::string const & name : names) {
		if (Platform_Stricmp(name.c_str(), id) == 0) {
			return true;
		}
	}
	return false;
}

// One game minute: 60 seconds of 15 frames.
constexpr double FramesPerMinute = 900.0;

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

bool Is_None(char const * name)
{
	return *name == '\0' || Platform_Stricmp(name, "none") == 0;
}

ShieldType * Find_Type(char const * name)
{
	for (auto const & type : Types) {
		if (Platform_Stricmp(type->Name.c_str(), name) == 0) {
			return type.get();
		}
	}
	return nullptr;
}

ShieldType * Find_Or_Make(char const * name)
{
	ShieldType * found = Find_Type(name);
	if (found == nullptr) {
		Types.push_back(std::make_unique<ShieldType>());
		found = Types.back().get();
		found->Name = name;
	}
	return found;
}

AnimTypeClass * Read_Anim(INIClass * ini, char const * section, char const * key, AnimTypeClass * current)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * const name = Trim(value);
	return Is_None(name) ? nullptr : AnimTypeClass::FindOrAllocate(name);
}

unsigned Read_Action(INIClass * ini, char const * section, char const * key, unsigned current)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char const * const name = Trim(value);
	static struct {
		char const * Name;
		unsigned Bits;
	} const names[] = {
		{"None", ActionNone}, {"Hides", ActionHides}, {"Temporal", ActionTemporal}, {"Paused", ActionPaused},
		{"PausedTemporal", ActionPaused | ActionTemporal},
	};
	for (auto const & entry : names) {
		if (Platform_Stricmp(name, entry.Name) == 0) {
			return entry.Bits;
		}
	}
	return current;
}

void Read_Frames(INIClass * ini, char const * key, int (&frames)[3], char const * section);

WeaponTypeClass * Read_Weapon(INIClass * ini, char const * section, char const * key, WeaponTypeClass * current)
{
	char value[128];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * const name = Trim(value);
	return Is_None(name) ? nullptr : WeaponTypeClass::FindOrAllocate(name);
}

// Delta 6 (Phobos 0.5): a list of building types, "none" left out; the
// key given empties it.
void Read_Building_List(INIClass * ini, char const * section, char const * key, std::vector<BuildingTypeClass *> & types)
{
	if (!ini->Exists(section, key)) {
		return;
	}
	std::vector<std::string> names;
	Read_Names(ini, section, key, names);
	types.clear();
	for (std::string const & name : names) {
		if (!Is_None(name.c_str())) {
			types.push_back(BuildingTypeClass::FindOrAllocate(name.c_str()));
		}
	}
}

// Delta 3's type keys (Phobos 0.3).
void Read_Type_3(ShieldType & type, INIClass * ini)
{
	char const * const section = type.Name.c_str();
	type.InitialStrength = ini->ReadInteger(section, "InitialStrength", type.InitialStrength);
	Read_Frames(ini, "Pips", type.Pips, section);
	Read_Frames(ini, "Pips.Building", type.BuildingPips, section);
	char value[128];
	if (ini->ReadString(section, "Pips.Background", "", value, sizeof(value)) > 0) {
		type.Background = Trim(value);
	}
	type.BuildingEmpty = ini->ReadInteger(section, "Pips.Building.Empty", type.BuildingEmpty);
	type.IdleYellow = Read_Anim(ini, section, "IdleAnim.ConditionYellow", type.IdleYellow);
	type.IdleRed = Read_Anim(ini, section, "IdleAnim.ConditionRed", type.IdleRed);
	type.Damaged = Read_Anim(ini, section, "IdleAnimDamaged", type.Damaged);
	type.DamagedYellow = Read_Anim(ini, section, "IdleAnimDamaged.ConditionYellow", type.DamagedYellow);
	type.DamagedRed = Read_Anim(ini, section, "IdleAnimDamaged.ConditionRed", type.DamagedRed);
	type.BreakWeapon = Read_Weapon(ini, section, "BreakWeapon", type.BreakWeapon);
	type.AbsorbPercent = ini->ReadDouble(section, "AbsorbPercent", type.AbsorbPercent);
	type.PassPercent = ini->ReadDouble(section, "PassPercent", type.PassPercent);
	if (ini->Exists(section, "AllowTransfer")) {
		type.AllowTransfer = ini->ReadBool(section, "AllowTransfer", type.AllowTransfer == 1) ? 1 : 0;
	}
	type.ImmuneToBerserk = ini->ReadBool(section, "ImmuneToBerserk", type.ImmuneToBerserk);
}

// Delta 4's type keys (Phobos 0.4).
void Read_Type_4(ShieldType & type, INIClass * ini)
{
	char const * const section = type.Name.c_str();
	type.InheritArmor = ini->ReadBool(section, "InheritArmorFromTechno", type.InheritArmor);
	type.Yellow = ini->ReadDouble(section, "ConditionYellow", type.Yellow);
	type.Red = ini->ReadDouble(section, "ConditionRed", type.Red);
	type.RestartInCombat = ini->ReadBool(section, "SelfHealing.RestartInCombat", type.RestartInCombat);
	type.RestartDelay = ini->ReadInteger(section, "SelfHealing.RestartInCombatDelay", type.RestartDelay);
	type.MinimumDamage = ini->ReadInteger(section, "ReceivedDamage.Minimum", type.MinimumDamage);
	type.MaximumDamage = ini->ReadInteger(section, "ReceivedDamage.Maximum", type.MaximumDamage);
	type.HitFlash = ini->ReadBool(section, "HitFlash", type.HitFlash);
	type.FlashSize = ini->ReadInteger(section, "HitFlash.FixedSize", type.FlashSize);
	type.FlashRed = ini->ReadBool(section, "HitFlash.Red", type.FlashRed);
	type.FlashGreen = ini->ReadBool(section, "HitFlash.Green", type.FlashGreen);
	type.FlashBlue = ini->ReadBool(section, "HitFlash.Blue", type.FlashBlue);
	type.FlashBlack = ini->ReadBool(section, "HitFlash.Black", type.FlashBlack);
	Delta4::Read_Tint(ini, section, &type.TintColor, &type.TintIntensity, &type.TintHouses);
}

void Read_Type(ShieldType & type, INIClass * ini)
{
	char const * const section = type.Name.c_str();
	type.Strength = ini->ReadInteger(section, "Strength", type.Strength);
	if (ini->Exists(section, "Armor")) {
		type.Armor = ini->ReadArmorType(section, "Armor", type.Armor);
	}
	type.Powered = ini->ReadBool(section, "Powered", type.Powered);
	type.AbsorbOverDamage = ini->ReadBool(section, "AbsorbOverDamage", type.AbsorbOverDamage);
	type.SelfHealing = ini->ReadDouble(section, "SelfHealing", type.SelfHealing);
	type.SelfHealingRate = ini->ReadDouble(section, "SelfHealing.Rate", type.SelfHealingRate);
	type.Respawn = ini->ReadDouble(section, "Respawn", type.Respawn);
	type.RespawnRate = ini->ReadDouble(section, "Respawn.Rate", type.RespawnRate);
	type.BracketDelta = ini->ReadInteger(section, "BracketDelta", type.BracketDelta);
	type.IdleAnim = Read_Anim(ini, section, "IdleAnim", type.IdleAnim);
	type.Offline = Read_Action(ini, section, "IdleAnim.OfflineAction", type.Offline);
	type.Temporal = Read_Action(ini, section, "IdleAnim.TemporalAction", type.Temporal);
	// Delta 6 (Phobos 0.5): lists, one played at random.
	Delta6::Read_Anim_Or_List(ini, section, "BreakAnim", type.BreakAnim, type.BreakAnims);
	Delta6::Read_Anim_Or_List(ini, section, "HitAnim", type.HitAnim, type.HitAnims);
	if (Series_3()) {
		Read_Type_3(type, ini);
	}
	if (Series_4()) {
		Read_Type_4(type, ini);
	}
	if (Series_6()) {
		// Delta 6 (Phobos 0.5): InheritArmor.Allowed=, .Disallowed=.
		Read_Names(ini, section, "InheritArmor.Allowed", type.InheritAllowed);
		Read_Names(ini, section, "InheritArmor.Disallowed", type.InheritDisallowed);
		if (ini->Exists(section, "ApplyArmorMult")) {
			type.ApplyArmorMult = ini->ReadBool(section, "ApplyArmorMult", type.ApplyArmorMult == 1) ? 1 : 0;
		}
		// Respawn.Anim=, Respawn.Weapon=, SelfHealing.EnabledBy=,
		// Pips.HideIfNoStrength=.
		Delta6::Read_Anim_List(ini, section, "Respawn.Anim", type.RespawnAnims);
		type.RespawnWeapon = Read_Weapon(ini, section, "Respawn.Weapon", type.RespawnWeapon);
		Read_Building_List(ini, section, "SelfHealing.EnabledBy", type.EnabledBy);
		type.HideIfNoStrength = ini->ReadBool(section, "Pips.HideIfNoStrength", type.HideIfNoStrength);
	}
}

void Read_Frames(INIClass * ini, char const * key, int (&frames)[3], char const * section = "AudioVisual")
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	int read[3] = {-1, -1, -1};
	int count = 0;
	char * cursor = value;
	while (cursor != nullptr && count < 3) {
		read[count++] = static_cast<int>(std::strtol(cursor, nullptr, 10));
		cursor = std::strchr(cursor, ',');
		if (cursor != nullptr) {
			++cursor;
		}
	}
	// One value: always that frame; three: by the shield's condition.
	for (int i = 0; i < 3; ++i) {
		frames[i] = count == 1 ? read[0] : read[i];
	}
}

// The amount of SelfHealing= or Respawn=: a share of the Strength up to 1
// (1% to 100%), else the number itself; negative deducts.
int Amount(double value, int strength)
{
	if (std::fabs(value) <= 1.0) {
		return static_cast<int>(value * strength);
	}
	return static_cast<int>(value);
}

int Rate_Frames(double minutes)
{
	return minutes <= 0.0 ? 0 : static_cast<int>(minutes * FramesPerMinute);
}

ShieldType const * Type_Of(TechnoTypeClass const * type)
{
	if (type == nullptr || Owners.empty()) {
		return nullptr;
	}
	auto const found = Owners.find(type);
	return found != Owners.end() ? found->second : nullptr;
}

bool Anim_Present(AnimClass const * anim)
{
	if (anim == nullptr) {
		return false;
	}
	for (int i = 0; i < AnimClass::Array.Count; ++i) {
		if (AnimClass::Array.Items[i] == anim) {
			return true;
		}
	}
	return false;
}

void Play_At(AnimTypeClass * type, TechnoClass const * techno)
{
	if (type == nullptr) {
		return;
	}
	CoordStruct at;
	techno->GetCoords(&at);
	GameNew<AnimClass>(type, at, 0, 1, 0x600u, 0, false);
}

void Drop_Idle(Shield & shield)
{
	if (Anim_Present(shield.Idle)) {
		shield.Idle->UnInit();
	}
	shield.Idle = nullptr;
}

bool Is_Offline(TechnoClass const * techno, ShieldType const & type)
{
	if (!type.Powered) {
		return false;
	}
	if (techno->IsUnderEMP() || techno->Deactivated) {
		return true;
	}
	if (techno->WhatAmI() == AbstractType::Building) {
		BuildingClass const * const building = static_cast<BuildingClass const *>(techno);
		return building->Type->Powered && !building->HasPower;
	}
	return false;
}

Shield * Shield_Of(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr || Shields.empty()) {
		return nullptr;
	}
	auto const found = Shields.find(techno);
	return found != Shields.end() && !found->second.Removed ? &found->second : nullptr;
}

// A new shield's strength: Delta 3's InitialStrength= when below Strength=.
int Starting_Strength(ShieldType const & type)
{
	if (Series_3() && type.InitialStrength > 0 && type.InitialStrength < type.Strength) {
		return type.InitialStrength;
	}
	return type.Strength;
}

// Delta 3: the respawn's and self-healing's rate and amount, a warhead's
// timed ones while they last.
double Respawn_Rate(Shield const & shield)
{
	return shield.RespawnBy.Until > Unsorted::CurrentFrame && shield.RespawnBy.Rate >= 0.0 ? shield.RespawnBy.Rate
		: shield.Type->RespawnRate;
}

double Respawn_Amount(Shield const & shield)
{
	return shield.RespawnBy.Until > Unsorted::CurrentFrame && shield.RespawnBy.Amount > 0.0 ? shield.RespawnBy.Amount
		: shield.Type->Respawn;
}

double Heal_Rate(Shield const & shield)
{
	return shield.HealBy.Until > Unsorted::CurrentFrame && shield.HealBy.Rate >= 0.0 ? shield.HealBy.Rate
		: shield.Type->SelfHealingRate;
}

double Heal_Amount(Shield const & shield)
{
	return shield.HealBy.Until > Unsorted::CurrentFrame && shield.HealBy.Amount > 0.0 ? shield.HealBy.Amount
		: shield.Type->SelfHealing;
}

// The techno's shield, made full when its type has one and it has none.
// Delta 3: one a warhead attached stays; one a warhead removed is none.
Shield * Ensure(TechnoClass const * techno)
{
	if (In_Series() && Series_3() && !Shields.empty()) {
		auto const found = Shields.find(techno);
		if (found != Shields.end() && (found->second.Attached || found->second.Removed)) {
			return found->second.Removed ? nullptr : &found->second;
		}
	}
	ShieldType const * const type = In_Series() ? Type_Of(techno->GetTechnoType()) : nullptr;
	if (type == nullptr) {
		return nullptr;
	}
	Shield & shield = Shields[techno];
	if (shield.Type != type) {
		shield = Shield{};
		shield.Type = type;
		shield.Strength = Starting_Strength(*type);
		auto const kept = Kept.find(techno);
		if (kept != Kept.end()) {
			shield.Strength = static_cast<int>(kept->second * type->Strength);
			shield.Broken = shield.Strength <= 0;
			Kept.erase(kept);
		}
		shield.HealStart = Unsorted::CurrentFrame;
		shield.HealFrame = Unsorted::CurrentFrame + Rate_Frames(type->SelfHealingRate);
	}
	return &shield;
}

// Delta 3: the warhead's Shield.* keys, when it has them.
WarheadShield const * Shield_Keys_Of(WarheadTypeClass const * warhead)
{
	if (warhead == nullptr || WarheadShields.empty()) {
		return nullptr;
	}
	auto const found = WarheadShields.find(warhead);
	return found != WarheadShields.end() ? &found->second : nullptr;
}

// Shield.AffectTypes=: the shield types its keys touch (none listed: all).
bool Affects(WarheadShield const * keys, ShieldType const * type)
{
	if (keys == nullptr || keys->Affect.empty()) {
		return true;
	}
	for (ShieldType const * listed : keys->Affect) {
		if (listed == type) {
			return true;
		}
	}
	return false;
}

// Delta 4 Shield.Penetrate.Types=, .Break.Types=, .Respawn.Types=,
// .SelfHealing.Types= (Phobos 0.4): the list for one interaction in place
// of Shield.AffectTypes=.
bool Affects_For(WarheadShield const * keys, std::vector<ShieldType const *> WarheadShield::*list, ShieldType const * type)
{
	if (keys == nullptr || (keys->*list).empty()) {
		return Affects(keys, type);
	}
	for (ShieldType const * listed : keys->*list) {
		if (listed == type) {
			return true;
		}
	}
	return false;
}

// The armor a blow meets at the shield: its own, or with Delta 4's
// InheritArmorFromTechno= (Phobos 0.4) the techno's; Delta 6 (Phobos 0.5)
// only for a type InheritArmor.Allowed= lists (all when empty) and
// InheritArmor.Disallowed= does not.
bool Inherits(TechnoClass const * techno, ShieldType const & type)
{
	bool inherit = Series_4() && type.InheritArmor;
	if (inherit && Series_6()) {
		char const * const id = techno->GetTechnoType()->ID;
		inherit = (type.InheritAllowed.empty() || Named(type.InheritAllowed, id)) && !Named(type.InheritDisallowed, id);
	}
	return inherit;
}

int Shield_Armor(TechnoClass const * techno, ShieldType const & type)
{
	return Inherits(techno, type) ? techno->GetTechnoType()->Armor : type.Armor;
}

// The yellow and red thresholds: gamemd's ConditionYellow=/Red=; Delta 4
// (Phobos 0.4) the type's ConditionYellow=/Red=, else [AudioVisual]
// Shield.ConditionYellow=/Red=, first.
double Yellow_Of(ShieldType const & type)
{
	if (Series_4()) {
		if (type.Yellow >= 0.0) {
			return type.Yellow;
		}
		if (ShieldYellow >= 0.0) {
			return ShieldYellow;
		}
	}
	return RulesClass::Instance->ConditionYellow;
}

double Red_Of(ShieldType const & type)
{
	if (Series_4()) {
		if (type.Red >= 0.0) {
			return type.Red;
		}
		if (ShieldRed >= 0.0) {
			return ShieldRed;
		}
	}
	return RulesClass::Instance->ConditionRed;
}

// At or below a threshold: a share of the strength; Delta 4 (percents or
// absolute) a number above 1.0 the strength itself.
bool Shield_Below(Shield const & shield, double threshold)
{
	if (Series_4() && threshold > 1.0) {
		return !(static_cast<double>(shield.Strength) > threshold);
	}
	double const share = shield.Type->Strength > 0 ? static_cast<double>(shield.Strength) / shield.Type->Strength : 0.0;
	return !(share > threshold);
}

// 0 green, 1 yellow, 2 red.
int Shield_Condition(Shield const & shield)
{
	if (Shield_Below(shield, Red_Of(*shield.Type))) {
		return 2;
	}
	return Shield_Below(shield, Yellow_Of(*shield.Type)) ? 1 : 0;
}

// Delta 4 HitFlash= (Phobos 0.4): a light where the shield is hit, sized as
// gamemd's warhead flash sizes a blow (HitFlash.FixedSize= in place of the
// damage), the colours HitFlash.Red=, .Green=, .Blue= leave out (a dark one
// with HitFlash.Black=).
void Hit_Flash(TechnoClass * techno, ShieldType const & type, int dealt)
{
	unsigned const flags = type.FlashBlack ? 1u
		: (type.FlashRed ? 0u : 2u) | (type.FlashGreen ? 0u : 4u) | (type.FlashBlue ? 0u : 8u);
	if (GameOptionsClass::Instance.DetailLevel == 0 && flags == 0) {
		return;
	}
	int const amount = type.FlashSize >= 0 ? type.FlashSize : dealt;
	int size = static_cast<int>(static_cast<unsigned>(amount) << 6) >> 8;
	size = size >= 0x3F ? 0x3F : size <= 0x15 ? 0x15 : size;
	CoordStruct at;
	techno->GetCoords(&at);
	SpotlightClass * const spot = new (std::nothrow) SpotlightClass(at, size);
	if (spot != nullptr) {
		spot->DisableFlags |= flags;
	}
}

// Delta 4 SelfHealing.RestartInCombat=, .RestartInCombatDelay= (the
// warhead's Shield.SelfHealing.* first; Phobos 0.4). Modelled: a hit on
// the shield starts its self-healing timer again once the delay is over.
void Restart_In_Combat(Shield & shield, WarheadShield const * keys);

// Delta 4 (Phobos 0.4): a timer moved to a new length as far through as it
// was.
void Retime(int & start, int & frame, int length)
{
	int const now = Unsorted::CurrentFrame;
	int const old = frame - start;
	int done = now - start;
	if (old <= 0 || done >= old) {
		start = now - length;
		frame = now;
		return;
	}
	done = done < 0 ? 0 : done;
	int const moved = static_cast<int>(static_cast<long long>(done) * length / old);
	start = now - moved;
	frame = start + length;
}

void Restart_In_Combat(Shield & shield, WarheadShield const * keys)
{
	ShieldType const & type = *shield.Type;
	bool const restart = keys != nullptr && keys->RestartInCombat >= 0 ? keys->RestartInCombat != 0 : type.RestartInCombat;
	if (!restart) {
		return;
	}
	int const delay = keys != nullptr && keys->RestartDelay >= 0 ? keys->RestartDelay : type.RestartDelay;
	int const length = Rate_Frames(Heal_Rate(shield));
	shield.HealStart = Unsorted::CurrentFrame + (delay > 0 ? delay : 0);
	shield.HealFrame = shield.HealStart + (length > 0 ? length : 1);
}

void Break(TechnoClass const * techno, Shield & shield, WarheadShield const * keys = nullptr)
{
	shield.Strength = 0;
	shield.Broken = true;
	shield.RespawnStart = Unsorted::CurrentFrame;
	shield.RespawnFrame = Unsorted::CurrentFrame + Rate_Frames(Series_3() ? Respawn_Rate(shield) : shield.Type->RespawnRate);
	shield.BrokenFrame = Unsorted::CurrentFrame;
	Drop_Idle(shield);
	Play_At(keys != nullptr && keys->BreakAnim != nullptr ? Delta6::One_Of(keys->BreakAnim, keys->BreakAnims)
		: Delta6::One_Of(shield.Type->BreakAnim, shield.Type->BreakAnims), techno);
	if (Series_3()) {
		// Modelled: BreakWeapon= (the warhead's Shield.BreakWeapon= first)
		// goes off on the shield's next update, not within the blow.
		shield.Pending = keys != nullptr && keys->BreakWeapon != nullptr ? keys->BreakWeapon : shield.Type->BreakWeapon;
	}
	// Delta 3 trigger event 600 (Phobos 0.3): its tag hears of the break.
	Delta3::Raise_Shield_Broken(techno);
}

// Delta 3 BreakWeapon= (Phobos 0.3): fired at the techno. Modelled: the
// weapon's warhead goes off where it is, the techno its source (as Ares'
// GenericWarhead): MapClass's area damage, the damage animation, Delta 2's
// warhead keys.
void Fire_Break_Weapon(TechnoClass * techno, WeaponTypeClass * weapon)
{
	if (weapon == nullptr || weapon->Warhead == nullptr) {
		return;
	}
	CoordStruct buffer;
	CoordStruct const where = *techno->GetCoords(&buffer);
	MapClass::DamageArea(where, weapon->Damage, techno, weapon->Warhead, true, techno->Owner);
	CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
	if (AnimTypeClass * const anim = MapClass::SelectDamageAnimation(weapon->Damage, weapon->Warhead, land, where)) {
		new AnimClass(anim, where, 0, 1, 0x600, 0, false);
	}
	Detonated(weapon->Warhead, where, techno, techno);
}

// Delta 3 IdleAnim.ConditionYellow=/Red= and IdleAnimDamaged(...)=: the
// idle animation for the shield's share (red falls back to yellow, yellow
// to the plain one), the damaged set while the techno is at or below
// ConditionYellow (falling back to the plain set).
AnimTypeClass * Idle_Type(TechnoClass const * techno, Shield const & shield)
{
	ShieldType const & type = *shield.Type;
	if (!Series_3()) {
		return type.IdleAnim;
	}
	bool const red = Shield_Below(shield, Red_Of(type));
	bool const yellow = Shield_Below(shield, Yellow_Of(type));
	auto const pick = [&](AnimTypeClass * plain, AnimTypeClass * inYellow, AnimTypeClass * inRed) {
		if (red && inRed != nullptr) {
			return inRed;
		}
		if (yellow && inYellow != nullptr) {
			return inYellow;
		}
		return plain;
	};
	if (!(techno->GetHealthPercentage() > RulesClass::Instance->ConditionYellow)) {
		if (AnimTypeClass * const damaged = pick(type.Damaged, type.DamagedYellow, type.DamagedRed)) {
			return damaged;
		}
	}
	return pick(type.IdleAnim, type.IdleYellow, type.IdleRed);
}

// Delta 3 Shield.Respawn.* and Shield.SelfHealing.*: the timed rate and
// amount; ResetTimer= starts the running timer again, else it is timed
// to the new rate from its start.
void Apply_Timed(Timed & by, int duration, double rate, double amount, bool reset, double typeRate, int & start,
	int & frame)
{
	int const now = Unsorted::CurrentFrame;
	by.Until = now + duration;
	by.Rate = rate;
	by.Amount = amount;
	double const used = rate >= 0.0 ? rate : typeRate;
	if (reset) {
		start = now;
	} else if (Series_4()) {
		// Delta 4 (Phobos 0.4): as far through as it was.
		Retime(start, frame, Rate_Frames(used));
		return;
	}
	frame = start + Rate_Frames(used);
}

} // namespace

void Read_Shield_Types(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	Read_Frames(ini, "Pips.Shield", PipFrames);
	Read_Frames(ini, "Pips.Shield.Building", BuildingPipFrames);
	if (Series_3()) {
		char value[128];
		if (ini->ReadString("AudioVisual", "Pips.Shield.Background", "", value, sizeof(value)) > 0) {
			PipBackground = Trim(value);
		}
		BuildingEmptyFrame = ini->ReadInteger("AudioVisual", "Pips.Shield.Building.Empty", BuildingEmptyFrame);
	}
	if (Series_4()) {
		ShieldYellow = ini->ReadDouble("AudioVisual", "Shield.ConditionYellow", ShieldYellow);
		ShieldRed = ini->ReadDouble("AudioVisual", "Shield.ConditionRed", ShieldRed);
	}
	if (Series_6()) {
		ShieldArmorMult = ini->ReadBool("CombatDamage", "ShieldApplyArmorMult", ShieldArmorMult);
	}
	int const count = ini->GetKeyCount("ShieldTypes");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("ShieldTypes", i);
		char value[128];
		if (key == nullptr || ini->ReadString("ShieldTypes", key, "", value, sizeof(value)) <= 0) {
			continue;
		}
		char * const name = Trim(value);
		if (!Is_None(name)) {
			Read_Type(*Find_Or_Make(name), ini);
		}
	}
}

void Read_Shield_Keys(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char value[128];
	if (ini->ReadString(type->ID, "ShieldType", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		if (Is_None(name)) {
			Owners.erase(type);
		} else {
			ShieldType * const shield = Find_Or_Make(name);
			// A type no list named is read with its user (a map's own).
			if (shield->Strength == 0) {
				Read_Type(*shield, ini);
			}
			Owners[type] = shield;
		}
	}
}

namespace {

// A list of shield types (a type no list named read from its own section).
void Read_Types(INIClass * ini, char const * section, char const * key, std::vector<ShieldType const *> & list)
{
	char value[512];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	list.clear();
	for (char * name = std::strtok(value, ","); name != nullptr; name = std::strtok(nullptr, ",")) {
		char * const trimmed = Trim(name);
		if (Is_None(trimmed)) {
			continue;
		}
		ShieldType * const type = Find_Or_Make(trimmed);
		if (type->Strength == 0) {
			Read_Type(*type, ini);
		}
		list.push_back(type);
	}
}

// Delta 3's warhead keys (Phobos 0.3), kept only for a warhead with any.
void Read_Warhead_3(WarheadTypeClass const * warhead, INIClass * ini)
{
	char const * const section = warhead->ID;
	auto const found = WarheadShields.find(warhead);
	WarheadShield keys = found != WarheadShields.end() ? found->second : WarheadShield{};
	Delta6::Read_Anim_Or_List(ini, section, "Shield.BreakAnim", keys.BreakAnim, keys.BreakAnims);
	Delta6::Read_Anim_Or_List(ini, section, "Shield.HitAnim", keys.HitAnim, keys.HitAnims);
	keys.BreakWeapon = Read_Weapon(ini, section, "Shield.BreakWeapon", keys.BreakWeapon);
	keys.AbsorbPercent = ini->ReadDouble(section, "Shield.AbsorbPercent", keys.AbsorbPercent);
	keys.PassPercent = ini->ReadDouble(section, "Shield.PassPercent", keys.PassPercent);
	keys.RespawnDuration = ini->ReadInteger(section, "Shield.Respawn.Duration", keys.RespawnDuration);
	keys.RespawnAmount = ini->ReadDouble(section, "Shield.Respawn.Amount", keys.RespawnAmount);
	keys.RespawnRate = ini->ReadDouble(section, "Shield.Respawn.Rate", keys.RespawnRate);
	// Delta 4 (Phobos 0.4) renamed the two ResetTimer= RestartTimer=.
	keys.RespawnReset = ini->ReadBool(section, Series_4() ? "Shield.Respawn.RestartTimer" : "Shield.Respawn.ResetTimer",
		keys.RespawnReset);
	keys.HealDuration = ini->ReadInteger(section, "Shield.SelfHealing.Duration", keys.HealDuration);
	keys.HealAmount = ini->ReadDouble(section, "Shield.SelfHealing.Amount", keys.HealAmount);
	keys.HealRate = ini->ReadDouble(section, "Shield.SelfHealing.Rate", keys.HealRate);
	keys.HealReset = ini->ReadBool(section, Series_4() ? "Shield.SelfHealing.RestartTimer" : "Shield.SelfHealing.ResetTimer",
		keys.HealReset);
	Read_Types(ini, section, "Shield.AffectTypes", keys.Affect);
	Read_Types(ini, section, "Shield.AttachTypes", keys.Attach);
	Read_Types(ini, section, "Shield.RemoveTypes", keys.Remove);
	keys.ReplaceOnly = ini->ReadBool(section, "Shield.ReplaceOnly", keys.ReplaceOnly);
	keys.ReplaceNonRespawning = ini->ReadBool(section, "Shield.ReplaceNonRespawning", keys.ReplaceNonRespawning);
	keys.MinimumReplaceDelay = ini->ReadInteger(section, "Shield.MinimumReplaceDelay", keys.MinimumReplaceDelay);
	keys.InheritState = ini->ReadBool(section, "Shield.InheritStateOnReplace", keys.InheritState);
	if (Series_4()) {
		keys.SkipHitAnim = ini->ReadBool(section, "Shield.SkipHitAnim", keys.SkipHitAnim);
		keys.HitFlash = ini->ReadBool(section, "Shield.HitFlash", keys.HitFlash);
		if (ini->Exists(section, "Shield.ReceivedDamage.Minimum")) {
			keys.MinimumSet = true;
			keys.Minimum = ini->ReadInteger(section, "Shield.ReceivedDamage.Minimum", keys.Minimum);
		}
		if (ini->Exists(section, "Shield.ReceivedDamage.Maximum")) {
			keys.MaximumSet = true;
			keys.Maximum = ini->ReadInteger(section, "Shield.ReceivedDamage.Maximum", keys.Maximum);
		}
		keys.MinMultiplier = ini->ReadDouble(section, "Shield.ReceivedDamage.MinMultiplier", keys.MinMultiplier);
		keys.MaxMultiplier = ini->ReadDouble(section, "Shield.ReceivedDamage.MaxMultiplier", keys.MaxMultiplier);
		if (ini->Exists(section, "Shield.SelfHealing.RestartInCombat")) {
			keys.RestartInCombat = ini->ReadBool(section, "Shield.SelfHealing.RestartInCombat", keys.RestartInCombat == 1) ? 1 : 0;
		}
		keys.RestartDelay = ini->ReadInteger(section, "Shield.SelfHealing.RestartInCombatDelay", keys.RestartDelay);
		Read_Types(ini, section, "Shield.Penetrate.Types", keys.PenetrateTypes);
		Read_Types(ini, section, "Shield.Break.Types", keys.BreakTypes);
		Read_Types(ini, section, "Shield.Respawn.Types", keys.RespawnTypes);
		Read_Types(ini, section, "Shield.SelfHealing.Types", keys.HealTypes);
		keys.RemoveAll = ini->ReadBool(section, "Shield.RemoveAll", keys.RemoveAll);
	}
	if (Series_6()) {
		// Delta 6 (Phobos 0.5): Shield.Respawn.Anim=, .Weapon= for the
		// Shield.Respawn.Duration= frames.
		Delta6::Read_Anim_List(ini, section, "Shield.Respawn.Anim", keys.RespawnAnims);
		keys.RespawnWeapon = Read_Weapon(ini, section, "Shield.Respawn.Weapon", keys.RespawnWeapon);
	}
	bool const any = keys.BreakAnim != nullptr || keys.HitAnim != nullptr || keys.BreakWeapon != nullptr
		|| keys.AbsorbPercent >= 0.0 || keys.PassPercent >= 0.0 || keys.RespawnDuration > 0 || keys.HealDuration > 0
		|| !keys.Affect.empty() || !keys.Attach.empty() || !keys.Remove.empty()
		|| keys.SkipHitAnim || !keys.HitFlash || keys.MinimumSet || keys.MaximumSet || keys.MinMultiplier != 1.0
		|| keys.MaxMultiplier != 1.0 || keys.RestartInCombat >= 0 || keys.RestartDelay >= 0
		|| !keys.PenetrateTypes.empty() || !keys.BreakTypes.empty() || !keys.RespawnTypes.empty()
		|| !keys.HealTypes.empty() || keys.RemoveAll;
	if (any) {
		WarheadShields[warhead] = keys;
	} else if (found != WarheadShields.end()) {
		WarheadShields.erase(found);
	}
}

} // namespace

void Read_Shield_Warhead(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	if (Delta_Series() >= 3) {
		Read_Warhead_3(warhead, ini);
	}
	// Delta 3 (Phobos 0.3) renamed them Shield.Penetrate= and Shield.Break=.
	bool const renamed = Delta_Series() >= 3;
	char const * const penetrate = renamed ? "Shield.Penetrate" : "PenetratesShield";
	char const * const breaks = renamed ? "Shield.Break" : "BreaksShield";
	if (!ini->Exists(section, penetrate) && !ini->Exists(section, breaks)) {
		return;
	}
	unsigned & bits = WarheadBits[warhead];
	bits = (ini->ReadBool(section, penetrate, (bits & 1u) != 0) ? 1u : 0u)
		| (ini->ReadBool(section, breaks, (bits & 2u) != 0) ? 2u : 0u);
}

namespace {

// Delta 3 (Phobos 0.3): the shield's part of a blow. A berserk warhead
// passes unless ImmuneToBerserk=; Shield.Penetrate= passes; a techno under
// a temporal weapon's hold keeps its shield whole (0.3 fix); Shield.Break=
// breaks it before the damage, all of which goes on; the shield takes
// AbsorbPercent= of what its armor lets through, PassPercent= of the blow
// goes to the techno besides (the warhead's own values first); a hit
// reveals a cloaked techno (0.3 fix).
bool Takes_3(TechnoClass * techno, Shield & shield, int * damage, int distance, WarheadTypeClass * warhead)
{
	ShieldType const & type = *shield.Type;
	WarheadShield const * const found = Shield_Keys_Of(warhead);
	bool const affected = Affects(found, &type);
	WarheadShield const * const keys = affected ? found : nullptr;
	auto const bits = WarheadBits.find(warhead);
	unsigned flags = affected && bits != WarheadBits.end() ? bits->second : 0u;
	if (Series_4()) {
		// Delta 4 Shield.Penetrate.Types=, Shield.Break.Types= (Phobos 0.4).
		unsigned const raw = bits != WarheadBits.end() ? bits->second : 0u;
		flags = ((raw & 1u) != 0 && Affects_For(found, &WarheadShield::PenetrateTypes, &type) ? 1u : 0u)
			| ((raw & 2u) != 0 && Affects_For(found, &WarheadShield::BreakTypes, &type) ? 2u : 0u);
	}
	int const armor = Shield_Armor(techno, type);
	if (warhead->Psychedelic) {
		if (type.ImmuneToBerserk) {
			*damage = 0;
			return true;
		}
		return false;
	}
	if ((flags & 1u) != 0 || techno->TemporalTargetingMe != nullptr) {
		return false;
	}
	if ((flags & 2u) != 0) {
		Break(techno, shield, keys);
		return false;
	}
	if (*damage < 0) {
		if (shield.Strength >= type.Strength) {
			return false;
		}
		int const healed = -MapClass::GetTotalDamage(*damage, warhead, armor, distance);
		int const before = shield.Strength;
		shield.Strength = shield.Strength + healed < type.Strength ? shield.Strength + healed : type.Strength;
		Delta3::Note_Damage(techno, before - shield.Strength, true);
		*damage = 0;
		return true;
	}
	int taken = MapClass::GetTotalDamage(*damage, warhead, armor, distance);
	if (Series_6() && taken > 0 && (type.ApplyArmorMult >= 0 ? type.ApplyArmorMult == 1 : ShieldArmorMult)) {
		// Delta 6 ApplyArmorMult= (Phobos 0.5): divided by the techno's
		// armour multipliers as its own damage is (the house's, its own and
		// the attached effects'; not veterancy's, modelled), at least 1.
		double const product = techno->Owner->GetArmorMultiplier(techno->GetTechnoType()) * techno->ArmorMultiplier
			* Gamma4::Effect_Armor(techno) * Delta4::Attached_Armor(techno, warhead);
		if (product > 0.0 && product != 1.0) {
			int const divided = static_cast<int>(taken / product);
			taken = divided < 1 ? 1 : divided;
		}
	}
	if (taken <= 0) {
		*damage = 0;
		return true;
	}
	double const absorb = keys != nullptr && keys->AbsorbPercent >= 0.0 ? keys->AbsorbPercent : type.AbsorbPercent;
	double const pass = keys != nullptr && keys->PassPercent >= 0.0 ? keys->PassPercent : type.PassPercent;
	int const passed = static_cast<int>(*damage * pass);
	int const absorbed = static_cast<int>(taken * absorb);
	// Delta 4 ReceivedDamage.Minimum=/Maximum= (the warhead's
	// Shield.ReceivedDamage.* first, times its multipliers; Phobos 0.4):
	// what the shield takes; what goes on past it is still counted from
	// the blow before.
	int dealt = absorbed;
	if (Series_4()) {
		double low = keys != nullptr && keys->MinimumSet ? keys->Minimum : type.MinimumDamage;
		double high = keys != nullptr && keys->MaximumSet ? keys->Maximum : type.MaximumDamage;
		if (keys != nullptr) {
			low *= keys->MinMultiplier;
			high *= keys->MaxMultiplier;
		}
		// The maximum last (a Minimum= above the Maximum= gives the maximum).
		double held = absorbed < low ? low : static_cast<double>(absorbed);
		held = held > high ? high : held;
		dealt = held >= static_cast<double>(INT_MAX) ? INT_MAX : held <= static_cast<double>(INT_MIN) ? INT_MIN
			: static_cast<int>(held);
	}
	// Delta 4 Shield.SkipHitAnim= (Phobos 0.4): none.
	if (!(Series_4() && found != nullptr && found->SkipHitAnim)) {
		Play_At(keys != nullptr && keys->HitAnim != nullptr ? Delta6::One_Of(keys->HitAnim, keys->HitAnims)
			: Delta6::One_Of(type.HitAnim, type.HitAnims), techno);
	}
	// Delta 4 HitFlash=, the warhead's Shield.HitFlash= (Phobos 0.4).
	if (Series_4() && type.HitFlash && (found == nullptr || found->HitFlash)) {
		Hit_Flash(techno, type, dealt);
	}
	if (!Gamma10::Stays_Cloaked(false, absorbed)) {
		techno->Reveal();
	}
	if (Series_4() && dealt > 0) {
		Restart_In_Combat(shield, keys);
	}
	if (dealt < shield.Strength) {
		shield.Strength -= dealt > 0 ? dealt : 0;
		Delta3::Note_Damage(techno, dealt > 0 ? dealt : 0, true);
		*damage = passed;
		return passed <= 0;
	}
	int const residual = absorbed - shield.Strength;
	Delta3::Note_Damage(techno, shield.Strength, true);
	Break(techno, shield, keys);
	int rest = 0;
	if (!type.AbsorbOverDamage && residual > 0) {
		// Modelled: as Delta 2's, the share of the blow the shield did not
		// take goes on.
		rest = static_cast<int>(static_cast<long long>(*damage) * residual / taken);
	}
	*damage = passed + rest;
	return *damage <= 0;
}

} // namespace

bool Shield_Takes(TechnoClass * techno, int * damage, int distance, WarheadTypeClass * warhead, bool ignoreDefenses)
{
	if (!In_Series() || techno == nullptr || damage == nullptr || warhead == nullptr || (Owners.empty() && Shields.empty())) {
		return false;
	}
	Shield * const shield = Ensure(techno);
	if (shield == nullptr || shield->Broken || shield->Offline || ignoreDefenses) {
		return false;
	}
	if (Series_3()) {
		return Takes_3(techno, *shield, damage, distance, warhead);
	}
	auto const bits = WarheadBits.find(warhead);
	unsigned const keys = bits != WarheadBits.end() ? bits->second : 0u;
	if ((keys & 1u) != 0) {
		return false; // PenetratesShield=
	}
	ShieldType const & type = *shield->Type;
	if (*damage < 0) {
		// Healing: the shield's while it is not full.
		if (shield->Strength >= type.Strength) {
			return false;
		}
		int const healed = -MapClass::GetTotalDamage(*damage, warhead, type.Armor, distance);
		int const before = shield->Strength;
		shield->Strength = shield->Strength + healed < type.Strength ? shield->Strength + healed : type.Strength;
		Delta3::Note_Damage(techno, before - shield->Strength, true);
		*damage = 0;
		return true;
	}
	int const taken = MapClass::GetTotalDamage(*damage, warhead, type.Armor, distance);
	if (taken <= 0 && (keys & 2u) == 0) {
		*damage = 0; // its armor turns it
		return true;
	}
	Play_At(Delta6::One_Of(type.HitAnim, type.HitAnims), techno);
	bool const breaks = (keys & 2u) != 0 || taken >= shield->Strength;
	if (!breaks) {
		shield->Strength -= taken;
		Delta3::Note_Damage(techno, taken, true);
		*damage = 0;
		return true;
	}
	int const residual = taken - shield->Strength;
	Delta3::Note_Damage(techno, shield->Strength, true);
	Break(techno, *shield);
	if (type.AbsorbOverDamage || residual <= 0) {
		*damage = 0;
		return true;
	}
	// Modelled: the share of the blow the shield did not take goes on, as
	// the warhead's own damage, to the techno's armor.
	*damage = static_cast<int>(static_cast<long long>(*damage) * residual / taken);
	return false;
}

namespace {

// Delta 6 SelfHealing.EnabledBy= (Phobos 0.5): whether the owner has a
// building of one of the types (OwnedBuildingTypes); always without the
// key.
bool Enabled_By(TechnoClass const * techno, ShieldType const & type)
{
	if (type.EnabledBy.empty()) {
		return true;
	}
	HouseClass * const owner = techno->Owner;
	if (owner == nullptr) {
		return false;
	}
	for (BuildingTypeClass const * const building : type.EnabledBy) {
		if (building != nullptr && owner->OwnedBuildingTypes.GetItemCount(building->ArrayIndex) > 0) {
			return true;
		}
	}
	return false;
}

// Delta 6 Respawn.Anim=, Respawn.Weapon= (Phobos 0.5; the warhead's
// Shield.Respawn.Anim=/.Weapon= first while its duration runs): one of the
// animations at random where the techno is; the weapon fired at it.
// Modelled: the weapon goes off on the shield's next update, as
// BreakWeapon=, not within the respawn.
void Respawned(TechnoClass const * techno, Shield & shield)
{
	ShieldType const & type = *shield.Type;
	bool const timed = shield.RespawnBy.Until > Unsorted::CurrentFrame;
	std::vector<AnimTypeClass *> const & anims = timed && !shield.RespawnBy.Anims.empty() ? shield.RespawnBy.Anims
		: type.RespawnAnims;
	Play_At(Delta6::Pick_Anim(anims), techno);
	WeaponTypeClass * const weapon = timed && shield.RespawnBy.Weapon != nullptr ? shield.RespawnBy.Weapon
		: type.RespawnWeapon;
	if (weapon != nullptr) {
		shield.Pending = weapon;
	}
}

} // namespace

void Update_Shield(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || (Owners.empty() && Shields.empty())) {
		return;
	}
	if (Series_3() && techno->IsSinking && !Shields.empty()) {
		// Delta 3 (Phobos 0.3 fix): a sinking techno's shield goes at once.
		auto const found = Shields.find(techno);
		if (found != Shields.end() && !found->second.Removed) {
			Drop_Idle(found->second);
			found->second = Shield{};
			found->second.Removed = true;
		}
	}
	Shield * shield = Ensure(techno);
	if (shield == nullptr) {
		auto const found = Shields.find(techno);
		if (found != Shields.end() && !found->second.Removed) {
			Drop_Idle(found->second);
			Shields.erase(found);
		}
		return;
	}
	if (shield->Pending != nullptr) {
		WeaponTypeClass * const weapon = shield->Pending;
		shield->Pending = nullptr;
		Fire_Break_Weapon(techno, weapon);
		shield = techno->IsAlive ? Ensure(techno) : nullptr;
		if (shield == nullptr) {
			return;
		}
	}
	ShieldType const & type = *shield->Type;
	int const now = Unsorted::CurrentFrame;
	if (Series_3()) {
		// A warhead's timed values over: the running timers to the type's.
		// Delta 4 (Phobos 0.4): as far through as they were.
		if (shield->RespawnBy.Until >= 0 && now >= shield->RespawnBy.Until) {
			shield->RespawnBy = Timed{};
			if (Series_4()) {
				Retime(shield->RespawnStart, shield->RespawnFrame, Rate_Frames(type.RespawnRate));
			} else {
				shield->RespawnFrame = shield->RespawnStart + Rate_Frames(type.RespawnRate);
			}
		}
		if (shield->HealBy.Until >= 0 && now >= shield->HealBy.Until) {
			shield->HealBy = Timed{};
			if (Series_4()) {
				Retime(shield->HealStart, shield->HealFrame, Rate_Frames(type.SelfHealingRate));
			} else {
				shield->HealFrame = shield->HealStart + Rate_Frames(type.SelfHealingRate);
			}
		}
	}
	double const respawn = Series_3() ? Respawn_Amount(*shield) : type.Respawn;
	double const selfHealing = Series_3() ? Heal_Amount(*shield) : type.SelfHealing;
	double const healRate = Series_3() ? Heal_Rate(*shield) : type.SelfHealingRate;
	shield->Offline = Is_Offline(techno, type);
	bool const temporal = techno->TemporalTargetingMe != nullptr;
	// Delta 6 SelfHealing.EnabledBy= (Phobos 0.5): no self-healing and no
	// respawn while the owner has none of those buildings. Modelled: held
	// as while offline, the timers running on.
	bool const enabled = !Series_6() || Enabled_By(techno, type);
	if (shield->Broken) {
		if (respawn != 0.0 && now >= shield->RespawnFrame && !shield->Offline && enabled) {
			int const amount = Amount(respawn, type.Strength);
			shield->Strength = amount < type.Strength ? amount : type.Strength;
			shield->Broken = shield->Strength <= 0;
			shield->HealStart = now;
			shield->HealFrame = now + Rate_Frames(healRate);
			if (Series_6()) {
				Respawned(techno, *shield);
			}
		}
	} else if (selfHealing != 0.0 && !shield->Offline && enabled && now >= shield->HealFrame) {
		int const amount = Amount(selfHealing, type.Strength);
		int const healed = shield->Strength + amount;
		shield->Strength = healed > type.Strength ? type.Strength : healed < 0 ? 0 : healed;
		shield->HealStart = now;
		shield->HealFrame = now + (Rate_Frames(healRate) > 0 ? Rate_Frames(healRate) : 1);
		if (shield->Strength <= 0) {
			Break(techno, *shield);
		}
	}
	// The idle animation while it stands, on the map (Delta 3: by its
	// condition, and not under the ground, 0.3 fix).
	AnimTypeClass * const idle = Idle_Type(techno, *shield);
	bool const underground = Series_3() && techno->InWhichLayer() == Layer::Underground;
	bool const shown = !shield->Broken && idle != nullptr && techno->IsOnMap && !techno->InLimbo && !underground;
	if (!shown) {
		Drop_Idle(*shield);
		return;
	}
	if (Anim_Present(shield->Idle) && shield->IdleType != idle) {
		Drop_Idle(*shield);
	}
	if (!Anim_Present(shield->Idle)) {
		CoordStruct at;
		techno->GetCoords(&at);
		shield->IdleType = idle;
		shield->Idle = GameNew<AnimClass>(idle, at, 0, 1, 0x600u, 0, false);
		if (shield->Idle == nullptr) {
			return;
		}
		shield->Idle->RemainingIterations = 0xFF; // loops on
		shield->Idle->SetOwnerObject(techno);
	}
	unsigned const action = shield->Offline ? type.Offline : temporal ? type.Temporal : ActionNone;
	shield->Idle->Invisible = (action & ActionHides) != 0;
	shield->Idle->UnderTemporal = (action & ActionTemporal) != 0;
	shield->Idle->Paused = (action & ActionPaused) != 0;
}

int Armor_Of(ObjectClass const * object, int armor, WarheadTypeClass const * warhead)
{
	if (object == nullptr || Shields.empty()
		|| (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return armor;
	}
	Shield const * const shield = Shield_Of(static_cast<TechnoClass const *>(object));
	if (shield == nullptr || shield->Broken || shield->Offline) {
		return armor;
	}
	auto const bits = warhead != nullptr ? WarheadBits.find(warhead) : WarheadBits.end();
	if (bits != WarheadBits.end() && (bits->second & 1u) != 0
		&& !(Series_4() && !Affects_For(Shield_Keys_Of(warhead), &WarheadShield::PenetrateTypes, shield->Type))) {
		return armor; // PenetratesShield= aims at the techno
	}
	// Delta 4 InheritArmorFromTechno= (Phobos 0.4), Delta 6's lists.
	return Inherits(static_cast<TechnoClass const *>(object), *shield->Type) ? armor : shield->Type->Armor;
}

namespace {

// Delta 3's pip frame: the type's own (its value for the condition, else
// its first), then [AudioVisual]'s, then the sixth (buildings) or the
// seventeenth.
int Pip_Frame(ShieldType const & type, bool building, int condition)
{
	int const (&own)[3] = building ? type.BuildingPips : type.Pips;
	int const (&global)[3] = building ? BuildingPipFrames : PipFrames;
	if (own[condition] >= 0) {
		return own[condition];
	}
	if (own[0] >= 0) {
		return own[0];
	}
	if (global[condition] >= 0) {
		return global[condition];
	}
	if (global[0] >= 0) {
		return global[0];
	}
	return building ? 5 : 16;
}

SHPStruct * Background_Of(ShieldType const & type)
{
	std::string const & name = !type.Background.empty() ? type.Background : PipBackground;
	if (name.empty()) {
		return FileSystem::PIPBRD_SHP;
	}
	auto const found = Backgrounds.find(name);
	if (found != Backgrounds.end()) {
		return found->second;
	}
	bool owned = false;
	SHPStruct * const shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name.c_str(), owned));
	Backgrounds[name] = shape;
	return shape;
}

} // namespace

void Draw_Shield(TechnoClass const * techno, Point2D const * location, RectangleStruct const * bounds, int top)
{
	Shield const * const shield = Shield_Of(techno);
	if (shield == nullptr || location == nullptr || FileSystem::PIPS_SHP == nullptr) {
		return;
	}
	ShieldType const & type = *shield->Type;
	double const share = type.Strength > 0 ? static_cast<double>(shield->Strength) / type.Strength : 0.0;
	bool const building = techno->WhatAmI() == AbstractType::Building;
	int const (&frames)[3] = building ? BuildingPipFrames : PipFrames;
	// Delta 4 (Phobos 0.4): the type's thresholds.
	int const condition = Shield_Condition(*shield);
	// Buildings the fifth frame, the others the sixteenth (Phobos'
	// defaults; frames counted from 1). Delta 3: the type's own first, the
	// sixth and seventeenth.
	int const frame = Series_3() ? Pip_Frame(type, building, condition)
		: frames[condition] >= 0 ? frames[condition] : building ? 4 : 15;
	bool const infantry = techno->WhatAmI() == AbstractType::Infantry;
	int const most = building ? 0 : infantry ? 8 : 17;
	auto const draw = [&](SHPStruct * shape, int index, Point2D const & where) {
		CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, shape, index, &where, bounds, 0x600, nullptr, 0, 0,
			1000, 0, nullptr, 0, 0, 0);
	};
	// Modelled: the bar four pixels over the health bar (top), its
	// bracket pipbrd.shp's third or fourth frame when it has them,
	// BracketDelta= more.
	int const y = location->Y + top - 4 - type.BracketDelta;
	if (building) {
		return; // drawn by Draw_Building_Shield
	}
	if (Series_6() && type.HideIfNoStrength && shield->Strength <= 0) {
		// Delta 6 Pips.HideIfNoStrength= (Phobos 0.5): no bracket for a
		// spent shield (and no pips).
		return;
	}
	if (Series_3()) {
		// Delta 3 Pips.Background= (the type's, [AudioVisual]'s, pipbrd.shp):
		// the fourth frame for infantry, the third for others, else the
		// second and first.
		SHPStruct * const background = Background_Of(type);
		if (techno->IsSelected && background != nullptr && background->Frames > 0) {
			int const index = background->Frames > 3 ? (infantry ? 3 : 2) : background->Frames > 1 && infantry ? 1 : 0;
			draw(background, index, Point2D{location->X + (infantry ? 11 : 1), y - 1});
		}
	} else if (techno->IsSelected && FileSystem::PIPBRD_SHP != nullptr && FileSystem::PIPBRD_SHP->Frames > 3) {
		draw(FileSystem::PIPBRD_SHP, infantry ? 3 : 2,
			Point2D{location->X + (infantry ? 11 : 1), y - 1});
	}
	int filled = static_cast<int>(share * most);
	if (filled < 1 && shield->Strength > 0) {
		filled = 1;
	}
	int const left = infantry ? -5 : -15;
	for (int i = 0; i < filled; ++i) {
		draw(FileSystem::PIPS_SHP, frame, Point2D{location->X + left + i * 2, y});
	}
}

void Draw_Building_Shield(TechnoClass const * techno, Point2D const & start, int bars, RectangleStruct const * bounds)
{
	Shield const * const shield = Shield_Of(techno);
	if (shield == nullptr || FileSystem::PIPS_SHP == nullptr || bars <= 0) {
		return;
	}
	ShieldType const & type = *shield->Type;
	if (Series_6() && type.HideIfNoStrength && shield->Strength <= 0) {
		// Delta 6 Pips.HideIfNoStrength= (Phobos 0.5): no line of empty
		// pips for a spent shield.
		return;
	}
	double const share = type.Strength > 0 ? static_cast<double>(shield->Strength) / type.Strength : 0.0;
	// Delta 4 (Phobos 0.4): the type's thresholds.
	int const condition = Shield_Condition(*shield);
	int const frame = Series_3() ? Pip_Frame(type, true, condition)
		: BuildingPipFrames[condition] >= 0 ? BuildingPipFrames[condition] : 4;
	// Delta 3 Pips.Building.Empty= (the type's, then [AudioVisual]'s).
	int const empty = Series_3() ? (type.BuildingEmpty >= 0 ? type.BuildingEmpty : BuildingEmptyFrame) : 0;
	int filled = static_cast<int>(share * bars);
	if (filled < 1 && shield->Strength > 0) {
		filled = 1;
	}
	// Modelled: the building's line of pips four pixels higher, an empty
	// pip (frame 0) where the shield is spent.
	int const y = start.Y - 4 - type.BracketDelta;
	for (int i = 0; i < bars; ++i) {
		Point2D const where{start.X - i * 4, y + i * 2};
		CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, FileSystem::PIPS_SHP, i < filled ? frame : empty, &where,
			bounds, 0x600, nullptr, 0, 0, 1000, 0, nullptr, 0, 0, 0);
	}
}

void Convert_Shield(TechnoClass const * from, TechnoClass const * to)
{
	if (!In_Series() || from == nullptr || to == nullptr) {
		return;
	}
	if (Series_3()) {
		// Delta 3 AllowTransfer= (unset: a shield a warhead attached): the
		// shield itself goes along, whatever the new type has.
		auto const carried = Shields.find(from);
		if (carried != Shields.end() && !carried->second.Removed && carried->second.Type != nullptr) {
			Shield const & shield = carried->second;
			bool const transfer = shield.Type->AllowTransfer >= 0 ? shield.Type->AllowTransfer == 1 : shield.Attached;
			if (transfer) {
				Shield moved = shield;
				moved.Idle = nullptr;
				moved.Attached = true;
				auto const other = Shields.find(to);
				if (other != Shields.end()) {
					Drop_Idle(other->second);
				}
				Shields[to] = moved;
				Kept.erase(to);
				return;
			}
		}
	}
	auto const found = Shields.find(from);
	double share = -1.0;
	if (found != Shields.end() && found->second.Type != nullptr && found->second.Type->Strength > 0) {
		share = found->second.Broken ? 0.0 : static_cast<double>(found->second.Strength) / found->second.Type->Strength;
	} else {
		auto const kept = Kept.find(from);
		if (kept != Kept.end()) {
			share = kept->second;
		}
	}
	if (share < 0.0) {
		return;
	}
	// The new one takes the share when its type has a shield, else keeps
	// it until a conversion back.
	Kept[to] = share;
	auto const other = Shields.find(to);
	if (other != Shields.end()) {
		Drop_Idle(other->second);
		Shields.erase(other);
	}
}

void Forget_Shield(TechnoClass const * techno)
{
	if (Shields.empty() && Kept.empty()) {
		return;
	}
	auto const found = Shields.find(techno);
	if (found != Shields.end()) {
		Drop_Idle(found->second);
		Shields.erase(found);
	}
	Kept.erase(techno);
}

int Shield_Strength(TechnoClass const * techno)
{
	Shield const * const shield = Shield_Of(techno);
	return shield != nullptr ? shield->Strength : -1;
}

bool Shield_Numbers(TechnoClass const * techno, int * strength, int * maximum, int * condition)
{
	Shield const * const shield = Shields.empty() ? nullptr : Shield_Of(techno);
	if (shield == nullptr || shield->Type == nullptr) {
		return false;
	}
	*strength = shield->Strength;
	*maximum = shield->Type->Strength;
	*condition = Shield_Condition(*shield);
	return true;
}

bool Shield_Tint(TechnoClass const * techno, int * color, double * intensity, int * houses)
{
	Shield const * const shield = Shields.empty() ? nullptr : Shield_Of(techno);
	if (shield == nullptr || shield->Broken || shield->Removed || shield->Type == nullptr
		|| (shield->Type->TintColor < 0 && shield->Type->TintIntensity == 0.0)) {
		return false;
	}
	*color = shield->Type->TintColor;
	*intensity = shield->Type->TintIntensity;
	*houses = shield->Type->TintHouses;
	return true;
}

char const * Shield_Type_Name(TechnoClass const * techno)
{
	Shield const * const shield = Shields.empty() ? nullptr : Shield_Of(techno);
	if (shield == nullptr || shield->Broken || shield->Removed || shield->Type == nullptr) {
		return nullptr;
	}
	return shield->Type->Name.c_str();
}

void Shield_Warhead_Hit(WarheadTypeClass const * warhead, TechnoClass * techno)
{
	if (!In_Series() || !Series_3() || techno == nullptr) {
		return;
	}
	WarheadShield const * const keys = Shield_Keys_Of(warhead);
	if (keys == nullptr) {
		return;
	}
	// Modelled: "positive Verses" as damage through the techno's armor;
	// Delta 4 (Phobos 0.4): a non-zero Verses= (EffectsRequireVerses=),
	// through the shield's armor where it stands in the way.
	TechnoTypeClass const * const technoType = techno->GetTechnoType();
	if (technoType == nullptr) {
		return;
	}
	if (Delta4::In_Series()) {
		if (!Delta4::Effects_Reach(warhead, techno)) {
			return;
		}
	} else if (MapClass::GetTotalDamage(100, const_cast<WarheadTypeClass *>(warhead), technoType->Armor, 0) <= 0) {
		return;
	}
	int const now = Unsorted::CurrentFrame;
	Shield * shield = Ensure(techno);
	int removedAt = -1;
	double oldShare = -1.0;
	bool oldBroken = false;
	if (shield != nullptr) {
		for (std::size_t i = 0; i < keys->Remove.size() && removedAt < 0; ++i) {
			if (keys->Remove[i] == shield->Type) {
				removedAt = static_cast<int>(i);
			}
		}
		// Delta 4 Shield.RemoveAll= (Phobos 0.4): any type, replaced by the
		// first Shield.AttachTypes= one.
		if (removedAt < 0 && Series_4() && keys->RemoveAll) {
			removedAt = 0;
		}
		oldShare = shield->Type->Strength > 0 ? static_cast<double>(shield->Strength) / shield->Type->Strength : 0.0;
		oldBroken = shield->Broken;
		if (removedAt >= 0) {
			Drop_Idle(*shield);
			*shield = Shield{};
			shield->Removed = true;
			shield = nullptr;
		}
	}
	if (!keys->Attach.empty()) {
		ShieldType const * attach = nullptr;
		if (keys->ReplaceOnly) {
			// The type at the removed one's place (the last one past the end).
			if (removedAt >= 0) {
				std::size_t const last = keys->Attach.size() - 1;
				attach = keys->Attach[static_cast<std::size_t>(removedAt) < last ? static_cast<std::size_t>(removedAt) : last];
			}
		} else if (shield == nullptr) {
			attach = keys->Attach[0];
		} else if (keys->ReplaceNonRespawning && shield->Broken && Respawn_Amount(*shield) == 0.0
			&& now - shield->BrokenFrame >= keys->MinimumReplaceDelay) {
			attach = keys->Attach[0];
		}
		if (attach != nullptr) {
			Shield fresh;
			fresh.Type = attach;
			fresh.Attached = true;
			fresh.Strength = Starting_Strength(*attach);
			if (keys->InheritState && oldShare >= 0.0) {
				fresh.Strength = oldBroken ? 0 : static_cast<int>(oldShare * attach->Strength);
				fresh.Broken = fresh.Strength <= 0;
				if (fresh.Broken) {
					fresh.Strength = 0;
					fresh.BrokenFrame = now;
					fresh.RespawnStart = now;
					fresh.RespawnFrame = now + Rate_Frames(attach->RespawnRate);
				}
			}
			fresh.HealStart = now;
			fresh.HealFrame = now + Rate_Frames(attach->SelfHealingRate);
			if (shield != nullptr) {
				Drop_Idle(*shield);
			}
			Shields[techno] = fresh;
			shield = &Shields[techno];
		}
	}
	if (shield == nullptr) {
		return;
	}
	// Delta 4 Shield.Respawn.Types=, Shield.SelfHealing.Types= (Phobos 0.4).
	bool const respawns = Series_4() ? Affects_For(keys, &WarheadShield::RespawnTypes, shield->Type) : Affects(keys, shield->Type);
	bool const heals = Series_4() ? Affects_For(keys, &WarheadShield::HealTypes, shield->Type) : respawns;
	if (keys->RespawnDuration > 0 && respawns) {
		Apply_Timed(shield->RespawnBy, keys->RespawnDuration, keys->RespawnRate, keys->RespawnAmount, keys->RespawnReset,
			shield->Type->RespawnRate, shield->RespawnStart, shield->RespawnFrame);
		if (Series_6()) {
			// Delta 6 Shield.Respawn.Anim=, .Weapon= (Phobos 0.5).
			shield->RespawnBy.Anims = keys->RespawnAnims;
			shield->RespawnBy.Weapon = keys->RespawnWeapon;
		}
	}
	if (keys->HealDuration > 0 && heals) {
		Apply_Timed(shield->HealBy, keys->HealDuration, keys->HealRate, keys->HealAmount, keys->HealReset,
			shield->Type->SelfHealingRate, shield->HealStart, shield->HealFrame);
	}
}

bool Has_Shield_Keys(WarheadTypeClass const * warhead)
{
	return Shield_Keys_Of(warhead) != nullptr;
}

bool Shield_Wants_Heal(ObjectClass const * target, WarheadTypeClass const * warhead)
{
	if (!In_Series() || !Series_3() || target == nullptr || Shields.empty()
		|| (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return false;
	}
	Shield const * const shield = Shield_Of(static_cast<TechnoClass const *>(target));
	if (shield == nullptr || shield->Broken || shield->Offline || shield->Strength >= shield->Type->Strength) {
		return false;
	}
	auto const bits = warhead != nullptr ? WarheadBits.find(warhead) : WarheadBits.end();
	return bits == WarheadBits.end() || (bits->second & 1u) == 0; // not Shield.Penetrate=
}

void Reset_Shields()
{
	Types.clear();
	Owners.clear();
	WarheadBits.clear();
	Shields.clear();
	Kept.clear();
	WarheadShields.clear();
	PipBackground.clear();
	BuildingEmptyFrame = 0;
	ShieldYellow = -1.0;
	ShieldRed = -1.0;
	ShieldArmorMult = false;
	for (int i = 0; i < 3; ++i) {
		PipFrames[i] = -1;
		BuildingPipFrames[i] = -1;
	}
}

} // namespace Delta2
} // namespace Library
