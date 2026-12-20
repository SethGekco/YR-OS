// Library Delta 4 (Phobos 0.4): weapon selection and firing keys
// (docs/LIBRARIES.md "Delta 4"); delta4.h.
//
// [CombatDamage] ROF.RandomDelay= and [Weapon] ROF.RandomDelay= (frames,
// one number or a "low,high" range; default 0,2): the random frames
// TechnoClass::GetROF adds to a rearm (gamemd 0 to 2). With neither key
// Delta 4 adds none, as 0.4.0.1 did; Delta 5 (0.4.0.2) the 0 to 2. [Weapon]
// KickOutPassengers= (yes): an aircraft with passengers drops them when it
// fires that weapon (gamemd); no: it fires. [TechnoType]
// ForceWeapon.Cloaked= and ForceWeapon.Disguised= (-1, else the weapon's
// index): that weapon against a cloaked (or cloaking) target, a disguised
// one, ahead of SelectWeapon's own choice (Delta 3's
// ForceWeapon.Naval.Decloaked= is asked first).
//
// A pulse cannon's shot (BuildingClass::Mission_Missile, the EMPulse
// super weapon's, Ares' too): it leaves from the building's FLH and is
// aimed with its projectile's gravity (Floater=, Delta 3's Gravity=).
//
// Projectile keys: AAOnly= (no): a weapon that fires at nothing but what is
// in the air (TechnoClass::GetFireError, SelectWeapon's choice).
// ClusterScatter.Min= and .Max= (cells, 1.0 and 2.0): where a Cluster=
// projectile's further blasts go off (BulletClass::Explode).
// BallisticScatter.Min= and .Max= (cells, 0 and [CombatDamage]
// BallisticScatter=): a FlakScatter=yes Inviso=yes shot's spread before
// the twofold and the shot's length (BulletClass::MoveTo; Ares 0.7's keys
// of the same name scatter the arcing shots, Gamma 6).
//
// [Weapon] Burst.FireWithinSequence= (no): an infantry soldier fires the
// later shots of a Burst= within the same firing sequence (gamemd: one shot
// a sequence, at its FireUp or other firing frame). The first shot leaves
// on that frame; each next one the burst delay after (the reload Fire sets
// within a salvo: Burst.Delays= or 3 to 5; at least 1), counted in the
// sequence's frames (modelled). A shot that would come past the
// sequence's last frame ends the burst: the count is reset and the
// weapon reloads (its ROF). Stopped mid-burst, the count stays and the
// next sequence fires on the next shot's frame (InfantryClass::
// UpdateFiring, Burst_Fire_Frame and Burst_Fired).
//
// Weapon choice (TechnoClass::SelectWeapon): an AA secondary against a
// target in the air no longer wins over an AA primary;
// NoSecondaryWeaponFallback.AllowAA= (no) lets NoSecondaryWeaponFallback=
// still give way to the AA secondary there. IsGattling=yes takes each
// stage's pair (Weapon1/Weapon2, Weapon3/Weapon4 ...) the same way and
// falls back to the stage's second weapon when the first cannot fire at
// the target (CanTarget=, CanTargetHouses=, AAOnly=, its warhead's Verses
// against the target's armor or shield). [CombatDamage]
// AllowWeaponSelectAgainstWalls= (no): the secondary against a wall when
// only its warhead has Wall=yes (not with NoSecondaryWeaponFallback=).
// [Weapon] Bolt.Arcs= (8): how many times an electric bolt is bent (0, a
// straight line; up to 32).
//
// [Projectile] Arcing.AllowElevationInaccuracy= (yes): gamemd throws an
// Arcing=yes projectile at a target above its muzzle at one angle, just
// under 45 degrees, whatever the height and distance (Ballistics::
// FindAngle), so it falls short of or past a target up a cliff. No: the
// angle that lands the throw at the target's height is worked out as for a
// target below (the flatter one, the steeper one for a high arc); gamemd's
// angle when the throw cannot get there (TechnoClass::Fire, Arc_Direction).

