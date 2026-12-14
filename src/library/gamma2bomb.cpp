// Not game functions: library Gamma 2 (Ares 0.2), "Disappearing Ivan
// Bombs" (docs/LIBRARIES.md, "Gamma 2"; see gamma2.h).
#include "library/gamma2.h"

#include "anim/animclass.h"
#include "bomb/bombclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "library/gamma1.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "rules/rulesclass.h"
#include "techno/technoclass.h"

namespace Library {
namespace Gamma2 {

void Move_Bomb(ObjectClass * from, ObjectClass * to)
{
	if (!In_Series() || from == nullptr || to == nullptr || from == to || from->AttachedBomb == nullptr
		|| to->AttachedBomb != nullptr) {
		return;
	}
	BombClass * const bomb = from->AttachedBomb;
	to->AttachedBomb = bomb;
	to->BombVisible = from->BombVisible;
	bomb->Target = to;
	from->AttachedBomb = nullptr;
	from->BombVisible = false;
}

bool Keep_Bomb()
{
	return In_Series();
}

bool Sold_Bomb(TechnoClass * techno)
{
	if (!In_Series() || techno == nullptr || techno->AttachedBomb == nullptr) {
		return false;
	}
	BombClass * const bomb = techno->AttachedBomb;
	// Gamma 9 (0.D): IvanBomb.DetonateOnSell=no disarms it.
	if (!Gamma1::Bomb_Detonates_On_Sell(bomb)) {
		bomb->Disarm();
		return true;
	}
	RulesClass const * const rules = RulesClass::Instance;
	int const damage = Gamma1::Bomb_Damage(bomb, rules->IvanDamage);
	WarheadTypeClass * const warhead = Gamma1::Bomb_Warhead(bomb, rules->IvanWarhead);
	TechnoClass * const planter = bomb->Owner;
	CoordStruct const where = techno->Location;
	// The bomb leaves the object and turns harmless first, as Detonate
	// does before its blast.
	bomb->Disarm();
	if (warhead != nullptr) {
		MapClass::DamageArea(where, damage, planter, warhead, true, nullptr);
		CellStruct const cell{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
		LandType const land = MapClass::Instance.GetCellAt(cell)->Land;
		int const zAdjust = Game::GetExplosionZAdjust(where);
		if (AnimTypeClass * const type = MapClass::SelectDamageAnimation(damage, warhead, land, where)) {
			new AnimClass(type, where, 0, 1, 0x2600, zAdjust, false);
		}
	}
	return true;
}

} // namespace Gamma2
} // namespace Library
