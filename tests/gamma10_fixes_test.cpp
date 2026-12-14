// Library Gamma 10 (Ares 0.E to 1.0p1): the fixes' answers, Voxel_Damage,
// Stays_Cloaked, Save_Magic, Keeps_Crates and Building_Launcher. The hooks (BuildingClass's
// capture and KillOccupants, VoxelAnimClass's bounce,
// TechnoClass::ReceiveDamage's Reveal, the save stamp, CellClass's load,
// MapClass::RemoveCrate) and Conyard_Captured are checked by the code
// review.

#include "w10a_world.h"
#include "fakes.h"

#include "library/gamma10.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "types/weapontypeclass.h"
#include "voxelanim/voxelanimtypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

// An object that records the damage it is handed and halves it, as a call
// that changes the value would.
class Struck : public FakeObject
{
public:
	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool ignoreDefenses, bool preventPassengerEscape, HouseClass * attackingHouse) override
	{
		(void)distance;
		(void)attacker;
		(void)ignoreDefenses;
		(void)preventPassengerEscape;
		(void)attackingHouse;
		++Calls;
		Last = *damage;
		LastWarhead = warhead;
		*damage /= 2;
		return DamageState::Unaffected;
	}
	int Calls = 0;
	int Last = 0;
	WarheadTypeClass * LastWarhead = nullptr;
};

void TestVoxel()
{
	VoxelAnimTypeClass & debris = *new VoxelAnimTypeClass("G10FDEBRIS"); // kept
	WarheadTypeClass & hit = *new WarheadTypeClass("G10FHIT"); // kept
	debris.Damage = 40;
	debris.Warhead = &hit;
	Struck rock;

	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: gamemd's call", !Library::Gamma10::Voxel_Damage(&rock, &debris, 0) && rock.Calls == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Check("gamma10: dealt", Library::Gamma10::Voxel_Damage(&rock, &debris, 0) && rock.Calls == 1 && rock.Last == 40
		&& rock.LastWarhead == &hit);
	Check("gamma10: the type's damage kept", debris.Damage == 40);
	Library::Gamma10::Voxel_Damage(&rock, &debris, 0);
	Check("gamma10: the same again", rock.Calls == 2 && rock.Last == 40);
	debris.Warhead = nullptr;
	Check("gamma10: none without a warhead", Library::Gamma10::Voxel_Damage(&rock, &debris, 0) && rock.Calls == 2);
	Library::Clear();
}

void TestAnswers()
{
	unsigned const stock = 0x2B898;
	Library::Clear();
	Library::Select(Library::Id::Gamma9);
	Check("gamma9: cloak as gamemd", !Library::Gamma10::Stays_Cloaked(true, -5) && !Library::Gamma10::Stays_Cloaked(false, 0));
	Check("gamma9: gamemd's stamp", Library::Gamma10::Save_Magic(stock) == stock);
	Check("gamma9: crates dropped", !Library::Gamma10::Keeps_Crates());

	Library::Clear();
	Library::Select(Library::Id::Gamma10);
	Check("gamma10: a heal stays cloaked", Library::Gamma10::Stays_Cloaked(true, -5));
	Check("gamma10: no damage stays cloaked", Library::Gamma10::Stays_Cloaked(false, 0));
	Check("gamma10: damage uncloaks", !Library::Gamma10::Stays_Cloaked(false, 3));
	unsigned const magic = Library::Gamma10::Save_Magic(stock);
	Check("gamma10: its own stamp, the same each time", magic != stock && Library::Gamma10::Save_Magic(stock) == magic);
	Check("gamma10: crates kept", Library::Gamma10::Keeps_Crates());
	FakeBuilding silo;
	FakeUnit carrier;
	Check("gamma10: a building launcher has no locomotor", Library::Gamma10::Building_Launcher(&silo));
	Check("gamma10: a vehicle's asked", !Library::Gamma10::Building_Launcher(&carrier));
	WeaponTypeClass & declared = *new WeaponTypeClass("G10FPAYLOAD"); // kept
	Check("gamma10: a declared weapon found", Library::Gamma10::Listed_Weapon("g10fpayload") == &declared);
	int const before = WeaponTypeClass::Array.Count;
	Check("gamma10: an unknown one not made", Library::Gamma10::Listed_Weapon("G10FNOWHERE") == nullptr
		&& WeaponTypeClass::Array.Count == before);
	Library::Clear();
	Check("cleared: gamemd's read", !Library::Gamma10::Building_Launcher(&silo));
	Check("cleared", Library::Gamma10::Save_Magic(stock) == stock);
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestVoxel();
	TestAnswers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