#include "library/delta4.h"
#include "library/delta6.h"
#include "library/delta5.h"

#include "building/buildingclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "runtime/fpu.h"
#include "ebolt/ebolt.h"
#include "runtime/math.h"
#include "trajectory/ballistics.h"
#include "game/game.h"
#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "object/objectclass.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "overlaytype/overlaytypeclass.h"
#include "rules/rulesclass.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta4 {

namespace {

struct Range
{
	int Low = 0;
	int High = 2;
};

struct WeaponKeys
{
	bool RofSet = false;
	Range Rof;               // ROF.RandomDelay=
	bool KickOut = true;     // KickOutPassengers=
	bool ResetSequence = true; // FireOnce.ResetSequence=
	int Arcs = 8;            // Bolt.Arcs=
	bool WithinSequence = false; // Burst.FireWithinSequence=
};

struct TechnoKeys
{
	int Cloaked = -1;     // ForceWeapon.Cloaked=
	int Disguised = -1;   // ForceWeapon.Disguised=
	bool AllowAA = false; // NoSecondaryWeaponFallback.AllowAA=
};

struct ProjectileKeys
{
	bool AAOnly = false;      // AAOnly=
	double ClusterMin = 1.0;  // ClusterScatter.Min= (cells)
	double ClusterMax = 2.0;  // ClusterScatter.Max=
	bool ClusterSet = false;
	double FlakMin = 0.0;     // BallisticScatter.Min= (cells)
	double FlakMax = -1.0;    // BallisticScatter.Max= (-1: [CombatDamage]'s)
	bool FlakSet = false;
	bool ElevationInaccuracy = true; // Arcing.AllowElevationInaccuracy=
};

std::unordered_map<WeaponTypeClass const *, WeaponKeys> weapons;
std::unordered_map<TechnoTypeClass const *, TechnoKeys> technos;
std::unordered_map<BulletTypeClass const *, ProjectileKeys> projectiles;
std::unordered_map<EBolt const *, int> bolts;
// The firing sequence's frame of a soldier's next shot of the burst.
std::unordered_map<InfantryClass const *, int> burstFrames;
Range combat; // [CombatDamage] ROF.RandomDelay=
bool combatSet = false; // [CombatDamage] ROF.RandomDelay= given
bool keepSequence = false; // Fire_Once_Sequence: an infantry's sequence kept
bool wallSelect = false; // [CombatDamage] AllowWeaponSelectAgainstWalls=

// Most bends a bolt takes (EBolt::Draw keeps that many parts).
int const MostArcs = 32;

WeaponKeys const * Keys_Of(WeaponTypeClass const * weapon)
{
	if (weapons.empty() || weapon == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = weapons.find(weapon);
	return found != weapons.end() ? &found->second : nullptr;
}

// "2" or "1,4" (the two kept in order).
bool Read_Range(INIClass * ini, char const * section, char const * key, Range & range)
{
	char value[64];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return false;
	}
	int low = 0;
	int high = 0;
	int const count = std::sscanf(value, "%d , %d", &low, &high);
	if (count <= 0) {
		return false;
	}
	if (count == 1) {
		high = low;
	}
	range.Low = low < high ? low : high;
	range.High = low < high ? high : low;
	return true;
}

ProjectileKeys const * Projectile_Keys(WeaponTypeClass const * weapon)
{
	if (projectiles.empty() || weapon == nullptr || weapon->Projectile == nullptr || !In_Series()) {
		return nullptr;
	}
	auto const found = projectiles.find(weapon->Projectile);
	return found != projectiles.end() ? &found->second : nullptr;
}

TechnoKeys const * Techno_Keys(TechnoClass const * techno)
{
	if (technos.empty() || techno == nullptr) {
		return nullptr;
	}
	auto const found = technos.find(techno->GetTechnoType());
	return found != technos.end() ? &found->second : nullptr;
}

bool In_Air(AbstractClass const * target)
{
	return target != nullptr && target->IsInAir();
}

// AAOnly=: only at what is in the air.
bool Air_Allowed(WeaponTypeClass const * weapon, AbstractClass const * target)
{
	ProjectileKeys const * const keys = Projectile_Keys(weapon);
	return keys == nullptr || !keys->AAOnly || In_Air(target);
}

// Whether a weapon of `techno` can fire at the target: CanTarget=,
// CanTargetHouses=, AAOnly= and its warhead's Verses against the target's
// armor (a shield's, Delta 2).
bool Fires_At(TechnoClass const * techno, WeaponTypeClass const * weapon, AbstractClass * target)
{
	if (weapon == nullptr || weapon->Warhead == nullptr) {
		return false;
	}
	if (!Delta3::Can_Target(techno, weapon, target) || !Air_Allowed(weapon, target)) {
		return false;
	}
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0) {
		return true;
	}
	TechnoClass const * const foe = static_cast<TechnoClass const *>(target);
	return Alpha8::Verse(weapon->Warhead, Delta2::Armor_Of(foe, foe->GetTechnoType()->Armor, weapon->Warhead)) != 0.0;
}

