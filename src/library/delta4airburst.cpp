// Library Delta 4 (Phobos 0.4): airburst and splits, reimplemented
// (BulletClass::Detonate's end, ahead of Gamma 6's Burst: Delta 4 takes a
// projectile with any of its keys, the shared Ares keys too).
//
// [Projectile] Splits= (no): Cluster= projectiles split off as in
// Firestorm, each at the original target (RetargetAccuracy=, 0.0, the
// chance; its cell when it had none), else a techno within
// Splits.TargetingDistance= (5.0 cells) of the centre, each used once and
// picked at random, else a random cell within Splits.TargetCellRange= (3)
// cells. RetargetSelf= (yes): the firer may be picked;
// RetargetSelf.Probability= (0.5): the chance it is kept when picked, else
// another is picked (a cell when none is left). The candidates: what the
// AirburstWeapon's warhead may hurt by house (AffectsAllies=, Gamma 11's
// AffectsOwner=, Gamma 1's AffectsEnemies=); Splits.UseWeaponTargeting=
// (no) in their place the target's LegalTarget=, the warhead's Verses
// against its armor and the AirburstWeapon's CanTarget= /
// CanTargetHouses= (Delta 3); the AttachEffect filters wait for
// AttachEffect. AirburstSpread= (1.5 cells): an Airburst= projectile's
// cells, those within that distance of the centre's cell;
// Airburst.UseCluster= (no): only Cluster= of them, picked at random with
// Airburst.RandomClusters= (no), else spread evenly from the centre out
// (by distance, the scan order between equals). AroundTarget= (Splits='s
// value): the centre is the original target, else where the projectile
// burst. AirburstWeapon.ApplyFirepowerMult= (no): the firer's firepower
// (its house's and its own multipliers, Gamma 4's effects and veterancy)
// on each projectile made. Modelled: a split projectile takes the
// weapon's Speed= and Bright=, a burst one gamemd's 50 and dark; an
// object in the air only for an AA= AirburstWeapon projectile; each falls
// from the burst point as gamemd's (Gamma 6's Drop); an Airburst= with
// none of the keys changed keeps gamemd's own nine.
//
// Airburst_Visuals (each bomblet of an airburst, gamemd's too, and each
// split; after its launch): the AirburstWeapon's IsLaser=, IsElectricBolt=
// and IsRadBeam= from the burst point to the bomblet's target, as its
// firer's would be drawn (the colours and the libraries' bolt and beam
// keys), and its AttachedParticleSystem= there (no owner: the system stays
// where it began; the firer's house). Modelled: the ends and the system's
// owner.

#include "library/delta4.h"
#include "library/delta6.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ebolt/ebolt.h"
#include "house/houseclass.h"
#include "ini/iniclass.h"
#include "laserdraw/laserdrawclass.h"
#include "library/alpha1.h"
#include "library/alpha4.h"
#include "library/alpha5.h"
#include "library/alpha8.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/gamma1.h"
#include "library/gamma11.h"
#include "library/gamma4.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particlesystemclass.h"
#include "radbeam/radbeam.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"

#include <algorithm>
#include <cmath>
#include <new>
#include <unordered_map>
#include <vector>

