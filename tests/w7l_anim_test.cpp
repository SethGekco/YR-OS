// VERIFIES 0x424B50 (AnimClass::SetOwnerObject)
// VERIFIES 0x410230 (AbstractClass::Create_ID)
//
// Expected values worked out by hand from the disassembly: an attached
// animation's Location is its map position less the owner's, a detached
// one's the sum again; the layer follows AnimClass::InWhichLayer (Ground
// with an owner, Air for an animation without a type).
#include "fakes.h"

#include "anim/animclass.h"
#include "display/displayclass.h"
#include "scenario/scenarioclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// An owner that counts being told it burns no longer (slot 95).
class Owner : public FakeObject
{
public:
	void Extinguish() override { ++Extinguished; }
	int Extinguished = 0;
};

bool At(ObjectClass const & object, int x, int y, int z)
{
	return object.Location.X == x && object.Location.Y == y && object.Location.Z == z;
}

bool InLayer(ObjectClass * object, Layer layer)
{
	int const index = LayerArray[static_cast<int>(layer)].FindItemIndex(object);
	return index != -1 && index < LayerArray[static_cast<int>(layer)].Count;
}

} // namespace

int main()
{
	DynamicVectorClass<AnimClass *> & anims = AnimClass::Array;
	AnimClass ** const savedItems = anims.Items;
	int const savedCount = anims.Count;
	int const savedCapacity = anims.Capacity;
	bool const savedAllocated = anims.IsAllocated;
	AnimClass * items[3] = {};
	anims.Items = items;
	anims.Count = 0;
	anims.Capacity = 3;
	anims.IsAllocated = false;

	static Owner owner;
	owner.Location = CoordStruct{400, 500, 60};
	static Owner second;
	second.Location = CoordStruct{-100, 50, 0};
	static FakeAnim anim;
	anim.Location = CoordStruct{1000, 2000, 300};
	static FakeAnim other;
	other.Location = CoordStruct{10, 20, 30};
	items[0] = &other;
	items[1] = &anim;
	anims.Count = 2;

	// Nothing to leave, nothing to join.
	anim.SetOwnerObject(nullptr);
	Check("null to null: nothing changes", anim.OwnerObject == nullptr && At(anim, 1000, 2000, 300) && anim.LastLayer == Layer::None);

	// Joining an owner: the position becomes relative, the owner is
	// marked, and the animation goes into the ground layer whether it is
	// on the map or not.
	anim.SetOwnerObject(&owner);
	Check("attach: the owner is kept", anim.OwnerObject == &owner);
	Check("attach: the position is relative to the owner", At(anim, 600, 1500, 240));
	Check("attach: the owner is marked", owner.HasParachute && owner.Extinguished == 0);
	Check("attach: into the ground layer, though not on the map", anim.LastLayer == Layer::Ground && InLayer(&anim, Layer::Ground));
	{
		CoordStruct where;
		anim.GetCoords(&where);
		Check("attach: the map position is unchanged", where.X == 1000 && where.Y == 2000 && where.Z == 300);
	}

	// Leaving it while off the map: the layers are not touched, so the
	// animation stays in the ground layer.
	owner.Location = CoordStruct{450, 500, 0};
	anim.SetOwnerObject(nullptr);
	Check("detach: no owner", anim.OwnerObject == nullptr);
	Check("detach: the position on the map, with the owner's now", At(anim, 1050, 2000, 240));
	Check("detach: the only follower puts the owner out", owner.Extinguished == 1 && !owner.HasParachute);
	Check("detach off the map: the layers are left alone", anim.LastLayer == Layer::Ground && InLayer(&anim, Layer::Ground));

	// On the map the layer follows: Air for an animation without a type.
	anim.IsOnMap = true;
	anim.SetOwnerObject(&owner);
	Check("attach on the map: ground layer", anim.LastLayer == Layer::Ground && At(anim, 600, 1500, 240));
	anim.SetOwnerObject(nullptr);
	Check("detach on the map: back into its own layer", anim.LastLayer == Layer::Air && InLayer(&anim, Layer::Air) && !InLayer(&anim, Layer::Ground));
	Check("detach on the map: the owner is put out again", owner.Extinguished == 2 && !owner.HasParachute);

	// Two followers: the first to leave does not put the owner out.
	anim.SetOwnerObject(&owner);
	other.SetOwnerObject(&owner);
	Check("two followers: both relative", At(anim, 600, 1500, 240) && At(other, -440, -480, 30));
	anim.SetOwnerObject(nullptr);
	Check("two followers: the first leaves the owner burning", owner.Extinguished == 2 && owner.HasParachute);
	other.SetOwnerObject(nullptr);
	Check("two followers: the last puts it out", owner.Extinguished == 3 && !owner.HasParachute && At(other, 10, 20, 30));

	// Only animations in the array count as followers.
	anim.SetOwnerObject(&owner);
	other.SetOwnerObject(&owner);
	anims.Count = 1; // `other` alone
	anim.SetOwnerObject(nullptr);
	Check("the array is what is searched: another follower found", owner.Extinguished == 3 && owner.HasParachute);
	anims.Count = 0;
	other.SetOwnerObject(nullptr);
	Check("an empty array: nobody else follows", owner.Extinguished == 4 && !owner.HasParachute);
	anims.Count = 2;

	// From one owner straight to another.
	anim.SetOwnerObject(&owner);
	anim.SetOwnerObject(&second);
	Check("owner to owner: the first is left", owner.Extinguished == 5 && !owner.HasParachute);
	Check("owner to owner: the second is joined", anim.OwnerObject == &second && second.HasParachute && second.Extinguished == 0);
	Check("owner to owner: relative to the second", At(anim, 1150, 1950, 240));
	// Joining the owner already followed leaves and joins it again.
	anim.SetOwnerObject(&second);
	Check("the same owner again: put out, then marked", second.Extinguished == 1 && second.HasParachute && anim.OwnerObject == &second && At(anim, 1150, 1950, 240));
	anim.SetOwnerObject(nullptr);

	DisplayClass::Instance.Remove(&anim);
	DisplayClass::Instance.Remove(&other);
	anims.Items = savedItems;
	anims.Count = savedCount;
	anims.Capacity = savedCapacity;
	anims.IsAllocated = savedAllocated;

	// Create_ID: the scenario's next number, 0 without a scenario.
	{
		ScenarioClass * const savedScenario = ScenarioClass::Instance;
		static ScenarioClass scenario;
		scenario.UniqueID = 41;
		ScenarioClass::Instance = &scenario;
		static FakeObject object;
		object.Create_ID();
		Check("Create_ID: the next number", object.UniqueID == 42 && scenario.UniqueID == 42 && object.Fetch_ID() == 42);
		object.Create_ID();
		Check("Create_ID: a new one each time", object.UniqueID == 43 && scenario.UniqueID == 43);
		owner.Create_ID();
		Check("Create_ID: counted across objects", owner.UniqueID == 44 && object.UniqueID == 43);
		ScenarioClass::Instance = nullptr;
		object.Create_ID();
		Check("Create_ID: 0 without a scenario", object.UniqueID == 0 && scenario.UniqueID == 44);
		ScenarioClass::Instance = savedScenario;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