bool Is_Wall(AbstractClass const * target)
{
	if (target == nullptr || target->WhatAmI() != AbstractType::Cell) {
		return false;
	}
	int const index = static_cast<CellClass const *>(target)->OverlayTypeIndex;
	return index >= 0 && index < OverlayTypeClass::Array.Count && OverlayTypeClass::Array.Items[index]->Wall;
}

int Leptons(double cells)
{
	return FPU::Ftol(FPU::Chop_Multiply(cells, 256.0));
}

} // namespace

int ROF_Random_Delay(WeaponTypeClass const * weapon)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	if (!In_Series()) {
		return random.RandomRanged(0, 2);
	}
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (keys != nullptr && keys->RofSet) {
		return random.RandomRanged(keys->Rof.Low, keys->Rof.High);
	}
	// LIBRARY Delta5 (Phobos 0.4.0.2): 0.4.0.1's default was no delay at
	// all (the docs' 0,2 was not what it read); 0.4.0.2 fixed it.
	if (!combatSet && !Delta5::In_Series()) {
		return random.RandomRanged(0, 0);
	}
	return random.RandomRanged(combat.Low, combat.High);
}

void Fire_Once_Sequence(TechnoClass const * techno, WeaponTypeClass const * weapon, bool begin)
{
	keepSequence = false;
	if (!begin || !In_Series() || weapons.empty() || techno == nullptr
		|| techno->WhatAmI() != AbstractType::Infantry) {
		return;
	}
	WeaponKeys const * const keys = Keys_Of(weapon);
	keepSequence = keys != nullptr && !keys->ResetSequence;
}

bool Keep_Sequence()
{
	return keepSequence;
}

bool Kicks_Out(TechnoClass * techno, int weaponIndex)
{
	if (!In_Series() || weapons.empty() || techno == nullptr) {
		return true;
	}
	WeaponStruct const * const slot = techno->GetWeapon(weaponIndex);
	WeaponKeys const * const keys = slot != nullptr ? Keys_Of(slot->WeaponType) : nullptr;
	return keys == nullptr || keys->KickOut;
}

int Forced_Weapon(TechnoClass const * techno, TechnoClass const * target)
{
	if (!In_Series() || technos.empty() || techno == nullptr || target == nullptr) {
		return -1;
	}
	auto const found = technos.find(techno->GetTechnoType());
	if (found == technos.end()) {
		return -1;
	}
	TechnoKeys const & keys = found->second;
	if (keys.Cloaked >= 0 && target->CloakState != 0) {
		return keys.Cloaked;
	}
	if (keys.Disguised >= 0 && target->IsDisguised()) {
		return keys.Disguised;
	}
	return -1;
}

