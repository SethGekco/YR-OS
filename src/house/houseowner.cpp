// HouseClass's alliance changes by an object's owner (wave 21b, middle
// range). Neither has a caller in the executable.
#include "house/houseclass.h"

// gamemd 0x502100 HouseClass::MakeAllyOfOwner(AbstractClass *, bool) (?)
void HouseClass::MakeAllyOfOwner(AbstractClass * object, bool announce)
{
	if (object != nullptr) {
		// The owner's slot 15 takes no arguments; `announce`, pushed before
		// it, stays on the stack as MakeAlly's second argument.
		MakeAlly(object->GetOwningHouse(), announce); // +0x3C; 0x4F9B70
	}
}

// gamemd 0x502130 HouseClass::MakeEnemyOfOwner(AbstractClass *, bool) (?)
void HouseClass::MakeEnemyOfOwner(AbstractClass * object, bool announce)
{
	if (object != nullptr) {
		MakeEnemy(object->GetOwningHouse(), announce); // +0x3C; 0x4F9F90
	}
}
