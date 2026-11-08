// VERIFIES 0x5F7090 (ObjectTypeClass::ObjectTypeClass(char const *)).
// Expected values read off the pseudocode: the defaults the constructor
// stores, ImageFile a copy of the ID, AlphaImageFile empty, the type
// appended to ObjectTypeClass::Array (and AbstractTypeClass::Array through
// its base).
#include "types/objecttypeclass.h"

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

// ObjectTypeClass is abstract (WhatAmI); a concrete kind for the test.
class PlainObjectType : public ObjectTypeClass
{
public:
	explicit PlainObjectType(char const * id) : ObjectTypeClass(id) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

} // namespace

int main()
{
	int const objectsBefore = ObjectTypeClass::Array.Count;
	int const typesBefore = AbstractTypeClass::Array.Count;

	PlainObjectType type("GAPOWR");
	Check("ID and Name", std::strcmp(type.ID, "GAPOWR") == 0 && std::strcmp(type.Name, "GAPOWR") == 0);
	Check("ImageFile is the ID", std::strcmp(type.ImageFile, "GAPOWR") == 0);
	Check("AlphaImageFile empty", type.AlphaImageFile[0] == '\0');
	Check("radial colour black", type.RadialColor.R == 0 && type.RadialColor.G == 0 && type.RadialColor.B == 0);
	Check("armor and strength zero", type.Armor == 0 && type.Strength == 0);
	Check("no images", type.Image == nullptr && !type.ImageAllocated && type.AlphaImage == nullptr);
	Check("no voxels", type.MainVoxel.VXL == nullptr && type.TurretVoxel.HVA == nullptr
	    && type.ChargerTurrets[17].VXL == nullptr && type.ChargerBarrels[0].HVA == nullptr);
	Check("sounds -1", type.CrushSound == -1 && type.AmbientSound == -1);
	Check("max dimension zero", type.MaxDimension == 0 && !type.NoSpawnAlt);
	Check("flags on by default", type.Bombable && type.Selectable && type.LegalTarget && type.AllowCellContent);
	Check("flags off by default", !type.Theater && !type.Crushable && !type.RadarInvisible && !type.Insignificant
	    && !type.Immune && !type.IsLogic && !type.Voxel && !type.NewTheater && !type.HasRadialIndicator
	    && !type.IgnoresFirestorm && !type.UseLineTrail && !type.AlternateArcticArt && !type.ArcticArtInUse);
	Check("line trail mid-grey, decrement 16", type.LineTrailColor.R == 0x80 && type.LineTrailColor.G == 0x80
	    && type.LineTrailColor.B == 0x80 && type.LineTrailColorDecrement == 0x10);
	Check("appended to ObjectTypeClass::Array", ObjectTypeClass::Array.Count == objectsBefore + 1
	    && ObjectTypeClass::Array.Items[objectsBefore] == &type);
	Check("appended to AbstractTypeClass::Array", AbstractTypeClass::Array.Count == typesBefore + 1
	    && AbstractTypeClass::Array.Items[typesBefore] == &type);

	// A full-length ID is copied whole into ImageFile, terminator included.
	PlainObjectType longName("ABCDEFGHIJKLMNOPQRSTUVWXYZ");
	Check("long ImageFile", std::strcmp(longName.ImageFile, "ABCDEFGHIJKLMNOPQRSTUVWX") == 0);

	// The loading-path default constructor leaves everything zero and
	// registers nothing.
	class Loaded : public ObjectTypeClass
	{
	public:
		AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	};
	Loaded loaded;
	Check("default constructor", !loaded.Bombable && loaded.CrushSound == 0 && loaded.LineTrailColorDecrement == 0
	    && ObjectTypeClass::Array.Count == objectsBefore + 2);

	ObjectTypeClass::Array.Clear();
	AbstractTypeClass::Array.Clear();

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