int Select_Weapon(TechnoClass const * techno, AbstractClass * target, WeaponTypeClass const * primary,
	WeaponTypeClass const * secondary)
{
	if (!In_Series() || techno == nullptr || target == nullptr) {
		return -1;
	}
	if ((target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		int const forced = Forced_Weapon(techno, static_cast<TechnoClass const *>(target));
		if (forced >= 0) {
			return forced;
		}
	}
	// Delta 6 (Phobos 0.5): ForceWeapon.UnderEMP=, .InRange=, the target's kind.
	int const later = Delta6::Forced_Weapon(techno, target);
	if (later >= 0) {
		return later;
	}
	if (!projectiles.empty()) {
		bool const first = Air_Allowed(primary, target);
		bool const second = Air_Allowed(secondary, target);
		if (first != second) {
			return first || Delta3::No_Secondary_Fallback(techno) ? 0 : 1;
		}
	}
	if (wallSelect && primary != nullptr && secondary != nullptr && primary->Warhead != nullptr
		&& secondary->Warhead != nullptr && !primary->Warhead->Wall && secondary->Warhead->Wall
		&& Is_Wall(target) && !Delta3::No_Secondary_Fallback(techno)) {
		return 1;
	}
	return -1;
}

int Air_Weapon(TechnoClass const * techno, WeaponTypeClass const * primary)
{
	bool const noFallback = Delta3::No_Secondary_Fallback(techno);
	if (!In_Series()) {
		return noFallback ? 0 : 1;
	}
	if (primary != nullptr && primary->Projectile != nullptr && primary->Projectile->AA) {
		return 0;
	}
	TechnoKeys const * const keys = Techno_Keys(techno);
	return noFallback && !(keys != nullptr && keys->AllowAA) ? 0 : 1;
}

int Gattling_Weapon(TechnoClass * techno, AbstractClass * target, int stage)
{
	if (!In_Series() || techno == nullptr || target == nullptr) {
		return -1;
	}
	WeaponStruct const * const firstSlot = techno->GetWeapon(stage * 2);
	WeaponStruct const * const secondSlot = techno->GetWeapon(stage * 2 + 1);
	WeaponTypeClass const * const first = firstSlot != nullptr ? firstSlot->WeaponType : nullptr;
	WeaponTypeClass const * const second = secondSlot != nullptr ? secondSlot->WeaponType : nullptr;
	if (first == nullptr || second == nullptr || first->Projectile == nullptr || second->Projectile == nullptr) {
		return -1;
	}
	bool const techno_target = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0;
	if (techno_target && second->Projectile->AA && target->IsInAir()) {
		return first->Projectile->AA ? stage * 2 : stage * 2 + 1;
	}
	if (!Fires_At(techno, first, target) && Fires_At(techno, second, target)) {
		return stage * 2 + 1;
	}
	return stage * 2;
}

bool Can_Fire_At(WeaponTypeClass const * weapon, AbstractClass const * target)
{
	return Air_Allowed(weapon, target);
}

namespace {

// -1: not a cell or TerrainType object; 1 on water or beach, 0 on land.
int Ground_Of(AbstractClass const * target)
{
	CellClass const * cell = nullptr;
	if (target->WhatAmI() == AbstractType::Cell) {
		cell = static_cast<CellClass const *>(target);
	} else if (target->WhatAmI() == AbstractType::Terrain) {
		cell = static_cast<ObjectClass const *>(target)->GetCell();
	}
	if (cell == nullptr) {
		return -1;
	}
	return cell->Land == LandType::Water || cell->Land == LandType::Beach ? 1 : 0;
}

} // namespace

bool Ground_Illegal(TechnoClass const * techno, AbstractClass const * target)
{
	if (!In_Series() || techno == nullptr || target == nullptr) {
		return false;
	}
	int const ground = Ground_Of(target);
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (ground == 0) {
		return target->WhatAmI() == AbstractType::Terrain && type->LandTargeting == 1;
	}
	return ground == 1 && type->NavalTargeting == 6;
}

bool Terrain_Secondary(TechnoClass const * techno, AbstractClass const * target)
{
	if (!In_Series() || techno == nullptr || target == nullptr || target->WhatAmI() != AbstractType::Terrain) {
		return false;
	}
	return Ground_Of(target) == 0 && techno->GetTechnoType()->LandTargeting == 2;
}

int Cluster_Distance(BulletTypeClass const * type)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	if (projectiles.empty() || type == nullptr || !In_Series()) {
		return random.RandomRanged(0x100, 0x200);
	}
	auto const found = projectiles.find(type);
	if (found == projectiles.end() || !found->second.ClusterSet) {
		return random.RandomRanged(0x100, 0x200);
	}
	return random.RandomRanged(Leptons(found->second.ClusterMin), Leptons(found->second.ClusterMax));
}

