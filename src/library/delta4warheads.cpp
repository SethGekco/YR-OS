// Library Delta 4 (Phobos 0.4): the detonation's warhead and weapon keys
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [Warhead] AnimList.CreateAll= (every AnimList= entry, not the one
// picked), AnimList.CreationInterval= (that many detonations without the
// animations between two that make them; the firer's type counts for all
// its warheads, a warhead with no firer for itself), AnimList.ScatterMin=
// and .ScatterMax= (each animation a random distance in that range, in
// cells, from the detonation, in a random direction) and the same four
// for SplashList=; CreateAnimsOnZeroDamage= (an animation for a
// detonation of no damage; gamemd none); Conventional.IgnoreUnits= (a
// Conventional= warhead that hit a surface ship splashes as on water).
// Critical hits: Crit.AffectsHouses= (default all; seen from the firer's
// house), Crit.Warhead.FullDetonation= (yes: Crit.Warhead= goes off as a
// projectile's detonation on the target; no: as Delta 3's, area damage,
// its animation and the library's warhead keys), Crit.AnimList.CreateAll=
// (as AnimList.CreateAll= unless set; with Crit.AnimOnAffectedTargets=
// neither it nor Crit.AnimList.PickRandom= falls back to the AnimList=
// keys), Crit.ActiveChanceAnims= (one of them at the detonation whenever
// Crit.Chance= is above 0) and [ShieldType] ImmuneToCrit= (no critical hit
// while that shield stands). DebrisAnims= (in MetallicDebris='s place for
// a warhead with no DebrisTypes=), Debris.Conventional= (no debris on a
// water cell). Rocker.AmplitudeOverride= (in the damage's place) and
// Rocker.AmplitudeMultiplier= (times either).
// [Weapon] AmbientDamage.Warhead= (the ambient damage's warhead, gamemd's
// the weapon's), AmbientDamage.IgnoreTarget= (not on the weapon's own
// target); ExtraWarheads= with .DamageOverrides=, .DetonationChances= and
// .FullDetonation= (each list's last value for the entries past its end;
// empty: the weapon's Damage=, always, yes), each after the projectile's
// own detonation at its point.
// gamemd fixes of 0.4: a warhead's debris count is drawn up to MaxDebris=
// (gamemd MaxDebris - 1); a railgun's AmbientDamage= still reaches what
// the line passed when it meets the ground (gamemd: nothing).
// Modelled: an animation in both AnimList= and the splash list counts as
// AnimList='s; the interval counts are not in saved games; the full
// detonation's projectile is [Invisible] if listed, else the first one;
// scatter directions are 256 steps of the game's sine table.

#include "library/delta4.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma9.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/stricmp.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct AnimKeys
{
	bool CreateAll = false;
	int Interval = 0;
	double ScatterMin = 0.0;
	double ScatterMax = 0.0;
};

struct WarheadKeys
{
	AnimKeys List;   // AnimList.*
	AnimKeys Splash; // SplashList.*
	bool ZeroDamage = false;  // CreateAnimsOnZeroDamage=
	bool IgnoreUnits = false; // Conventional.IgnoreUnits=
	int CritHouses = Delta3::HousesAll; // Crit.AffectsHouses=
	bool CritFull = true;               // Crit.Warhead.FullDetonation=
	int CritCreateAll = -1;             // Crit.AnimList.CreateAll= (-1: unset)
	std::vector<AnimTypeClass *> CritActive; // Crit.ActiveChanceAnims=
	std::vector<AnimTypeClass *> Debris;     // DebrisAnims=
	bool DebrisConventional = false;         // Debris.Conventional=
	double RockerMultiplier = 1.0;           // Rocker.AmplitudeMultiplier=
	bool RockerOverridden = false;
	int RockerOverride = 0;                  // Rocker.AmplitudeOverride=
};

struct WeaponKeys
{
	WarheadTypeClass * AmbientWarhead = nullptr; // AmbientDamage.Warhead=
	bool AmbientIgnoreTarget = false;            // AmbientDamage.IgnoreTarget=
	std::vector<WarheadTypeClass *> Extra;       // ExtraWarheads=
	std::vector<int> ExtraDamage;                // .DamageOverrides=
	std::vector<double> ExtraChance;             // .DetonationChances=
	std::vector<bool> ExtraFull;                 // .FullDetonation=
};

std::unordered_map<WarheadTypeClass const *, WarheadKeys> warheads;
std::unordered_map<WeaponTypeClass const *, WeaponKeys> weapons;
std::unordered_set<std::string> critImmuneShields; // [ShieldType] ImmuneToCrit=yes
// Detonations left before the next animations: by the firer's type (or the
// warhead) and the list (1 the splash list).
std::map<std::pair<void const *, int>, int> intervals;
int depth = 0; // full detonations under way

WarheadKeys const * Keys_Of(WarheadTypeClass const * warhead)
{
	if (warheads.empty() || warhead == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = warheads.find(warhead);
	return found != warheads.end() ? &found->second : nullptr;
}

WeaponKeys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (weapons.empty() || weapon == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() ? &found->second : nullptr;
}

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

// The comma-separated entries of `value`, trimmed.
std::vector<char *> Entries(char * value)
{
	std::vector<char *> entries;
	char * cursor = value;
	while (cursor != nullptr) {
		char * const comma = std::strchr(cursor, ',');
		if (comma != nullptr) {
			*comma = '\0';
		}
		entries.push_back(Trim(cursor));
		cursor = comma != nullptr ? comma + 1 : nullptr;
	}
	return entries;
}

bool Is_None(char const * name)
{
	return *name == '\0' || Platform_Stricmp(name, "none") == 0;
}

void Read_Anims(INIClass * ini, char const * section, char const * key, std::vector<AnimTypeClass *> & list)
{
	char value[512];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return;
	}
	list.clear();
	for (char * const name : Entries(value)) {
		if (!Is_None(name)) {
			if (AnimTypeClass * const type = AnimTypeClass::FindOrAllocate(name)) {
				list.push_back(type);
			}
		}
	}
}

// "0.25" or "25%".
double Share(char * text)
{
	std::size_t const length = std::strlen(text);
	double const number = Delta_Number(text, nullptr);
	return length > 0 && text[length - 1] == '%' ? number / 100.0 : number;
}

bool Yes(char const * text)
{
	char const first = text[0];
	return first == '1' || first == 'y' || first == 'Y' || first == 't' || first == 'T';
}

void Read_Anim_Keys(INIClass * ini, char const * section, char const * prefix, AnimKeys & keys)
{
	std::string const base = prefix;
	keys.CreateAll = ini->ReadBool(section, (base + ".CreateAll").c_str(), keys.CreateAll);
	keys.Interval = ini->ReadInteger(section, (base + ".CreationInterval").c_str(), keys.Interval);
	keys.ScatterMin = ini->ReadDouble(section, (base + ".ScatterMin").c_str(), keys.ScatterMin);
	keys.ScatterMax = ini->ReadDouble(section, (base + ".ScatterMax").c_str(), keys.ScatterMax);
}

bool Listed(DynamicVectorClass<AnimTypeClass *> const & list, AnimTypeClass const * type)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == type) {
			return true;
		}
	}
	return false;
}