namespace Library {
namespace Delta4 {

namespace {

struct BurstKeys
{
	bool Splits = false;
	double RetargetAccuracy = 0.0;
	bool RetargetSelf = true;
	double SelfProbability = 0.5;  // RetargetSelf.Probability=
	double TargetingDistance = 5.0; // Splits.TargetingDistance=, cells
	int TargetCellRange = 3;       // Splits.TargetCellRange=
	bool UseWeaponTargeting = false;
	double Spread = 1.5;           // AirburstSpread=, cells
	bool UseCluster = false;       // Airburst.UseCluster=
	bool RandomClusters = false;   // Airburst.RandomClusters=
	bool HasAround = false;        // AroundTarget= given
	bool Around = false;
	bool Firepower = false;        // AirburstWeapon.ApplyFirepowerMult=
};

std::unordered_map<BulletTypeClass const *, BurstKeys> bursts;

CellStruct Cell_Of(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

CellClass * Usable(CellStruct const & cell)
{
	MapClass & map = MapClass::Instance;
	if (!map.IsWithinUsableArea(cell, false)) {
		return nullptr;
	}
	CellClass * const found = map.GetCellAt(cell);
	return found != &MapClass::InvalidCell ? found : nullptr;
}

CoordStruct Centre(BulletClass * bullet, bool around)
{
	if (around) {
		if (bullet->Target != nullptr) {
			CoordStruct at;
			bullet->Target->GetCoords(&at);
			return at;
		}
		return bullet->TargetCoords;
	}
	return bullet->Location;
}

// A share: "0.5" or "50%".
double Read_Chance(INIClass * ini, char const * section, char const * key, double current)
{
	char value[0x40];
	if (ini->ReadString(section, key, "", value, sizeof(value)) <= 0) {
		return current;
	}
	char * end = nullptr;
	double const read = Delta_Number(value, &end);
	while (end != nullptr && (*end == ' ' || *end == '\t')) {
		++end;
	}
	return end != nullptr && *end == '%' ? read / 100.0 : read;
}

double Chance(Randomizer & random)
{
	return static_cast<double>(random.RandomRanged(0, 0x7FFFFFFE)) * 4.656612877414201e-10;
}

// Whether a split projectile may go for `techno`.
bool Candidate(BulletClass const * bullet, BurstKeys const & keys, WeaponTypeClass const * weapon, TechnoClass * techno)
{
	TechnoClass * const firer = bullet->Owner;
	if (techno == firer && !keys.RetargetSelf) {
		return false;
	}
	if (techno->IsInAir() && (weapon->Projectile == nullptr || !weapon->Projectile->AA)) {
		return false;
	}
	WarheadTypeClass const * const warhead = weapon->Warhead;
	TechnoTypeClass const * const type = techno->GetTechnoType();
	if (warhead == nullptr || type == nullptr) {
		return false;
	}
	if (keys.UseWeaponTargeting) {
		if (!type->LegalTarget) {
			return false;
		}
		if (Alpha8::Verse(warhead, Delta2::Armor_Of(techno, type->Armor, warhead)) == 0.0) {
			return false;
		}
		return firer == nullptr || Delta3::Can_Target(firer, weapon, techno);
	}
	HouseClass const * const house = firer != nullptr ? firer->Owner : nullptr;
	if (house == nullptr || techno->Owner == nullptr) {
		return true;
	}
	if (house == techno->Owner || house->IsAlliedWith(techno->Owner)) {
		return Gamma11::Affects_House(warhead, house, techno->Owner);
	}
	return !Gamma1::Spares_Enemy(warhead, house, techno->Owner);
}

int Damage_Of(BulletClass const * bullet, BurstKeys const & keys, WeaponTypeClass const * weapon)
{
	int damage = weapon->Damage;
	TechnoClass const * const firer = bullet->Owner;
	if (!keys.Firepower || firer == nullptr || firer->Owner == nullptr || damage <= 0) {
		return damage;
	}
	damage = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(FPU::Chop_Multiply(firer->Owner->FirepowerMultiplier,
		firer->FirepowerMultiplier), Gamma4::Effect_Firepower(firer)), static_cast<double>(damage)));
	if (firer->HasAbility(2)) {
		damage = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(damage), RulesClass::Instance->VeteranCombat));
	}
	return damage;
}

void Launch(BulletClass * bullet, AbstractClass * aim, WeaponTypeClass * weapon, int damage, int speed, bool bright)
{
	BulletClass * const made = weapon->Projectile->CreateBullet(aim, bullet->Owner, damage, weapon->Warhead, speed, bright);
	if (made != nullptr) {
		Airburst_Weapon(made, weapon);
		Gamma6::Drop_Bomblet(made, bullet->Location, weapon);
		Airburst_Visuals(bullet, made, weapon);
	}
}

void Split(BulletClass * bullet, BurstKeys const & keys, WeaponTypeClass * weapon, bool around)
{
	CoordStruct const centre = Centre(bullet, around);
	Randomizer & random = ScenarioClass::Instance->Random;
	// The technos near enough, each used once.
	std::vector<TechnoClass *> pool;
	double const reach = keys.TargetingDistance * 256.0;
	for (int i = 0; i < TechnoClass::Array.Count; ++i) {
		TechnoClass * const techno = TechnoClass::Array.Items[i];
		if (techno == nullptr || !techno->IsAlive || techno->InLimbo || !techno->IsOnMap) {
			continue;
		}
		CoordStruct at;
		techno->GetCoords(&at);
		double const dx = static_cast<double>(at.X - centre.X);
		double const dy = static_cast<double>(at.Y - centre.Y);
		double const dz = static_cast<double>(at.Z - centre.Z);
		if (std::sqrt(dx * dx + dy * dy + dz * dz) > reach || !Candidate(bullet, keys, weapon, techno)) {
			continue;
		}
		pool.push_back(techno);
	}
	int const damage = Damage_Of(bullet, keys, weapon);
	CellStruct const middle = Cell_Of(centre);
	for (int i = 0; i < bullet->Type->Cluster; ++i) {
		AbstractClass * aim = nullptr;
		if (Chance(random) < keys.RetargetAccuracy) {
			aim = bullet->Target != nullptr ? bullet->Target : Usable(Cell_Of(bullet->TargetCoords));
		}
		while (aim == nullptr && !pool.empty()) {
			int const pick = random.RandomRanged(0, static_cast<int>(pool.size()) - 1);
			TechnoClass * const techno = pool[static_cast<std::size_t>(pick)];
			pool.erase(pool.begin() + pick);
			if (techno == bullet->Owner && !(Chance(random) < keys.SelfProbability)) {
				continue; // rerolled
			}
			aim = techno;
		}
		// LIBRARY Delta6 (Phobos 0.5): Splits.TargetCellRange= below 0 takes
		// no cell once the technos run out (that split is not fired);
		// before, as 0 (the middle cell).
		if (aim == nullptr && !(keys.TargetCellRange < 0 && Delta6::In_Series())) {
			int const range = std::max(keys.TargetCellRange, 0);
			int const dx = random.RandomRanged(-range, range);
			int const dy = random.RandomRanged(-range, range);
			aim = Usable(CellStruct{static_cast<short>(middle.X + dx), static_cast<short>(middle.Y + dy)});
		}
		if (aim != nullptr) {
			Launch(bullet, aim, weapon, damage, weapon->Speed, weapon->Bright);
		}
	}
}