int Flak_Spread(BulletTypeClass const * type, Randomizer & random)
{
	int const global = RulesClass::Instance != nullptr ? RulesClass::Instance->BallisticScatter : 0;
	if (projectiles.empty() || type == nullptr || !In_Series()) {
		return random.RandomRanged(0, global << 1);
	}
	auto const found = projectiles.find(type);
	if (found == projectiles.end() || !found->second.FlakSet) {
		return random.RandomRanged(0, global << 1);
	}
	ProjectileKeys const & keys = found->second;
	int const low = Leptons(keys.FlakMin);
	int const high = keys.FlakMax >= 0.0 ? Leptons(keys.FlakMax) : global;
	return random.RandomRanged(low << 1, high << 1);
}

void Mark_Bolt_Arcs(EBolt const * bolt, WeaponTypeClass const * weapon)
{
	WeaponKeys const * const keys = Keys_Of(weapon);
	if (bolt != nullptr && keys != nullptr && keys->Arcs != 8) {
		bolts[bolt] = keys->Arcs;
	}
}

int Bolt_Arcs(EBolt const * bolt)
{
	if (bolts.empty()) {
		return 8;
	}
	auto const found = bolts.find(bolt);
	return found != bolts.end() ? found->second : 8;
}

void Forget_Bolt_Arcs(EBolt const * bolt)
{
	if (!bolts.empty()) {
		bolts.erase(bolt);
	}
}

