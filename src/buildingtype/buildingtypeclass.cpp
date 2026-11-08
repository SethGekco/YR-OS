#include "buildingtype/buildingtypeclass.h"

namespace {

// The executable's tables, one entry per Foundation value, read from
// re/gamemd-spawn.exe at the addresses given.
int const FoundationWidths[22] = { // 0x8192B8
	1, 2, 1, 2, 2, 3, 3, 3, 4, 3, 1, 3, 4, 1, 1, 2, 2, 5, 4, 3, 6, 0,
};
int const FoundationHeights[22] = { // 0x819310
	1, 1, 2, 2, 3, 2, 3, 5, 2, 3, 3, 1, 3, 4, 5, 6, 5, 3, 4, 4, 4, 0,
};

} // namespace

// gamemd 0x45EC90 BuildingTypeClass::GetFoundationWidth() const
int BuildingTypeClass::GetFoundationWidth() const
{
	// The index is not checked; the parser only ever stores a listed value.
	return FoundationWidths[static_cast<int>(Shape)];
}

// gamemd 0x45ECA0 BuildingTypeClass::GetFoundationHeight(bool) const
int BuildingTypeClass::GetFoundationHeight(bool includeBib) const
{
	if (includeBib && Bib) {
		return FoundationHeights[static_cast<int>(Shape)] + 1;
	}
	return FoundationHeights[static_cast<int>(Shape)];
}
