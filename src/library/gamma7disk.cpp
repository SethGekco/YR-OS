// Library Gamma 7 (Ares 0.A): disk lasers; gamma7.h. [AudioVisual]
// DiskLaserAnimEnabled=, and the weapon's Bright= respected
// (new/disklaser).

#include "library/gamma7.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "ini/cciniclass.h"
#include "map/mapclass.h"
#include "runtime/gamenew.h"
#include "types/weapontypeclass.h"

namespace Library {
namespace Gamma7 {

namespace {

bool DiskAnims = false; // [AudioVisual] DiskLaserAnimEnabled=

} // namespace

void Read_Disk_General(CCINIClass * ini)
{
	if (In_Series() && ini != nullptr) {
		DiskAnims = ini->ReadBool("AudioVisual", "DiskLaserAnimEnabled", DiskAnims);
	}
}

bool Disk_Anims()
{
	return In_Series() && DiskAnims;
}

void Disk_Laser_Struck(WeaponTypeClass const * weapon, int damage, CoordStruct const & where)
{
	if (!In_Series() || weapon == nullptr || weapon->Warhead == nullptr) {
		return;
	}
	if (DiskAnims) {
		// The warhead's AnimList by the damage, as a rocket's explosion.
		CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
		LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
		AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, weapon->Warhead, land, where);
		if (type != nullptr) {
			GameNew<AnimClass>(type, where, 0, 1, 0x2600u, Game::GetExplosionZAdjust(where), false);
		}
	}
	if (weapon->Bright) {
		MapClass::FlashbangWarheadAt(damage, weapon->Warhead, where, false, 0u);
	}
}

void Reset_Disk()
{
	DiskAnims = false;
}

} // namespace Gamma7
} // namespace Library
