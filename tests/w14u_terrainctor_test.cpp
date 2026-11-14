// TerrainTypeClass's constructor with an ID (wave 14b, upper range).
// Expected values by hand from the disassembly: the fields after
// ObjectTypeClass's constructor, the type's place in its own list and in
// AbstractTypeClass's, and a list that cannot grow.
// VERIFIES 0x71DA80
#include "abstracttype/abstracttypeclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	DynamicVectorClass<TerrainTypeClass *> & list = TerrainTypeClass::Array;
	int const types = list.Count;
	int const abstracts = AbstractTypeClass::Array.Count;
	TerrainTypeClass * const tree = new TerrainTypeClass("W14UTREE");
	Check("the ID", std::strcmp(tree->ID, "W14UTREE") == 0);
	Check("in TerrainTypeClass::Array, its index", list.Count == types + 1 && list.Items[types] == tree
		&& tree->ArrayIndex == types);
	Check("in AbstractTypeClass::Array", AbstractTypeClass::Array.Count == abstracts + 1);
	Check("occupation bits: all three sub-cells in both theaters", tree->TemperateOccupationBits == 7
		&& tree->SnowOccupationBits == 7);
	Check("the terrain fields cleared", tree->Foundation == 0 && tree->RadarColor.R == 0 && tree->RadarColor.G == 0
		&& tree->RadarColor.B == 0 && tree->AnimationRate == 0 && tree->AnimationProbability == 0.0f
		&& !tree->WaterBound && !tree->SpawnsTiberium && !tree->IsFlammable && !tree->IsAnimated && !tree->IsVeinhole
		&& tree->FoundationData == nullptr);
	Check("the object flags", tree->RadarInvisible && !tree->Selectable && !tree->LegalTarget && tree->Insignificant
		&& tree->IsLogic);
	Check("strength -1, armor 6", tree->Strength == -1 && tree->Armor == 6);

	TerrainTypeClass * const rock = new TerrainTypeClass("W14UROCK");
	Check("a second type: the next index", rock->ArrayIndex == types + 1 && list.Items[types + 1] == rock);

	// A list on a block it does not own, full: AddItem cannot grow it, the
	// type is not added and its index is -1.
	TerrainTypeClass ** const items = list.Items;
	int const count = list.Count;
	int const capacity = list.Capacity;
	bool const allocated = list.IsAllocated;
	TerrainTypeClass * block[1] = {tree};
	list.Items = block;
	list.Count = 1;
	list.Capacity = 1;
	list.IsAllocated = false;
	TerrainTypeClass * const stray = new TerrainTypeClass("W14USTRAY");
	Check("a full borrowed list: not added, index -1", list.Count == 1 && stray->ArrayIndex == -1);
	list.Items = items;
	list.Count = count;
	list.Capacity = capacity;
	list.IsAllocated = allocated;

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