void Spread(BulletClass * bullet, BurstKeys const & keys, WeaponTypeClass * weapon, bool around)
{
	CellStruct const middle = Cell_Of(Centre(bullet, around));
	int const reach = static_cast<int>(std::ceil(keys.Spread));
	struct Spot
	{
		CellClass * Cell;
		int Distance;
	};
	std::vector<Spot> cells;
	for (int dy = -reach; dy <= reach; ++dy) {
		for (int dx = -reach; dx <= reach; ++dx) {
			if (static_cast<double>(dx * dx + dy * dy) > keys.Spread * keys.Spread) {
				continue;
			}
			if (CellClass * const cell = Usable(CellStruct{static_cast<short>(middle.X + dx), static_cast<short>(middle.Y + dy)})) {
				cells.push_back(Spot{cell, dx * dx + dy * dy});
			}
		}
	}
	int const cluster = bullet->Type->Cluster;
	if (keys.UseCluster && cluster >= 0 && cluster < static_cast<int>(cells.size())) {
		std::vector<Spot> chosen;
		if (keys.RandomClusters) {
			Randomizer & random = ScenarioClass::Instance->Random;
			for (int i = 0; i < cluster; ++i) {
				int const pick = random.RandomRanged(0, static_cast<int>(cells.size()) - 1);
				chosen.push_back(cells[static_cast<std::size_t>(pick)]);
				cells.erase(cells.begin() + pick);
			}
		} else {
			std::stable_sort(cells.begin(), cells.end(), [](Spot const & a, Spot const & b) { return a.Distance < b.Distance; });
			int const count = static_cast<int>(cells.size());
			for (int i = 0; i < cluster; ++i) {
				chosen.push_back(cells[static_cast<std::size_t>(i * count / cluster)]);
			}
		}
		cells = chosen;
	}
	int const damage = Damage_Of(bullet, keys, weapon);
	for (Spot const & spot : cells) {
		Launch(bullet, spot.Cell, weapon, damage, 50, false);
	}
}

} // namespace

void Read_Burst_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	char const * const section = type->ID;
	static char const * const names[] = {"Splits", "RetargetAccuracy", "RetargetSelf", "RetargetSelf.Probability",
		"Splits.TargetingDistance", "Splits.TargetCellRange", "Splits.UseWeaponTargeting", "AirburstSpread",
		"Airburst.UseCluster", "Airburst.RandomClusters", "AroundTarget", "AirburstWeapon.ApplyFirepowerMult"};
	bool any = bursts.count(type) != 0;
	for (char const * const name : names) {
		any = any || ini->Exists(section, name);
	}
	if (!any) {
		return;
	}
	BurstKeys & keys = bursts[type];
	keys.Splits = ini->ReadBool(section, "Splits", keys.Splits);
	keys.RetargetAccuracy = Read_Chance(ini, section, "RetargetAccuracy", keys.RetargetAccuracy);
	keys.RetargetSelf = ini->ReadBool(section, "RetargetSelf", keys.RetargetSelf);
	keys.SelfProbability = Read_Chance(ini, section, "RetargetSelf.Probability", keys.SelfProbability);
	keys.TargetingDistance = ini->ReadDouble(section, "Splits.TargetingDistance", keys.TargetingDistance);
	keys.TargetCellRange = ini->ReadInteger(section, "Splits.TargetCellRange", keys.TargetCellRange);
	keys.UseWeaponTargeting = ini->ReadBool(section, "Splits.UseWeaponTargeting", keys.UseWeaponTargeting);
	keys.Spread = ini->ReadDouble(section, "AirburstSpread", keys.Spread);
	keys.UseCluster = ini->ReadBool(section, "Airburst.UseCluster", keys.UseCluster);
	keys.RandomClusters = ini->ReadBool(section, "Airburst.RandomClusters", keys.RandomClusters);
	if (ini->Exists(section, "AroundTarget")) {
		keys.HasAround = true;
		keys.Around = ini->ReadBool(section, "AroundTarget", keys.Around);
	}
	keys.Firepower = ini->ReadBool(section, "AirburstWeapon.ApplyFirepowerMult", keys.Firepower);
}

