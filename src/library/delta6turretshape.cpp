// Library Delta 6 (Phobos 0.5): "Independent SHP Vehicle Turret Files";
// delta6.h.
//
// gamemd draws an SHP vehicle's turret (UnitClass::DrawAsSHP) from the
// body's own shape, the 32 frames after the walking ones (WalkFrames= x
// the facings). From Delta 6 a shape named after the vehicle's image with
// "TUR" added (HTNK: HTNKTUR.SHP) holds the turret instead, its 32 frames
// from frame 0 (its second half the matching shadows, as the body's).
//
// Modelled: looked up once per type (MixFileClass::Retrieve, the image's
// name as its type has it); gamemd draws no shadow for an SHP turret and
// neither does this.

#include "library/delta6.h"

#include "mix/mixfileclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <unordered_map>

namespace Library {
namespace Delta6 {

// The lookup (a seam for the tests).
void * (*Turret_Lookup)(char const * name) = [](char const * name) -> void * {
	return MixFileClass::Retrieve(name, false);
};

namespace {

std::unordered_map<UnitTypeClass const *, SHPStruct *> shapes; // null: none

} // namespace

SHPStruct * Turret_Shape(UnitTypeClass const * type)
{
	if (!In_Series() || type == nullptr) {
		return nullptr;
	}
	auto const found = shapes.find(type);
	if (found != shapes.end()) {
		return found->second;
	}
	char name[sizeof(type->ImageFile) + 8];
	std::snprintf(name, sizeof(name), "%sTUR.SHP", type->ImageFile[0] != '\0' ? type->ImageFile : type->ID);
	SHPStruct * const shape = static_cast<SHPStruct *>(Turret_Lookup(name));
	shapes[type] = shape;
	return shape;
}

void Reset_Turret_Shape()
{
	shapes.clear();
}

} // namespace Delta6
} // namespace Library