// The splash list a Conventional= warhead uses on water: its own
// SplashList= (Delta 2), else the rules'.
std::vector<AnimTypeClass *> Splash_List(WarheadTypeClass const * warhead)
{
	std::vector<AnimTypeClass *> list;
	for (int i = 0; AnimTypeClass * const type = Delta2::Splash_At(warhead, i); ++i) {
		list.push_back(type);
	}
	if (list.empty() && RulesClass::Instance != nullptr) {
		DynamicVectorClass<AnimTypeClass *> const & rules = RulesClass::Instance->SplashList;
		list.assign(rules.Items, rules.Items + rules.Count);
	}
	return list;
}

// `where` moved a random distance of the keys' range in a random direction.
CoordStruct Scattered(CoordStruct const & where, AnimKeys const & keys)
{
	if (keys.ScatterMin <= 0.0 && keys.ScatterMax <= 0.0) {
		return where;
	}
	Randomizer & random = ScenarioClass::Instance->Random;
	int const low = FPU::Ftol(FPU::Chop_Multiply(keys.ScatterMin, 256.0));
	int const high = FPU::Ftol(FPU::Chop_Multiply(keys.ScatterMax, 256.0));
	int const distance = random.RandomRanged(low < high ? low : high, low < high ? high : low);
	double const angle = FPU::Chop_Multiply(static_cast<double>(random.RandomRanged(0, 255)), 6.283185307179586 / 256.0);
	CoordStruct at = where;
	at.X += FPU::Ftol(FPU::Chop_Multiply(Math::cos(angle), static_cast<double>(distance)));
	at.Y += FPU::Ftol(FPU::Chop_Multiply(Math::sin(angle), static_cast<double>(distance)));
	return at;
}

