// CellClass's loading and its save image (wave 18a).
#include "cell/cellclass.h"

#include "library/gamma10.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "runtime/vectorclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

namespace {

void Swizzle(void * field)
{
	SwizzleManagerClass::Instance.Swizzle(static_cast<void **>(field)); // 0xB0C110; 0x6CF240
}

} // namespace

// gamemd 0x4839F0 CellClass::Load(IStream *)
long OPENYR_SYSTEM_CALL CellClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (AbstractClass's, 0x4101C0, then the four
	// vtables; `this` is never null here): these two cleared.
	LightConvert = nullptr; // +0x34
	Passability = 0;        // +0x4C
	if (FoggedObjects != nullptr) { // +0x28: the saved pointer
		// operator new(0x18), VectorClass(0, nullptr) (0x488080), the
		// vtable 0x7E44F4, growth 10, nothing in it.
		FoggedObjects = new (std::nothrow) DynamicVectorClass<FoggedObjectClass *>();
		// The count's stack slot is not set before a read that may give
		// fewer bytes, as in the executable.
		int count;
		if constexpr (Fixes::Enabled) {
			// FIX CellLoadFoggedCount: the executable reads the count into
			// an uninitialized stack word, which keeps its garbage when the
			// stream gives fewer than four bytes (C++ cannot reproduce that
			// garbage; the default build leaves the word uninitialized);
			// this starts it at 0.
			count = 0;
		}
		long const read = stream->Read(&count, 4, nullptr); // slot 3 (+0x0C)
		if (static_cast<int>(read) < 0) {
			return read;
		}
		for (int i = 0; i < count; ++i) {
			unsigned id = 0;
			if (static_cast<int>(stream->Read(&id, 4, nullptr)) < 0) {
				return 0; // quirk kept: the rest is skipped
			}
			// AddItem in line (a list that cannot be had is not written to).
			if (FoggedObjects != nullptr) {
				FoggedObjects->AddItem(TriggerImage::FromId<FoggedObjectClass>(id));
			}
		}
		if (FoggedObjects != nullptr) {
			for (int i = 0; i < FoggedObjects->Count; ++i) {
				Swizzle(&FoggedObjects->Items[i]);
			}
		}
	}
	PixelFX = nullptr; // +0xFC
	CellClass *& slot = MapClass::Instance.Cells.Items[MapCoords.Y * 0x200 + MapCoords.X]; // 0x87F924; +0x26, +0x24
	if (slot != nullptr) {
		delete slot; // slot 8 with 1
		slot = nullptr;
	}
	slot = this;
	Swizzle(&BridgeOwnerCell); // +0x2C
	Swizzle(&unknown_30);      // +0x30
	Swizzle(&AttachedTag);     // +0x3C
	Swizzle(&Jumpjet);         // +0xE0
	Swizzle(&FirstObject);     // +0xE4
	Swizzle(&AltObject);       // +0xE8
	Swizzle(&RadSite);         // +0xF8
	Swizzle(&Rubble);          // +0x40
	// LIBRARY Gamma10 (Ares 1.0): the crates kept.
	if ((OverlayTypeIndex == 0xB3 || OverlayTypeIndex == 0xF2) // +0x44
		&& (Library::Points ? !Library::Gamma10::Keeps_Crates() : true)) {
		OverlayTypeIndex = -1;
		OverlayData = 0; // +0x11E
	}
	return 0;
}

void CellClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put16(image, 0x24, static_cast<unsigned short>(MapCoords.X));
	Put16(image, 0x26, static_cast<unsigned short>(MapCoords.Y));
	Put32(image, 0x28, IdOf(FoggedObjects));
	Put32(image, 0x2C, IdOf(BridgeOwnerCell));
	Put32(image, 0x30, IdOf(unknown_30));
	Put32(image, 0x34, IdOf(LightConvert));
	Put32(image, 0x38, static_cast<unsigned>(IsoTileTypeIndex));
	Put32(image, 0x3C, IdOf(AttachedTag));
	Put32(image, 0x40, IdOf(Rubble));
	Put32(image, 0x44, static_cast<unsigned>(OverlayTypeIndex));
	Put32(image, 0x48, static_cast<unsigned>(SmudgeTypeIndex));
	Put32(image, 0x4C, static_cast<unsigned>(Passability));
	Put32(image, 0x50, static_cast<unsigned>(WallOwnerIndex));
	Put32(image, 0x54, static_cast<unsigned>(InfantryOwnerIndex));
	Put32(image, 0x58, static_cast<unsigned>(AltInfantryOwnerIndex));
	Put32(image, 0x5C, static_cast<unsigned>(VisibleFrame));
	Put32(image, 0x60, static_cast<unsigned>(unknown_60));
	Put32(image, 0x64, static_cast<unsigned>(RedrawFrame));
	Put32(image, 0x68, static_cast<unsigned>(InViewportRect.X));
	Put32(image, 0x6C, static_cast<unsigned>(InViewportRect.Y));
	Put32(image, 0x70, static_cast<unsigned>(InViewportRect.Width));
	Put32(image, 0x74, static_cast<unsigned>(InViewportRect.Height));
	Put32(image, 0x78, CloakedByHouses);
	for (int i = 0; i < 0x18; ++i) {
		Put16(image, 0x7C + i * 2, SensorsOfHouses[i]);
		Put16(image, 0xAC + i * 2, DisguiseSensorsOfHouses[i]);
	}
	Put32(image, 0xDC, BaseSpacerOfHouses);
	Put32(image, 0xE0, IdOf(Jumpjet));
	Put32(image, 0xE4, IdOf(FirstObject));
	Put32(image, 0xE8, IdOf(AltObject));
	Put32(image, 0xEC, static_cast<unsigned>(Land));
	std::memcpy(image + 0xF0, &RadLevel, 8); // a little-endian double, as the executable's
	Put32(image, 0xF8, IdOf(RadSite));
	Put32(image, 0xFC, IdOf(PixelFX));
	Put32(image, 0x100, static_cast<unsigned>(OccupyHeightsCoveringMe));
	Put32(image, 0x104, Intensity);
	Put16(image, 0x108, Ambient);
	Put16(image, 0x10A, Intensity_Normal);
	Put16(image, 0x10C, Intensity_Terrain);
	Put16(image, 0x10E, Color1_Blue);
	Put16(image, 0x110, Color2_Red);
	Put16(image, 0x112, Color2_Green);
	Put16(image, 0x114, Color2_Blue);
	Put16(image, 0x116, static_cast<unsigned short>(TubeIndex));
	image[0x118] = static_cast<unsigned char>(unknown_118);
	image[0x119] = IsIceGrowthAllowed ? 1 : 0;
	image[0x11A] = static_cast<unsigned char>(SubTileIndex);
	image[0x11B] = static_cast<unsigned char>(Level);
	image[0x11C] = SlopeIndex;
	image[0x11D] = static_cast<unsigned char>(unknown_11D);
	image[0x11E] = OverlayData;
	image[0x11F] = SmudgeData;
	image[0x120] = static_cast<unsigned char>(Visibility);
	image[0x121] = static_cast<unsigned char>(Foggedness);
	image[0x122] = BlockedNeighbours;
	Put32(image, 0x124, OccupationFlags);
	Put32(image, 0x128, AltOccupationFlags);
	Put32(image, 0x12C, AltFlags);
	Put32(image, 0x130, static_cast<unsigned>(ShroudCounter));
	Put32(image, 0x134, static_cast<unsigned>(GapsCoveringThisCell));
	image[0x138] = VisibilityChanged ? 1 : 0;
	Put32(image, 0x13C, static_cast<unsigned>(unknown_13C));
	Put32(image, 0x140, Flags);
}

void CellClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	MapCoords.X = static_cast<short>(Get16(image, 0x24));
	MapCoords.Y = static_cast<short>(Get16(image, 0x26));
	// Pointers as ids until Load replaces or swizzles them.
	FoggedObjects = FromId<DynamicVectorClass<FoggedObjectClass *>>(Get32(image, 0x28));
	BridgeOwnerCell = FromId<CellClass>(Get32(image, 0x2C));
	unknown_30 = FromId<AbstractClass>(Get32(image, 0x30));
	LightConvert = FromId<LightConvertClass>(Get32(image, 0x34));
	IsoTileTypeIndex = static_cast<int>(Get32(image, 0x38));
	AttachedTag = FromId<TagClass>(Get32(image, 0x3C));
	Rubble = FromId<BuildingTypeClass>(Get32(image, 0x40));
	OverlayTypeIndex = static_cast<int>(Get32(image, 0x44));
	SmudgeTypeIndex = static_cast<int>(Get32(image, 0x48));
	Passability = static_cast<int>(Get32(image, 0x4C));
	WallOwnerIndex = static_cast<int>(Get32(image, 0x50));
	InfantryOwnerIndex = static_cast<int>(Get32(image, 0x54));
	AltInfantryOwnerIndex = static_cast<int>(Get32(image, 0x58));
	VisibleFrame = static_cast<int>(Get32(image, 0x5C));
	unknown_60 = static_cast<int>(Get32(image, 0x60));
	RedrawFrame = static_cast<int>(Get32(image, 0x64));
	InViewportRect = RectangleStruct{static_cast<int>(Get32(image, 0x68)), static_cast<int>(Get32(image, 0x6C)),
		static_cast<int>(Get32(image, 0x70)), static_cast<int>(Get32(image, 0x74))};
	CloakedByHouses = Get32(image, 0x78);
	for (int i = 0; i < 0x18; ++i) {
		SensorsOfHouses[i] = static_cast<unsigned short>(Get16(image, 0x7C + i * 2));
		DisguiseSensorsOfHouses[i] = static_cast<unsigned short>(Get16(image, 0xAC + i * 2));
	}
	BaseSpacerOfHouses = Get32(image, 0xDC);
	Jumpjet = FromId<FootClass>(Get32(image, 0xE0));
	FirstObject = FromId<ObjectClass>(Get32(image, 0xE4));
	AltObject = FromId<ObjectClass>(Get32(image, 0xE8));
	Land = static_cast<LandType>(Get32(image, 0xEC));
	std::memcpy(&RadLevel, image + 0xF0, 8);
	RadSite = FromId<RadSiteClass>(Get32(image, 0xF8));
	PixelFX = FromId<PixelFXClass>(Get32(image, 0xFC));
	OccupyHeightsCoveringMe = static_cast<int>(Get32(image, 0x100));
	Intensity = Get32(image, 0x104);
	Ambient = static_cast<unsigned short>(Get16(image, 0x108));
	Intensity_Normal = static_cast<unsigned short>(Get16(image, 0x10A));
	Intensity_Terrain = static_cast<unsigned short>(Get16(image, 0x10C));
	Color1_Blue = static_cast<unsigned short>(Get16(image, 0x10E));
	Color2_Red = static_cast<unsigned short>(Get16(image, 0x110));
	Color2_Green = static_cast<unsigned short>(Get16(image, 0x112));
	Color2_Blue = static_cast<unsigned short>(Get16(image, 0x114));
	TubeIndex = static_cast<short>(Get16(image, 0x116));
	unknown_118 = static_cast<char>(image[0x118]);
	IsIceGrowthAllowed = image[0x119] != 0;
	SubTileIndex = static_cast<char>(image[0x11A]);
	Level = static_cast<char>(image[0x11B]);
	SlopeIndex = image[0x11C];
	unknown_11D = static_cast<char>(image[0x11D]);
	OverlayData = image[0x11E];
	SmudgeData = image[0x11F];
	Visibility = static_cast<char>(image[0x120]);
	Foggedness = static_cast<char>(image[0x121]);
	BlockedNeighbours = image[0x122];
	OccupationFlags = Get32(image, 0x124);
	AltOccupationFlags = Get32(image, 0x128);
	AltFlags = Get32(image, 0x12C);
	ShroudCounter = static_cast<int>(Get32(image, 0x130));
	GapsCoveringThisCell = static_cast<int>(Get32(image, 0x134));
	VisibilityChanged = image[0x138] != 0;
	unknown_13C = static_cast<int>(Get32(image, 0x13C));
	Flags = Get32(image, 0x140);
}
