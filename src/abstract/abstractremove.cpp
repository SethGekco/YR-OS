// AbstractClass::RemoveAllInactive (wave 17a): the objects that put
// themselves on DestroyedObjects are deleted once they are dead.
#include "abstract/abstractclass.h"

#include "aircraft/aircraftclass.h"
#include "building/buildingclass.h"
#include "infantry/infantryclass.h"
#include "trigger/destroyedobjects.h"
#include "unit/unitclass.h"

#include <typeinfo>

// gamemd 0x725C70 AbstractClass::RemoveAllInactive()
void AbstractClass::RemoveAllInactive()
{
	int i = 0;
	while (i < DestroyedObjects.Count) { // 0xB0F6A8, read each step
		AbstractClass * const object = DestroyedObjects.Items[i]; // 0xB0F69C
		if (!object->IsDead()) { // slot 17
			++i;
			continue;
		}
		for (;;) {
			int const index = DestroyedObjects.FindItemIndex(object); // slot 4
			if (index == -1 || index >= DestroyedObjects.Count) {
				break;
			}
			DestroyedObjects.RemoveItem(index); // in line
		}
		if (object->Release() == 0) { // slot 2
			continue;
		}
		// The executable compares the object's RTTI type with the four
		// classes' (__RTtypeid 0x7CAA05, type_info::operator== 0x7C8AD3): the
		// exact class, not one derived from it.
		std::type_info const & type = typeid(*object);
		if (type == typeid(BuildingClass) || type == typeid(UnitClass) || type == typeid(InfantryClass)
			|| type == typeid(AircraftClass)) {
			static_cast<ObjectClass *>(object)->IsAlive = true; // +0x90
		}
		delete object; // slot 8, flag 1
	}
}