WarheadTypeClass const * Detonating = nullptr; // Detonation_Anims' warhead, for Delta 6's ZAdjust

// An animation of the detonation: as gamemd's warhead animation
// (`explosion`, its invoker noted; Delta 6 (Phobos 0.5): the warhead's
// AnimZAdjust=) or as a critical hit's.
void Make_Anim(AnimTypeClass * type, CoordStruct const & at, HouseClass * house, TechnoClass * invoker, bool explosion)
{
	AnimClass * const made = explosion
		? GameNew<AnimClass>(type, at, 0, 1, 0x2600u,
			  Delta6::Warhead_Anim_ZAdjust(Detonating, Game::GetExplosionZAdjust(at)), false)
		: GameNew<AnimClass>(type, at, 0, 1, 0x600u, 0, false);
	if (house != nullptr) {
		Delta3::Own_Anim(made, house);
	}
	if (explosion) {
		Delta3::Anim_Invoker(made, invoker, house);
	}
}

BulletTypeClass * Dummy_Projectile()
{
	BulletTypeClass * first = nullptr;
	for (int i = 0; i < BulletTypeClass::Array.Count; ++i) {
		BulletTypeClass * const type = BulletTypeClass::Array.Items[i];
		if (type == nullptr) {
			continue;
		}
		if (Platform_Stricmp(type->ID, "Invisible") == 0) {
			return type;
		}
		if (first == nullptr) {
			first = type;
		}
	}
	return first;
}

template <typename T>
T Entry_Or_Last(std::vector<T> const & list, std::size_t index, T fallback)
{
	if (list.empty()) {
		return fallback;
	}
	return index < list.size() ? list[index] : list.back();
}

} // namespace

// The makers of the animations and of the two kinds of detonation (seams
// for the tests).
void (*Anim_Maker)(AnimTypeClass *, CoordStruct const &, HouseClass *, TechnoClass *, bool) = &Make_Anim;
bool (*Full_Detonator)(WarheadTypeClass *, int, AbstractClass *, CoordStruct const &, TechnoClass *, HouseClass *)
	= &Detonate_Full;
void (*Area_Detonator)(WarheadTypeClass *, int, CoordStruct const &, TechnoClass *, HouseClass *, AbstractClass *)
	= &Delta3::Detonate_At;

bool Zero_Damage_Anims(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->ZeroDamage;
}

bool Ignores_Units(WarheadTypeClass const * warhead)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && keys->IgnoreUnits && warhead->Conventional;
}

bool Detonation_Anims(BulletClass * bullet, AnimTypeClass * picked, CoordStruct const & where)
{
	if (bullet == nullptr || picked == nullptr) {
		return false;
	}
	WarheadTypeClass const * const warhead = bullet->WH;
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return false;
	}
	// The list the pick came from: a critical hit's, AnimList='s or the
	// splash list.
	std::vector<AnimTypeClass *> list;
	int kind = 0;
	bool all = false;
	if (Delta2::Last_Pick_Was_Crit()) {
		for (int i = 0; AnimTypeClass * const type = Delta2::Crit_Anim_At(warhead, i); ++i) {
			list.push_back(type);
		}
		all = keys->CritCreateAll >= 0 ? keys->CritCreateAll == 1 : keys->List.CreateAll;
	} else if (Listed(warhead->AnimList, picked)) {
		list.assign(warhead->AnimList.Items, warhead->AnimList.Items + warhead->AnimList.Count);
		all = keys->List.CreateAll;
	} else {
		list = Splash_List(warhead);
		bool found = false;
		for (AnimTypeClass * const type : list) {
			found = found || type == picked;
		}
		if (!found) {
			return false; // neither list's (a lightning bolt's)
		}
		kind = 1;
		all = keys->Splash.CreateAll;
	}
	AnimKeys const & animKeys = kind == 1 ? keys->Splash : keys->List;
	bool const scatter = animKeys.ScatterMin > 0.0 || animKeys.ScatterMax > 0.0;
	if (!all && animKeys.Interval <= 0 && !scatter) {
		return false; // gamemd's one animation
	}
	if (animKeys.Interval > 0) {
		void const * const owner = bullet->Owner != nullptr ? static_cast<void const *>(bullet->Owner->GetTechnoType())
															: static_cast<void const *>(warhead);
		int & left = intervals[std::make_pair(owner, kind)];
		if (left > 0) {
			--left;
			return true;
		}
		left = animKeys.Interval;
	}
	HouseClass * const house = Delta3::Bullet_House(bullet);
	Detonating = warhead;
	if (all) {
		for (AnimTypeClass * const type : list) {
			Anim_Maker(type, Scattered(where, animKeys), house, bullet->Owner, true);
		}
	} else {
		Anim_Maker(picked, Scattered(where, animKeys), house, bullet->Owner, true);
	}
	Detonating = nullptr;
	return true;
}

