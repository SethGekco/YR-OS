// Library Delta 3 (Phobos 0.3), batch d-7b: art Image= for every
// TechnoType (delta3art.cpp). With [General] ArtImageSwap=yes an infantry,
// vehicle or aircraft type's art Image= is put in its ImageFile around its
// art loads (Swap_Image, Restore_Image); the call sites (ObjectTypeClass::
// LoadFromINI, TechnoTypeClass::LoadFromINI and the three types' Load) are
// checked by the code review.

#include "w12n_common.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

void Rules(Library::Id id, char const * swap)
{
	CCINIClass rules;
	if (swap != nullptr) {
		rules.WriteString("General", "ArtImageSwap", swap);
	}
	Library::Clear();
	Library::Select(id);
	Library::Delta3::Reset_Art();
	Library::Delta3::Read_Art_Rules(&rules);
}

bool Named(ObjectTypeClass const & type, char const * name)
{
	return std::strcmp(type.ImageFile, name) == 0;
}

void TestSwap()
{
	CCINIClass & art = CCINIClass::INI_Art;
	art.WriteString("D3AUNIT", "Image", "D3ASWAPPED");
	art.WriteString("D3AMAN", "Image", "D3AMANART");
	art.WriteString("D3AJET", "Image", "D3AJETART");
	art.WriteString("D3AHUT", "Image", "D3AHUTART");
	UnitTypeClass & unit = *new UnitTypeClass("D3AUNIT");             // kept
	InfantryTypeClass & man = *new InfantryTypeClass("D3AMAN");       // kept
	AircraftTypeClass & jet = *new AircraftTypeClass("D3AJET");       // kept
	BuildingTypeClass & hut = *new BuildingTypeClass("D3AHUT");       // kept
	UnitTypeClass & bare = *new UnitTypeClass("D3ABARE");             // kept
	Check("the image is the ID", Named(unit, "D3AUNIT") && Named(hut, "D3AHUT"));

	Rules(Library::Id::Delta3, nullptr);
	Library::Delta3::Swap_Image(&unit);
	Check("ArtImageSwap not set: the type's own", Named(unit, "D3AUNIT"));
	Library::Delta3::Restore_Image(&unit);

	Rules(Library::Id::Delta2, "yes");
	Library::Delta3::Swap_Image(&unit);
	Check("Delta2: the type's own", Named(unit, "D3AUNIT"));
	Library::Delta3::Restore_Image(&unit);

	Rules(Library::Id::Delta3, "yes");
	Library::Delta3::Swap_Image(&unit);
	Check("a vehicle: the art Image='s", Named(unit, "D3ASWAPPED"));
	Library::Delta3::Restore_Image(&unit);
	Check("its own back after", Named(unit, "D3AUNIT"));
	Library::Delta3::Swap_Image(&man);
	Check("infantry too", Named(man, "D3AMANART"));
	Library::Delta3::Restore_Image(&man);
	Library::Delta3::Swap_Image(&jet);
	Check("aircraft too", Named(jet, "D3AJETART"));
	Library::Delta3::Restore_Image(&jet);
	Check("both back", Named(man, "D3AMAN") && Named(jet, "D3AJET"));
	Library::Delta3::Swap_Image(&hut);
	Check("a building: gamemd's own Image= (not swapped here)", Named(hut, "D3AHUT"));
	Library::Delta3::Restore_Image(&hut);
	Library::Delta3::Swap_Image(&bare);
	Check("no art Image=: the type's own", Named(bare, "D3ABARE"));
	Library::Delta3::Restore_Image(&bare);
	Check("still its own", Named(bare, "D3ABARE"));

	Library::Delta3::Reset_Art();
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestSwap();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
