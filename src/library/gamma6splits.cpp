#include "library/gamma6.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's split and airburst
// projectiles (new/projectiles/splits: [Projectile] Splits=,
// RetargetAccuracy=, AirburstSpread=, AroundTarget=); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

struct SplitKeys
{
	bool Splits = false;            // Splits=
	double RetargetAccuracy = 0.0;  // RetargetAccuracy=
	double AirburstSpread = 1.5;    // AirburstSpread=, cells
	bool HasAroundTarget = false;   // AroundTarget= given (else Splits=)
	bool AroundTarget = false;
	bool RetargetSelf = true;       // RetargetSelf= (Gamma 11)
};

std::unordered_map<BulletTypeClass const *, SplitKeys> Split_Types;

// gamemd's bomblet launch (BulletClass::Detonate's airburst): from the
// bursting projectile's place, falling (3 pi / 2) at the weapon's Speed /
// 10, turned a random 0..32 steps of 256 of the circle.
double const BurstPitch = std::bit_cast<double>(std::uint64_t{0x4012D9891049EE22});
double const StepRadians = std::bit_cast<double>(std::uint64_t{0xBF19222D989F5E57});


CellStruct Cell_Of(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)};
}

// Where the clusters look: the original target's place (AroundTarget),
// else the bursting projectile's.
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

CellClass * Usable(CellStruct const & cell)
{
	MapClass & map = MapClass::Instance;
	if (!map.IsWithinUsableArea(cell, false)) {
		return nullptr;
	}
	CellClass * const found = map.GetCellAt(cell);
	return found != &MapClass::InvalidCell ? found : nullptr;
}

// An enemy (of the firer's house; any techno for a firer without one)
// on the map within two cells of `centre`, picked at random; null when
// there is none. Gamma 11 (Ares 2.0): what `weapon` can affect instead
// (Gamma11::Split_Candidate).
TechnoClass * Nearby_Foe(BulletClass * bullet, CoordStruct const & centre, WeaponTypeClass const * weapon,
	bool retargetSelf)
{
	HouseClass const * const house = bullet->Owner != nullptr ? bullet->Owner->Owner : nullptr;
	TechnoClass * found[64];
	int count = 0;
	CellStruct const middle = Cell_Of(centre);
	for (int dy = -2; dy <= 2; ++dy) {
		for (int dx = -2; dx <= 2; ++dx) {
			CellClass * const cell = Usable(CellStruct{static_cast<short>(middle.X + dx), static_cast<short>(middle.Y + dy)});
			if (cell == nullptr) {
				continue;
			}
			for (ObjectClass * object = cell->FirstObject; object != nullptr && count < 64; object = object->NextObject) {
				if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 || !object->IsAlive
					|| object->InLimbo || !object->IsOnMap) {
					continue;
				}
				TechnoClass * const techno = static_cast<TechnoClass *>(object);
				if (Gamma_Series() >= 11) {
					if (!Gamma11::Split_Candidate(bullet, weapon, techno, retargetSelf)) {
						continue;
					}
				} else if (house != nullptr && (techno->Owner == nullptr || house->IsAlliedWith(techno->Owner))) {
					continue;
				}
				found[count++] = techno;
			}
		}
	}
	if (count == 0) {
		return nullptr;
	}
	return found[ScenarioClass::Instance->Random.RandomRanged(0, count - 1)];
}

void Split(BulletClass * bullet, SplitKeys const & keys, WeaponTypeClass * weapon, bool around)
{
	CoordStruct const centre = Centre(bullet, around);
	Randomizer & random = ScenarioClass::Instance->Random;
	for (int i = 0; i < bullet->Type->Cluster; ++i) {
		AbstractClass * aim = nullptr;
		double const draw = static_cast<double>(random.RandomRanged(0, 0x7FFFFFFE)) * 4.656612877414201e-10;
		if (bullet->Target != nullptr && draw < keys.RetargetAccuracy) {
			aim = bullet->Target;
		} else if (TechnoClass * const foe = Nearby_Foe(bullet, centre, weapon, keys.RetargetSelf)) {
			aim = foe;
		} else {
			// A random cell of the 7 by 7 around.
			CellStruct const middle = Cell_Of(centre);
			int const dx = random.RandomRanged(-3, 3);
			int const dy = random.RandomRanged(-3, 3);
			aim = Usable(CellStruct{static_cast<short>(middle.X + dx), static_cast<short>(middle.Y + dy)});
		}
		if (aim == nullptr) {
			continue;
		}
		BulletClass * const made = weapon->Projectile->CreateBullet(aim, bullet->Owner, weapon->Damage, weapon->Warhead,
			weapon->Speed, weapon->Bright);
		if (made != nullptr) {
			Delta4::Airburst_Weapon(made, weapon); // Delta 4 (Phobos 0.4): the weapon kept
			Drop_Bomblet(made, bullet->Location, weapon);
			Delta4::Airburst_Visuals(bullet, made, weapon); // Delta 4 (Phobos 0.4)
		}
	}
}