bool Crit_House_Affected(WarheadTypeClass const * warhead, HouseClass const * firer, TechnoClass const * techno)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->CritHouses == Delta3::HousesAll || firer == nullptr || techno == nullptr) {
		return true;
	}
	return Delta3::House_Affected(keys->CritHouses, firer, techno->Owner);
}

bool Crit_Immune_Shield(TechnoClass const * techno)
{
	if (!In_Series() || critImmuneShields.empty()) {
		return false;
	}
	char const * const name = Delta2::Shield_Type_Name(techno);
	return name != nullptr && critImmuneShields.count(name) != 0;
}

bool Crit_Creates_All(WarheadTypeClass const * warhead, bool onTargets)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return false;
	}
	if (keys->CritCreateAll >= 0) {
		return keys->CritCreateAll == 1;
	}
	return !onTargets && keys->List.CreateAll;
}

bool Crit_Full_Detonation(WarheadTypeClass const * warhead, WarheadTypeClass * critWarhead, int damage,
	TechnoClass * target, TechnoClass * firer)
{
	if (!In_Series() || critWarhead == nullptr || target == nullptr) {
		return false;
	}
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys != nullptr && !keys->CritFull) {
		return false;
	}
	CoordStruct where;
	target->GetCoords(&where);
	return Full_Detonator(critWarhead, damage, target, where, firer, firer != nullptr ? firer->Owner : nullptr);
}

void Active_Chance_Anim(WarheadTypeClass const * warhead, CoordStruct const & where, TechnoClass const * firer)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->CritActive.empty()) {
		return;
	}
	int const count = static_cast<int>(keys->CritActive.size());
	int const pick = count == 1 ? 0 : ScenarioClass::Instance->Random.RandomRanged(0, count - 1);
	Anim_Maker(keys->CritActive[static_cast<std::size_t>(pick)], where, firer != nullptr ? firer->Owner : nullptr, nullptr,
		false);
}

bool Detonate_Full(WarheadTypeClass * warhead, int damage, AbstractClass * target, CoordStruct const & where,
	TechnoClass * firer, HouseClass * house)
{
	BulletTypeClass * const projectile = Dummy_Projectile();
	if (warhead == nullptr || projectile == nullptr || depth >= 8) {
		return false;
	}
	AbstractClass * const aim = target != nullptr ? target
		: MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)});
	BulletClass * const bullet = projectile->CreateBullet(aim, firer, damage, warhead, 0, false);
	if (bullet == nullptr) {
		return false;
	}
	++depth;
	if (firer == nullptr && house != nullptr) {
		Delta3::Note_Bullet_House(bullet, house);
	}
	bullet->Limbo();
	bullet->Detonate(where);
	bullet->Release();
	--depth;
	return true;
}

bool Debris_Skipped(WarheadTypeClass const * warhead, CoordStruct const & where)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || !keys->DebrisConventional) {
		return false;
	}
	CellClass const * const cell
		= MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)});
	return cell != nullptr && cell->Land == LandType::Water;
}

int Debris_Most(WarheadTypeClass const * warhead)
{
	return In_Series() ? warhead->MaxDebris : warhead->MaxDebris - 1;
}

int Debris_Total(WarheadTypeClass const * warhead, int stock)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	return keys != nullptr && !keys->Debris.empty() ? static_cast<int>(keys->Debris.size()) : stock;
}

AnimTypeClass * Debris_Pick(WarheadTypeClass const * warhead, int index, AnimTypeClass * const * stock)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr || keys->Debris.empty()) {
		return stock[index];
	}
	return keys->Debris[static_cast<std::size_t>(index)];
}

