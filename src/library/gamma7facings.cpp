// Library Gamma 7 (Ares 0.9): more facings (new/facings,
// new/weapons/anim, new/projectiles/animations): an SHP vehicle's
// Facings= past 8, a weapon's 16 or 32 muzzle flashes, a rotating
// projectile's AnimLength=; gamma7.h.

#include "library/gamma7.h"

#include "bullet/bulletclass.h"
#include "bullettype/bullettypeclass.h"
#include "game/globals.h"
#include "ini/iniclass.h"
#include "techno/technoclass.h"
#include "types/weapontypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <unordered_map>

namespace Library {
namespace Gamma7 {

namespace {

std::unordered_map<BulletTypeClass const *, int> Lengths; // AnimLength= as given

// The largest power of two from 8 not above `count` (at most 2^15, a
// facing's own steps), as its exponent; 0 below 8.
int Facing_Bits(int count)
{
	if (count < 8) {
		return 0;
	}
	int bits = 3;
	while (bits < 15 && (1 << (bits + 1)) <= count) {
		++bits;
	}
	return bits;
}

// `raw` as the nearest of 2^bits facings, an eighth turn on (gamemd's
// eight: ((raw >> 12) + 1) / 2 + 1, within 8).
int Facing_Index(unsigned raw, int bits)
{
	int const count = 1 << bits;
	return static_cast<int>(((((raw & 0xFFFFu) >> (15 - bits)) + 1) >> 1) + static_cast<unsigned>(count / 8))
		& (count - 1);
}

} // namespace

int Shape_Facing(UnitClass * unit, int fallback)
{
	if (!In_Series() || unit == nullptr || unit->Type == nullptr || unit->Type->Facings <= 8 || unit->IsDisguised()) {
		return fallback;
	}
	DirStruct const body = unit->PrimaryFacing.Current();
	return Facing_Index(static_cast<unsigned short>(body.Raw), Facing_Bits(unit->Type->Facings));
}

int Shape_Facings(UnitTypeClass const * type)
{
	if (!In_Series() || type == nullptr || type->Facings <= 8) {
		return 8;
	}
	return 1 << Facing_Bits(type->Facings);
}

AnimTypeClass * Facing_Flash(TechnoClass const * techno, WeaponTypeClass const * weapon, AnimTypeClass * fallback)
{
	if (!In_Series() || techno == nullptr || weapon == nullptr || weapon->Anim.Count <= 8) {
		return fallback;
	}
	DirStruct facing;
	techno->GetRealFacing(&facing);
	int const bits = Facing_Bits(weapon->Anim.Count);
	return weapon->Anim.Items[Facing_Index(static_cast<unsigned short>(facing.Raw), bits)];
}

void Read_Projectile_Keys(BulletTypeClass const * type, INIClass * ini)
{
	if (!In_Series() || type == nullptr || ini == nullptr || !ini->Exists(type->ID, "AnimLength")) {
		return;
	}
	auto const found = Lengths.find(type);
	Lengths[type] = ini->ReadInteger(type->ID, "AnimLength", found != Lengths.end() ? found->second : 1);
}

int Rotating_Frame(BulletClass const * bullet, int frame)
{
	if (!In_Series() || bullet == nullptr || bullet->Type == nullptr) {
		return frame;
	}
	auto const found = Lengths.find(bullet->Type);
	int const length = found != Lengths.end() ? found->second : 1;
	if (length <= 1) {
		return frame;
	}
	// One frame every AnimRate= frames, by the game's clock (so not from
	// the first); an AnimRate= of 0, a division by zero in Ares, holds the
	// first (modelled).
	int const rate = bullet->Type->AnimRate;
	int const step = rate > 0 ? (Unsorted::CurrentFrame / rate) % length : 0;
	return frame * length + step;
}

void Reset_Facings()
{
	Lengths.clear();
}

} // namespace Gamma7
} // namespace Library