void Read_Projectile(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	Read_Return_Keys(type, ini);
	char const * const section = type->ID;
	static char const * const names[] = {"AAOnly", "ClusterScatter.Min", "ClusterScatter.Max", "BallisticScatter.Min",
		"BallisticScatter.Max", "Arcing.AllowElevationInaccuracy"};
	bool any = projectiles.count(type) != 0;
	for (char const * name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	ProjectileKeys & keys = projectiles[type];
	keys.AAOnly = ini->ReadBool(section, "AAOnly", keys.AAOnly);
	keys.ClusterSet = keys.ClusterSet || ini->Exists(section, "ClusterScatter.Min") || ini->Exists(section, "ClusterScatter.Max");
	keys.ClusterMin = ini->ReadDouble(section, "ClusterScatter.Min", keys.ClusterMin);
	keys.ClusterMax = ini->ReadDouble(section, "ClusterScatter.Max", keys.ClusterMax);
	keys.FlakSet = keys.FlakSet || ini->Exists(section, "BallisticScatter.Min") || ini->Exists(section, "BallisticScatter.Max");
	keys.FlakMin = ini->ReadDouble(section, "BallisticScatter.Min", keys.FlakMin);
	keys.FlakMax = ini->ReadDouble(section, "BallisticScatter.Max", keys.FlakMax);
	keys.ElevationInaccuracy = ini->ReadBool(section, "Arcing.AllowElevationInaccuracy", keys.ElevationInaccuracy);
}

bool Arc_Direction(BulletTypeClass const * type, bool high, int speed, int distance, int height, double gravity,
	DirStruct * direction)
{
	bool exact = false;
	if (In_Series() && height > 0 && !projectiles.empty()) {
		auto const found = projectiles.find(type);
		exact = found != projectiles.end() && !found->second.ElevationInaccuracy;
	}
	if (exact) {
		// The squared flat speed c of a throw at `speed` landing `distance`
		// away and `height` up: c^2 (h^2/d^2 + 1) - c (v^2 - h g) + g^2 d^2
		// / 4 = 0 (the equation Ballistics::FindAngle solves for a target
		// below); the larger root is the flatter throw.
		double const d = distance > 0 ? static_cast<double>(distance) : 0.001;
		double const h = static_cast<double>(height);
		double const v = static_cast<double>(speed);
		double const v2 = v * v;
		double const discriminant = v2 * v2 - 2.0 * v2 * h * gravity - gravity * gravity * d * d;
		double const denominator = 2.0 * (h * h / (d * d) + 1.0);
		if (discriminant >= 0.0 && v > 0.0) {
			double const root = Math::sqrt(discriminant);
			double const flat = ((v2 - h * gravity) + (high ? -root : root)) / denominator;
			if (flat > 0.0 && flat <= v2) {
				double const angle = Math::acos(Math::sqrt(flat) / v);
				// As Ballistics::FindDirection: the angle less a quarter
				// turn in 1/65536 turns (a target above: never below level).
				double const quarterTurn = 0x1.921fb54442d18p+0;
				double const unitsPerRadian = -0x1.45f07af68ecefp+13;
				direction->Raw = static_cast<unsigned short>(FPU::Ftol((angle - quarterTurn) * unitsPerRadian));
				direction->Padding = static_cast<unsigned short>(static_cast<unsigned>(height) >> 16);
				return true;
			}
		}
	}
	return Ballistics::FindDirection(high, speed, distance, height, gravity, direction); // 0x48A8D0
}

void Read_Weapon_Firing(WeaponTypeClass const * weapon, INIClass * ini)
{
	if (!In_Series() || weapon == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = weapon->ID;
	if (weapons.count(weapon) == 0 && !ini->Exists(section, "ROF.RandomDelay")
		&& !ini->Exists(section, "KickOutPassengers") && !ini->Exists(section, "Bolt.Arcs")
		&& !ini->Exists(section, "FireOnce.ResetSequence") && !ini->Exists(section, "Burst.FireWithinSequence")) {
		return;
	}
	WeaponKeys & keys = weapons[weapon];
	keys.RofSet = Read_Range(ini, section, "ROF.RandomDelay", keys.Rof) || keys.RofSet;
	keys.KickOut = ini->ReadBool(section, "KickOutPassengers", keys.KickOut);
	keys.ResetSequence = ini->ReadBool(section, "FireOnce.ResetSequence", keys.ResetSequence);
	keys.WithinSequence = ini->ReadBool(section, "Burst.FireWithinSequence", keys.WithinSequence);
	int const arcs = ini->ReadInteger(section, "Bolt.Arcs", keys.Arcs);
	keys.Arcs = arcs < 0 ? 0 : arcs > MostArcs ? MostArcs : arcs;
}

void Read_Techno_Weapons(TechnoTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	if (technos.count(type) == 0 && !ini->Exists(section, "ForceWeapon.Cloaked")
		&& !ini->Exists(section, "ForceWeapon.Disguised") && !ini->Exists(section, "NoSecondaryWeaponFallback.AllowAA")) {
		return;
	}
	TechnoKeys & keys = technos[type];
	keys.Cloaked = ini->ReadInteger(section, "ForceWeapon.Cloaked", keys.Cloaked);
	keys.Disguised = ini->ReadInteger(section, "ForceWeapon.Disguised", keys.Disguised);
	keys.AllowAA = ini->ReadBool(section, "NoSecondaryWeaponFallback.AllowAA", keys.AllowAA);
}

void Read_Combat(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	combatSet = Read_Range(ini, "CombatDamage", "ROF.RandomDelay", combat) || combatSet;
	wallSelect = ini->ReadBool("CombatDamage", "AllowWeaponSelectAgainstWalls", wallSelect);
}

CoordStruct const & Pulse_Launch(BuildingClass const * cannon, CoordStruct const & stock)
{
	if (!In_Series() || cannon == nullptr) {
		return stock;
	}
	static CoordStruct flh;
	CoordStruct buffer;
	flh = *cannon->GetFLH(&buffer, 0, CoordStruct{0, 0, 0});
	return flh;
}

double Pulse_Gravity(BuildingClass const * cannon, double stock)
{
	if (!In_Series() || cannon == nullptr) {
		return stock;
	}
	WeaponStruct * const slot = const_cast<BuildingClass *>(cannon)->GetWeapon(0);
	BulletTypeClass const * const projectile = slot != nullptr && slot->WeaponType != nullptr
		? slot->WeaponType->Projectile : nullptr;
	if (projectile == nullptr) {
		return stock;
	}
	double const gravity = projectile->Floater ? Game::GetFloaterGravity() : stock;
	return Delta3::Bullet_Gravity(projectile, gravity);
}

namespace {

WeaponTypeClass const * Sequence_Weapon(InfantryClass const * infantry, int weaponIndex)
{
	if (!In_Series() || weapons.empty() || infantry == nullptr) {
		return nullptr;
	}
	WeaponStruct const * const slot = const_cast<InfantryClass *>(infantry)->GetWeapon(weaponIndex); // slot 254
	WeaponTypeClass const * const weapon = slot != nullptr ? slot->WeaponType : nullptr;
	WeaponKeys const * const keys = Keys_Of(weapon);
	return keys != nullptr && keys->WithinSequence ? weapon : nullptr;
}

} // namespace

int Burst_Fire_Frame(InfantryClass const * infantry, int weaponIndex, int fireFrame)
{
	if (Sequence_Weapon(infantry, weaponIndex) == nullptr || infantry->CurrentBurstIndex <= 0) { // +0x3B8
		return fireFrame;
	}
	auto const found = burstFrames.find(infantry);
	return found != burstFrames.end() ? found->second : fireFrame;
}

void Burst_Fired(InfantryClass * infantry, int weaponIndex)
{
	WeaponTypeClass const * const weapon = Sequence_Weapon(infantry, weaponIndex);
	if (weapon == nullptr) {
		return;
	}
	if (infantry->CurrentBurstIndex <= 0) {
		// The last shot of the burst (Fire set the weapon's reload).
		burstFrames.erase(infantry);
		return;
	}
	// The delay Fire set for the next shot, as frames of the sequence.
	int const left = infantry->RearmTimer.GetTimeLeft(); // +0x2EC
	int const next = infantry->Animation.Value + (left > 1 ? left : 1); // +0xF8
	SequenceStruct const * const sequences = infantry->Type->Sequence; // +0xE3C
	int const sequence = static_cast<int>(infantry->SequenceAnim); // +0x6C4
	int const length = sequences != nullptr && sequence >= 0 ? sequences->Sequences[sequence].CountFrames : 0;
	if (next < length) {
		burstFrames[infantry] = next;
		return;
	}
	// Past the sequence: the burst ends and the weapon reloads.
	burstFrames.erase(infantry);
	infantry->CurrentBurstIndex = weapon->Burst; // so the reload is the ROF
	int rof = infantry->GetROF(weaponIndex); // slot 198
	if (infantry->Berzerk) { // +0x298
		rof = Gamma6::Berserk_ROF(infantry, rof);
	}
	infantry->ChargeTurretDelay = rof;
	infantry->RearmTimer.Start(rof);
	infantry->CurrentBurstIndex = 0;
}

void Reset_Weapons()
{
	weapons.clear();
	burstFrames.clear();
	technos.clear();
	projectiles.clear();
	bolts.clear();
	combat = Range();
	combatSet = false;
	wallSelect = false;
	keepSequence = false;
}

} // namespace Delta4
} // namespace Library
