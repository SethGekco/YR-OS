#include "library/gamma5.h"

#include "bomb/bomblistclass.h"
#include "bullet/bulletclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "infantry/infantryclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "types/warheadtypeclass.h"

// Not game functions: library Gamma 5, Ares 0.5; gamma5.h.

namespace Library {
namespace Gamma5 {

bool In_Series()
{
	return Gamma_Series() >= 5;
}

bool C4_Ability(InfantryClass const * infantry)
{
	// HasAbility's C4 (14): the veteran or elite ability.
	return In_Series() && infantry != nullptr && infantry->HasAbility(14);
}

bool Ripple_Spares(FootClass const & unit)
{
	if (!In_Series()) {
		return false;
	}
	TechnoTypeClass const * const type = unit.GetTechnoType();
	return type != nullptr && type->SpeedType == 3; // Hover (NameTables::SpeedTypes)
}

void Plant_In_Cell(BulletClass * bullet, WarheadTypeClass const * warhead)
{
	if (!In_Series() || bullet == nullptr || warhead == nullptr || warhead->CellSpread < 0.5f) {
		return;
	}
	if (bullet->Target != nullptr
		&& (bullet->Target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) {
		return; // gamemd's plant on its target
	}
	CoordStruct const where = bullet->Location;
	CellStruct const at{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	CellClass * const cell = MapClass::Instance.GetCellAt(at);
	bool const bridge = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 && where.Z > MapClass::Instance.GetZPos(where);
	for (ObjectClass * object = bridge ? cell->AltObject : cell->FirstObject; object != nullptr; object = object->NextObject) {
		if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 || !object->IsAlive
			|| object->AttachedBomb != nullptr) {
			continue;
		}
		BombListClass::Instance.Plant(bullet->Owner, object);
		return;
	}
}

void Read_Techno_Type(TechnoTypeClass const * type, INIClass * ini)
{
	Read_Cloak_Keys(type, ini);
	Read_Sensor_Keys(type, ini);
	Read_Tiberium_Keys(type, ini);
	Read_Tag_Keys(type, ini);
}

void Read_General(CCINIClass * ini)
{
	Read_Cloak_General(ini);
	Read_Tiberium_General(ini);
	Read_Chain_General(ini);
	Read_Tag_General(ini);
}

void Reset()
{
	Reset_Defaults();
	Reset_Cloak();
	Reset_Sensors();
	Reset_Tiberium();
	Reset_Chain();
	Reset_Tags();
}

} // namespace Gamma5
} // namespace Library