bool Burst(BulletClass * bullet)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || bursts.empty()) {
		return false;
	}
	auto const found = bursts.find(bullet->Type);
	if (found == bursts.end()) {
		return false;
	}
	BurstKeys const & keys = found->second;
	WeaponTypeClass * const weapon = bullet->Type->AirburstWeapon;
	bool const around = keys.HasAround ? keys.Around : keys.Splits;
	bool const armed = weapon != nullptr && weapon->Projectile != nullptr && ScenarioClass::Instance != nullptr;
	if (keys.Splits) {
		if (armed) {
			Split(bullet, keys, weapon, around);
		}
		return true;
	}
	if (!bullet->Type->Airburst || !armed
		|| (keys.Spread == 1.5 && !keys.UseCluster && !around && !keys.Firepower)) {
		return false;
	}
	Spread(bullet, keys, weapon, around);
	return true;
}

void Airburst_Visuals(BulletClass * bursting, BulletClass * made, WeaponTypeClass * weapon)
{
	if (!In_Series() || bursting == nullptr || made == nullptr || weapon == nullptr || made->Target == nullptr) {
		return;
	}
	CoordStruct const from = bursting->Location;
	CoordStruct buffer;
	AbstractClass * const target = made->Target;
	CoordStruct const to = (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0
		? *static_cast<ObjectClass *>(target)->GetTargetCoords(&buffer)
		: *target->GetCenterCoords(&buffer);
	HouseClass * const house = bursting->Owner != nullptr ? bursting->Owner->Owner : nullptr;
	if (weapon->IsLaser) {
		ColorStruct inner = weapon->LaserInnerColor;
		ColorStruct outer = weapon->LaserOuterColor;
		bool const single = Delta3::Single_Color(weapon);
		if (weapon->IsHouseColor && house != nullptr) {
			inner = house->LaserColor;
		}
		if ((weapon->IsHouseColor && house != nullptr) || single) {
			outer = ColorStruct{static_cast<unsigned char>(inner.R >> 1), static_cast<unsigned char>(inner.G >> 1),
				static_cast<unsigned char>(inner.B >> 1)};
		}
		LaserDrawClass * const laser = new (std::nothrow) LaserDrawClass(from, to, 0, 1, inner, outer,
			weapon->LaserOuterSpread, weapon->LaserDuration, false, true, 1.0f, 0.0f);
		if (laser != nullptr && ((weapon->IsHouseColor && house != nullptr) || single)) {
			laser->IsHouseColor = true;
		}
	}
	if (weapon->IsElectricBolt) {
		if (EBolt * const bolt = GameNew<EBolt>()) {
			bolt->AlternateColor = weapon->IsAlternateColor;
			Alpha5::Color_Bolt(bolt, weapon);
			Gamma11::Bolt_Weapon(bolt, weapon);
			Delta2::Mark_Bolt(bolt, weapon);
			Mark_Bolt_Arcs(bolt, weapon);
			bolt->Fire(from, to, 0);
		}
	}
	if (weapon->IsRadBeam) {
		if (RadBeam * const beam = RadBeam::Allocate(RadBeamType::RadBeam)) {
			bool const temporal = weapon->Warhead != nullptr && weapon->Warhead->Temporal;
			beam->SetCoordsSource(from);
			beam->SetCoordsTarget(to);
			beam->SetPeriod(15);
			beam->SetAmplitude(40.0);
			beam->SetColor(temporal ? RulesClass::Instance->ChronoBeamColor : RulesClass::Instance->RadColor);
			beam->SetZAdjust(0);
			ColorStruct color;
			if (Alpha1::Special_Color(weapon, &color)) {
				beam->SetColor(color);
			}
			if (Alpha4::Rad_Color(weapon, &color)) {
				beam->SetColor(color);
			}
			Gamma1::Style_Beam(beam, weapon, house);
		}
	}
	if (weapon->AttachedParticleSystem != nullptr) {
		GameNew<ParticleSystemClass>(weapon->AttachedParticleSystem, from, target, nullptr, to, house);
	}
}

void Reset_Bursts()
{
	bursts.clear();
}

} // namespace Delta4
} // namespace Library