void Spread(BulletClass * bullet, double spread, WeaponTypeClass * weapon, bool around)
{
	CellStruct const middle = Cell_Of(Centre(bullet, around));
	int const reach = static_cast<int>(std::ceil(spread));
	for (int dy = -reach; dy <= reach; ++dy) {
		for (int dx = -reach; dx <= reach; ++dx) {
			if (static_cast<double>(dx * dx + dy * dy) > spread * spread) {
				continue;
			}
			CellClass * const cell = Usable(CellStruct{static_cast<short>(middle.X + dx), static_cast<short>(middle.Y + dy)});
			if (cell == nullptr) {
				continue;
			}
			// gamemd's bomblet: speed 50, not bright.
			BulletClass * const made = weapon->Projectile->CreateBullet(cell, bullet->Owner, weapon->Damage, weapon->Warhead,
				50, false);
			if (made != nullptr) {
				Delta4::Airburst_Weapon(made, weapon); // Delta 4 (Phobos 0.4): the weapon kept
				Drop_Bomblet(made, bullet->Location, weapon);
				Delta4::Airburst_Visuals(bullet, made, weapon); // Delta 4 (Phobos 0.4)
			}
		}
	}
}

} // namespace

void Drop_Bomblet(BulletClass * made, CoordStruct const & from, WeaponTypeClass const * weapon)
{
	int const turn = ScenarioClass::Instance->Random.RandomRanged(0, 0x20);
	double const speed = static_cast<double>(weapon->Speed / 10);
	short const angle = static_cast<short>(static_cast<unsigned>(turn & 0xFF) << 8);
	double const yaw = FPU::Chop_Multiply(static_cast<double>(angle - 0x3FFF), StepRadians);
	double const x = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(BurstPitch), Math::cos(yaw)), speed);
	double const y = FPU::Chop_Multiply(FPU::Chop_Multiply(Math::cos(BurstPitch), Math::sin(yaw)), speed);
	double const z = FPU::Chop_Multiply(Math::sin(BurstPitch), speed);
	made->MoveTo(from, Vector3D<double>(x, y, z));
}

void Read_Split_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Split_Types.erase(type);
	}
	char const * const section = type->ID;
	bool const splits = ini->Exists(section, "Splits");
	bool const accuracy = ini->Exists(section, "RetargetAccuracy");
	bool const spread = ini->Exists(section, "AirburstSpread");
	bool const around = ini->Exists(section, "AroundTarget");
	bool const self = Gamma_Series() >= 11 && ini->Exists(section, "RetargetSelf");
	if (!splits && !accuracy && !spread && !around && !self) {
		return;
	}
	SplitKeys & keys = Split_Types[type];
	keys.Splits = ini->ReadBool(section, "Splits", keys.Splits);
	keys.RetargetAccuracy = ini->ReadDouble(section, "RetargetAccuracy", keys.RetargetAccuracy);
	keys.AirburstSpread = ini->ReadDouble(section, "AirburstSpread", keys.AirburstSpread);
	if (around) {
		keys.HasAroundTarget = true;
		keys.AroundTarget = ini->ReadBool(section, "AroundTarget", keys.AroundTarget);
	}
	if (self) {
		// Gamma 11 (Ares 2.0).
		keys.RetargetSelf = ini->ReadBool(section, "RetargetSelf", keys.RetargetSelf);
	}
}

bool Splits(BulletTypeClass const * type)
{
	if (!In_Series() || type == nullptr || Split_Types.empty()) {
		return false;
	}
	auto const found = Split_Types.find(type);
	return found != Split_Types.end() && found->second.Splits;
}

bool Burst(BulletClass * bullet)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr || Split_Types.empty()) {
		return false;
	}
	auto const found = Split_Types.find(bullet->Type);
	if (found == Split_Types.end()) {
		return false;
	}
	SplitKeys const & keys = found->second;
	WeaponTypeClass * const weapon = bullet->Type->AirburstWeapon;
	bool const around = keys.HasAroundTarget ? keys.AroundTarget : keys.Splits;
	if (keys.Splits) {
		// With or without Airburst=; nothing without a weapon.
		if (weapon != nullptr && weapon->Projectile != nullptr && ScenarioClass::Instance != nullptr) {
			Split(bullet, keys, weapon, around);
		}
		return true;
	}
	// gamemd's own 3 by 3 when nothing differs from it.
	if (!bullet->Type->Airburst || (keys.AirburstSpread == 1.5 && !around) || weapon == nullptr
		|| weapon->Projectile == nullptr || ScenarioClass::Instance == nullptr) {
		return false;
	}
	Spread(bullet, keys.AirburstSpread, weapon, around);
	return true;
}

void Reset_Splits()
{
	Split_Types.clear();
}

} // namespace Gamma6
} // namespace Library
