// IsometricTileTypeClass's COM, saving, CRC and pointer slots and its
// footprint (wave 16b, lower range). Bodies read in the pseudocode and the
// disassembly of each address.
#include "isotiletype/isometrictiletypeclass.h"

#include "animtype/animtypeclass.h"
#include "core/basicstructures.h"
#include "lighting/lightconvertclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <cstring>

// gamemd 0x549D90 IsometricTileTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL IsometricTileTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x5AF2CE7A, 0x11D20634, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0x5AF2CE7A, 0x0634, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x544A00 IsometricTileTypeClass::IsometricTileTypeClass(noinit_t) (?)
void IsometricTileTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// DynamicVectorClass(0, nullptr) (0x54A850), its vtable 0x7ECCEC, the
	// increment 10 and the count 0.
	CellColors.Items = nullptr;
	CellColors.Capacity = 0;
	CellColors.IsInitialized = true;
	CellColors.IsAllocated = false;
	CellColors.Count = 0;
	CellColors.CapacityIncrement = 10;
	// (Then the four vtables 0x7ECC48, 0x7ECC2C, 0x7ECC24, 0x7ECC1C, which
	// the object already has.)
}

// gamemd 0x549C80 IsometricTileTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL IsometricTileTypeClass::Load(IStream * stream)
{
	DynamicVectorClass<LightConvertClass *> & converts = LightConvertClass::Array; // 0x87F698
	for (int i = 0; i < converts.Count; ++i) {
		LightConvertClass * const convert = converts.Items[i];
		if (convert != nullptr) {
			delete convert; // slot 0 with 1
		}
		converts.Items[i] = nullptr;
	}
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ConstructNoInit();
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&NextVariant)); // 0xB0C110, +0x2BC
	for (int i = 0; i < converts.Count; ++i) {
		converts.Items[i] = nullptr;
	}
	BuildCellColors(); // 0x549E90
	return 0;
}

// gamemd 0x549D70 IsometricTileTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL IsometricTileTypeClass::Save(IStream * stream, int clearDirty)
{
	long result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

// gamemd 0x549DD0 IsometricTileTypeClass::PointerExpired(AbstractClass *, bool)
void IsometricTileTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (NextVariant == object) { // +0x2BC
		NextVariant = nullptr;
	}
	if (TileAnimIndex != -1) { // +0x2C8
		// Unchecked against the count, as in the original; read within the
		// vector's capacity here.
		if (TileAnimIndex >= 0 && TileAnimIndex < AnimTypeClass::Array.Capacity
			&& static_cast<AbstractClass *>(AnimTypeClass::Array.Items[TileAnimIndex]) == object) {
			TileAnimIndex = -1;
		}
	}
}

// gamemd 0x549B70 IsometricTileTypeClass::ComputeCRC(CRCEngine &) const
void IsometricTileTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0, called directly
	crc(ArrayIndex);           // +0x294
	crc(MarbleMadnessTile);    // +0x298
	crc(NonMarbleMadnessTile); // +0x29C
	crc(unknown_2A0);          // +0x2A0
	crc(CellColors.Count);     // +0x2B4
	if (NextVariant != nullptr) { // +0x2BC
		crc(NextVariant->Fetch_ID()); // IRTTITypeInfo slot 4
	}
	crc(ToSnowTheater);        // +0x2C0
	crc(ToTemperateTheater);   // +0x2C4
	crc(TileAttachesTo);       // +0x2D4
	crc(TileZAdjust);          // +0x2D8
	crc(unknown_2DC);          // +0x2DC
	crc(Morphable);            // +0x2E0
	crc(ShadowCaster);         // +0x2E1
	crc(CellsAcross);          // +0x2E4
	crc(CellsDown);            // +0x2E8
	crc(unknown_2EC);          // +0x2EC
	crc(VariantCount);         // +0x2F0
}

// gamemd 0x544D30 IsometricTileTypeClass::GetFoundationData(bool) const
CellStruct * IsometricTileTypeClass::GetFoundationData(bool includeBib) const
{
	(void)includeBib;
	static CellStruct cells[120]; // 0xAA0E3C (made on the first call)
	IsoTileFile const * const file = reinterpret_cast<IsoTileFile const *>(GetImage()); // slot 39
	int written = 0;
	bool read = true;
	int room = 0x7FFFFFFF;
	if constexpr (Fixes::Enabled) {
		// FIX IsoTileFoundationBound: the executable reads the cells
		// through a null image when the type has no file (a fault), and
		// writes on past the static's 120 places (into the global after it,
		// 0xAA101C) for a tile of more cells; this gives just the end mark
		// without a file and keeps at most 119 cells and the mark.
		read = file != nullptr;
		room = 119;
	}
	if (read) {
		for (int index = 0; index < CellsAcross * CellsDown; ++index) {
			if (file->Cell(index) != nullptr && written < room) {
				cells[written++] = CellStruct(static_cast<short>(index % CellsAcross),
					static_cast<short>(index / CellsAcross));
			}
		}
	}
	cells[written] = CellStruct(0x7FFF, 0x7FFF); // unchecked past 120 without the fix
	return cells;
}

void IsometricTileTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	Put32(image, 0x294, static_cast<unsigned>(ArrayIndex));
	Put32(image, 0x298, static_cast<unsigned>(MarbleMadnessTile));
	Put32(image, 0x29C, static_cast<unsigned>(NonMarbleMadnessTile));
	Put32(image, 0x2A0, static_cast<unsigned>(unknown_2A0));
	// CellColors' words (its vtable at +0x2A4 stays zero).
	Put32(image, 0x2A8, IdOf(CellColors.Items));
	Put32(image, 0x2AC, static_cast<unsigned>(CellColors.Capacity));
	image[0x2B0] = CellColors.IsInitialized ? 1 : 0;
	image[0x2B1] = CellColors.IsAllocated ? 1 : 0;
	Put32(image, 0x2B4, static_cast<unsigned>(CellColors.Count));
	Put32(image, 0x2B8, static_cast<unsigned>(CellColors.CapacityIncrement));
	Put32(image, 0x2BC, IdOf(NextVariant));
	Put32(image, 0x2C0, static_cast<unsigned>(ToSnowTheater));
	Put32(image, 0x2C4, static_cast<unsigned>(ToTemperateTheater));
	Put32(image, 0x2C8, static_cast<unsigned>(TileAnimIndex));
	Put32(image, 0x2CC, static_cast<unsigned>(TileOffset.X));
	Put32(image, 0x2D0, static_cast<unsigned>(TileOffset.Y));
	Put32(image, 0x2D4, static_cast<unsigned>(TileAttachesTo));
	Put32(image, 0x2D8, static_cast<unsigned>(TileZAdjust));
	Put32(image, 0x2DC, static_cast<unsigned>(unknown_2DC));
	image[0x2E0] = Morphable ? 1 : 0;
	image[0x2E1] = ShadowCaster ? 1 : 0;
	image[0x2E2] = AllowToPlace ? 1 : 0;
	image[0x2E3] = RequiredByRMG ? 1 : 0;
	Put32(image, 0x2E4, static_cast<unsigned>(CellsAcross));
	Put32(image, 0x2E8, static_cast<unsigned>(CellsDown));
	Put32(image, 0x2EC, static_cast<unsigned>(unknown_2EC));
	Put32(image, 0x2F0, static_cast<unsigned>(VariantCount));
	image[0x2F4] = DemandLoad ? 1 : 0;
	std::memcpy(image + 0x2F5, FileName, sizeof FileName);
	image[0x305] = AllowBurrowing ? 1 : 0;
	image[0x306] = AllowTiberium ? 1 : 0;
	Put32(image, 0x308, static_cast<unsigned>(unknown_308));
}

void IsometricTileTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	ArrayIndex = static_cast<int>(Get32(image, 0x294));
	MarbleMadnessTile = static_cast<int>(Get32(image, 0x298));
	NonMarbleMadnessTile = static_cast<int>(Get32(image, 0x29C));
	unknown_2A0 = static_cast<int>(Get32(image, 0x2A0));
	// CellColors (+0x2A4 .. +0x2BB) is made anew by Load.
	NextVariant = FromId<IsometricTileTypeClass>(Get32(image, 0x2BC)); // an id until swizzled
	ToSnowTheater = static_cast<int>(Get32(image, 0x2C0));
	ToTemperateTheater = static_cast<int>(Get32(image, 0x2C4));
	TileAnimIndex = static_cast<int>(Get32(image, 0x2C8));
	TileOffset.X = static_cast<int>(Get32(image, 0x2CC));
	TileOffset.Y = static_cast<int>(Get32(image, 0x2D0));
	TileAttachesTo = static_cast<int>(Get32(image, 0x2D4));
	TileZAdjust = static_cast<int>(Get32(image, 0x2D8));
	unknown_2DC = static_cast<int>(Get32(image, 0x2DC));
	Morphable = image[0x2E0] != 0;
	ShadowCaster = image[0x2E1] != 0;
	AllowToPlace = image[0x2E2] != 0;
	RequiredByRMG = image[0x2E3] != 0;
	CellsAcross = static_cast<int>(Get32(image, 0x2E4));
	CellsDown = static_cast<int>(Get32(image, 0x2E8));
	unknown_2EC = static_cast<int>(Get32(image, 0x2EC));
	VariantCount = static_cast<int>(Get32(image, 0x2F0));
	DemandLoad = image[0x2F4] != 0;
	std::memcpy(FileName, image + 0x2F5, sizeof FileName);
	AllowBurrowing = image[0x305] != 0;
	AllowTiberium = image[0x306] != 0;
	unknown_308 = static_cast<int>(Get32(image, 0x308));
}
