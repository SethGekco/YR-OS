// VERIFIES 0x457630 (BuildingClass::FirstActiveSWIdx)
// VERIFIES 0x457690 (BuildingClass::SecondActiveSWIdx)
// VERIFIES 0x45F040 (BuildingTypeClass::GetImage)
// VERIFIES 0x45F160 (BuildingTypeClass::GetRubbleImage)
//
// Expected values worked out by hand from the pseudocode. The image files
// are small files written to the working directory and removed again; the
// generic name of "w7l_bts.tmp" is the same name with 'G' as its second
// character, "wGl_bts.tmp".
#include "fakes.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "super/superclass.h"
#include "super/superweapontypeclass.h"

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

void WriteFile(char const * name, unsigned char const * bytes, int count)
{
	std::FILE * const file = std::fopen(name, "wb");
	if (file == nullptr) {
		std::printf("FAIL cannot write %s\n", name);
		++failures;
		return;
	}
	std::fwrite(bytes, 1, static_cast<unsigned>(count), file);
	std::fclose(file);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// FirstActiveSWIdx / SecondActiveSWIdx
	{
		static HouseClass house;
		static BuildingTypeClass aux;
		aux.ArrayIndex = 4;
		static SuperWeaponTypeClass plainType{};
		static SuperWeaponTypeClass needyType{};
		needyType.AuxBuilding = &aux;
		static SuperClass plain{};
		plain.Type = &plainType;
		static SuperClass needy{};
		needy.Type = &needyType;

		DynamicVectorClass<SuperClass *> & supers = SuperClass::Array;
		SuperClass ** const savedItems = supers.Items;
		int const savedCount = supers.Count;
		int const savedCapacity = supers.Capacity;
		bool const savedAllocated = supers.IsAllocated;
		SuperClass * items[2] = {&plain, &needy};
		supers.Items = items;
		supers.Count = 2;
		supers.Capacity = 2;
		supers.IsAllocated = false;

		static BuildingTypeClass type;
		static FakeBuilding building;
		building.Type = &type;
		building.Owner = &house;

		type.SuperWeapon = -1;
		type.SuperWeapon2 = -1;
		Check("no superweapons: -1 and -1", building.FirstActiveSWIdx() == -1 && building.SecondActiveSWIdx() == -1);

		type.SuperWeapon = 0;
		type.SuperWeapon2 = 1;
		Check("first: a weapon that needs no other building", building.FirstActiveSWIdx() == 0);
		Check("second: the building it needs is not there", building.SecondActiveSWIdx() == -1);
		house.ActiveBuildingTypes.GetItemCount(4); // grows the counter to hold index 4
		house.ActiveBuildingTypes.Items[4] = 1;
		Check("second: the building it needs is there", building.SecondActiveSWIdx() == 1);
		Check("first: unchanged by that", building.FirstActiveSWIdx() == 0);
		house.ActiveBuildingTypes.Items[3] = 2;
		house.ActiveBuildingTypes.Items[4] = 0;
		Check("second: only the needed type's count is read", building.SecondActiveSWIdx() == -1);

		type.SuperWeapon = 1;
		type.SuperWeapon2 = 0;
		Check("first: the same test on the first index", building.FirstActiveSWIdx() == -1);
		Check("second: a plain weapon", building.SecondActiveSWIdx() == 0);
		house.ActiveBuildingTypes.Items[4] = 3;
		Check("first: any count above 0 will do", building.FirstActiveSWIdx() == 1);
		type.SuperWeapon = -1;
		type.SuperWeapon2 = -1;

		supers.Items = savedItems;
		supers.Count = savedCount;
		supers.Capacity = savedCapacity;
		supers.IsAllocated = savedAllocated;
	}

	// GetImage
	{
		unsigned char const own[12] = {0, 0, 5, 0, 6, 0, 1, 0, 0xA1, 0xA2, 0xA3, 0xA4};
		unsigned char const shared[10] = {0, 0, 7, 0, 8, 0, 2, 0, 0xB1, 0xB2};
		std::remove("w7l_bts.tmp");
		std::remove("wGl_bts.tmp");

		static BuildingTypeClass type;
		std::strcpy(type.TheaterSpecificID, "w7l_bts.tmp");
		WriteFile("w7l_bts.tmp", own, 12);
		WriteFile("wGl_bts.tmp", shared, 10);

		type.DemandLoad = false;
		Check("GetImage: no demand loading, no image", type.GetImage() == nullptr && !type.ImageAllocated);

		type.DemandLoad = true;
		SHPStruct * const first = type.GetImage();
		Check("GetImage: the theater's own file is read", first != nullptr && type.Image == first && std::memcmp(first, own, 12) == 0);
		Check("GetImage: and marked as allocated", type.ImageAllocated);
		std::remove("w7l_bts.tmp");
		Check("GetImage: an image once had is answered without reading", type.GetImage() == first);
		::operator delete(first);
		type.Image = nullptr;
		type.ImageAllocated = false;

		SHPStruct * const second = type.GetImage();
		Check("GetImage: without the theater's file the generic one is read", second != nullptr && type.Image == second && std::memcmp(second, shared, 10) == 0);
		Check("GetImage: generic image marked as allocated", type.ImageAllocated);
		Check("GetImage: the type's own name is left alone", std::strcmp(type.TheaterSpecificID, "w7l_bts.tmp") == 0);
		::operator delete(second);
		type.Image = nullptr;
		type.ImageAllocated = false;
		std::remove("wGl_bts.tmp");

		Check("GetImage: neither file, no image", type.GetImage() == nullptr && !type.ImageAllocated);

		WriteFile("wGl_bts.tmp", shared, 10);
		type.TheaterSpecificID[0] = '\0';
		Check("GetImage: no name, nothing is read", type.GetImage() == nullptr && !type.ImageAllocated);
		std::remove("wGl_bts.tmp");

		// Through the slot, as the callers reach it.
		ObjectTypeClass const * const base = &type;
		static SHPStruct ready{};
		type.Image = &ready;
		Check("GetImage: slot 39 is this function", base->GetImage() == &ready);
		type.Image = nullptr;
	}

	// GetRubbleImage
	{
		static BuildingTypeClass type;
		static SHPStruct rubble{};
		static SHPStruct shape{};
		SHPStruct * image = &rubble;
		int frame = 77;

		type.Rubble = &rubble;
		type.LeaveRubble = false;
		Check("GetRubbleImage: a type that leaves no rubble", !type.GetRubbleImage(&image, &frame) && image == &rubble && frame == 77);
		type.LeaveRubble = true;
		Check("GetRubbleImage: nowhere to put the image", !type.GetRubbleImage(nullptr, &frame) && frame == 77);

		image = nullptr;
		Check("GetRubbleImage: the rubble shape, frame 0", type.GetRubbleImage(&image, &frame) && image == &rubble && frame == 0);

		type.Rubble = nullptr;
		type.Image = &shape;
		shape.Frames = 8;
		image = nullptr;
		frame = 77;
		Check("GetRubbleImage: frame 3 of an image with 8 frames", type.GetRubbleImage(&image, &frame) && image == &shape && frame == 3);
		shape.Frames = 7;
		image = nullptr;
		frame = 77;
		Check("GetRubbleImage: 7 frames are too few; the image is still handed out", !type.GetRubbleImage(&image, &frame) && image == &shape && frame == 77);

		type.Image = nullptr;
		image = &shape;
		Check("GetRubbleImage: no image at all", !type.GetRubbleImage(&image, &frame) && image == nullptr && frame == 77);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