double Rocker_Amount(WarheadTypeClass const * warhead, int damage)
{
	WarheadKeys const * const keys = Keys_Of(warhead);
	if (keys == nullptr) {
		return static_cast<double>(damage);
	}
	double const base = static_cast<double>(keys->RockerOverridden ? keys->RockerOverride : damage);
	return FPU::Chop_Multiply(base, keys->RockerMultiplier);
}

WarheadTypeClass * Ambient_Warhead(WeaponTypeClass const * weapon)
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->AmbientWarhead != nullptr ? keys->AmbientWarhead : weapon->Warhead;
}

bool Ambient_Spares(WeaponTypeClass const * weapon, ObjectClass const * object, AbstractClass const * target)
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->AmbientIgnoreTarget && object != nullptr
		&& static_cast<AbstractClass const *>(object) == target;
}

bool Railgun_Damage(TechnoClass * firer, WeaponTypeClass const * weapon, ObjectClass * const * objects, int count,
	AbstractClass const * target)
{
	if (!In_Series() || weapon == nullptr) {
		return false;
	}
	if (Gamma9::Skips_Ambient(weapon->AmbientDamage)) {
		return true;
	}
	WarheadTypeClass * const warhead = Ambient_Warhead(weapon);
	for (int i = 0; i < count; ++i) {
		if (Ambient_Spares(weapon, objects[i], target)) {
			continue;
		}
		int damage = weapon->AmbientDamage;
		objects[i]->ReceiveDamage(&damage, 0, warhead, firer, false, false, nullptr);
	}
	return true;
}

void Extra_Warheads(BulletClass * bullet, CoordStruct const & where)
{
	if (bullet == nullptr) {
		return;
	}
	WeaponTypeClass const * const weapon = bullet->WeaponType;
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (keys == nullptr || keys->Extra.empty()) {
		return;
	}
	TechnoClass * const firer = bullet->Owner;
	HouseClass * const house = Delta3::Bullet_House(bullet);
	AbstractClass * const target = bullet->Target;
	for (std::size_t i = 0; i < keys->Extra.size(); ++i) {
		WarheadTypeClass * const warhead = keys->Extra[i];
		double const chance = Entry_Or_Last(keys->ExtraChance, i, 1.0);
		if (chance < 1.0 && ScenarioClass::Instance->Random.RandomRanged(0, 9999) >= static_cast<int>(chance * 10000.0)) {
			continue;
		}
		int const damage = Entry_Or_Last(keys->ExtraDamage, i, weapon->Damage);
		if (!Entry_Or_Last<bool>(keys->ExtraFull, i, true)
			|| !Full_Detonator(warhead, damage, target, where, firer, house)) {
			Area_Detonator(warhead, damage, where, firer, house, target);
		}
	}
}

void Read_Detonation_Keys(WarheadTypeClass const * warhead, INIClass * ini)
{
	if (!In_Series() || warhead == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = warhead->ID;
	static char const * const names[] = {"AnimList.CreateAll", "AnimList.CreationInterval", "AnimList.ScatterMin",
		"AnimList.ScatterMax", "SplashList.CreateAll", "SplashList.CreationInterval", "SplashList.ScatterMin",
		"SplashList.ScatterMax", "CreateAnimsOnZeroDamage", "Conventional.IgnoreUnits", "Crit.AffectsHouses",
		"Crit.Warhead.FullDetonation", "Crit.AnimList.CreateAll", "Crit.ActiveChanceAnims", "DebrisAnims",
		"Debris.Conventional", "Rocker.AmplitudeMultiplier", "Rocker.AmplitudeOverride"};
	bool any = warheads.count(warhead) != 0 || Delta6::Given(ini, section, "Crit.AffectsHouse");
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	WarheadKeys & keys = warheads[warhead];
	Read_Anim_Keys(ini, section, "AnimList", keys.List);
	Read_Anim_Keys(ini, section, "SplashList", keys.Splash);
	keys.ZeroDamage = ini->ReadBool(section, "CreateAnimsOnZeroDamage", keys.ZeroDamage);
	keys.IgnoreUnits = ini->ReadBool(section, "Conventional.IgnoreUnits", keys.IgnoreUnits);
	char value[512];
	// LIBRARY Delta6 (Phobos 0.5): renamed Crit.AffectsHouse=.
	if (ini->ReadString(section, Delta6::Key(ini, section, "Crit.AffectsHouse", "Crit.AffectsHouses"), "", value,
			sizeof(value)) > 0) {
		int const mask = Delta3::House_Mask(value);
		if (mask >= 0) {
			keys.CritHouses = mask;
		}
	}
	keys.CritFull = ini->ReadBool(section, "Crit.Warhead.FullDetonation", keys.CritFull);
	if (ini->Exists(section, "Crit.AnimList.CreateAll")) {
		keys.CritCreateAll = ini->ReadBool(section, "Crit.AnimList.CreateAll", keys.CritCreateAll == 1) ? 1 : 0;
	}
	Read_Anims(ini, section, "Crit.ActiveChanceAnims", keys.CritActive);
	Read_Anims(ini, section, "DebrisAnims", keys.Debris);
	keys.DebrisConventional = ini->ReadBool(section, "Debris.Conventional", keys.DebrisConventional);
	keys.RockerMultiplier = ini->ReadDouble(section, "Rocker.AmplitudeMultiplier", keys.RockerMultiplier);
	if (ini->ReadString(section, "Rocker.AmplitudeOverride", "", value, sizeof(value)) > 0) {
		char * const text = Trim(value);
		keys.RockerOverridden = *text != '\0';
		keys.RockerOverride = std::atoi(text);
	}
}

void Read_Weapon(WeaponTypeClass const * weapon, INIClass * ini)
{
	Read_Weapon_Firing(weapon, ini);
	Read_Charge_Delays(weapon, ini);
	Read_Strafe_Keys(weapon, ini);
	Read_Effect_Weapon(weapon, ini);
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	static char const * const names[] = {"AmbientDamage.Warhead", "AmbientDamage.IgnoreTarget", "ExtraWarheads",
		"ExtraWarheads.DamageOverrides", "ExtraWarheads.DetonationChances", "ExtraWarheads.FullDetonation"};
	bool any = weapons.count(weapon) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	WeaponKeys & keys = weapons[weapon];
	char value[512];
	if (ini->ReadString(section, "AmbientDamage.Warhead", "", value, sizeof(value)) > 0) {
		char * const name = Trim(value);
		keys.AmbientWarhead = Is_None(name) ? nullptr : WarheadTypeClass::FindOrAllocate(name);
	}
	keys.AmbientIgnoreTarget = ini->ReadBool(section, "AmbientDamage.IgnoreTarget", keys.AmbientIgnoreTarget);
	if (ini->ReadString(section, "ExtraWarheads", "", value, sizeof(value)) > 0) {
		keys.Extra.clear();
		// Only warheads [Warheads] lists.
		for (char * const name : Entries(value)) {
			if (!Is_None(name)) {
				if (WarheadTypeClass * const warhead = WarheadTypeClass::Find(name)) {
					keys.Extra.push_back(warhead);
				}
			}
		}
	}
	if (ini->ReadString(section, "ExtraWarheads.DamageOverrides", "", value, sizeof(value)) > 0) {
		keys.ExtraDamage.clear();
		for (char * const text : Entries(value)) {
			keys.ExtraDamage.push_back(std::atoi(text));
		}
	}
	if (ini->ReadString(section, "ExtraWarheads.DetonationChances", "", value, sizeof(value)) > 0) {
		keys.ExtraChance.clear();
		for (char * const text : Entries(value)) {
			keys.ExtraChance.push_back(Share(text));
		}
	}
	if (ini->ReadString(section, "ExtraWarheads.FullDetonation", "", value, sizeof(value)) > 0) {
		keys.ExtraFull.clear();
		for (char * const text : Entries(value)) {
			keys.ExtraFull.push_back(Yes(text));
		}
	}
}

void Read_Shield_Crit(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	critImmuneShields.clear();
	int const count = ini->GetKeyCount("ShieldTypes");
	for (int i = 0; i < count; ++i) {
		char const * const key = ini->GetKeyName("ShieldTypes", i);
		char value[128];
		if (key == nullptr || ini->ReadString("ShieldTypes", key, "", value, sizeof(value)) <= 0) {
			continue;
		}
		char * const name = Trim(value);
		if (!Is_None(name) && ini->ReadBool(name, "ImmuneToCrit", false)) {
			critImmuneShields.insert(name);
		}
	}
}

void Reset_Detonation()
{
	warheads.clear();
	weapons.clear();
	critImmuneShields.clear();
	intervals.clear();
	depth = 0;
}

} // namespace Delta4
} // namespace Library
