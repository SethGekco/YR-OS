#include "isotile/isometrictileclass.h"

#include "core/basicstructures.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "game/initialvalues.h"
#include "trigger/triggerimage.h"

DynamicVectorClass<IsometricTileClass *> IsometricTileClass::Array; // 0x87F750

// gamemd 0x543780 IsometricTileClass::IsometricTileClass(int, CellStruct const&)
IsometricTileClass::IsometricTileClass(int typeIndex, CellStruct const & mapCoords)
{
	// ObjectClass::ObjectClass (0x5F3900), then the type and the four
	// vtables (0x7EC258, 0x7EC23C, 0x7EC234, 0x7EC22C).
	Type = IsometricTileTypeClass::Array.Items[typeIndex]; // 0xA8ED2C, +0xAC
	if (mapCoords.X != InitialValues::g_aa06d0 || mapCoords.Y != InitialValues::g_aa06d2) { // 0xAA06D0: the zero cell
		CoordStruct const coords{mapCoords.X * 256 + 128, mapCoords.Y * 256 + 128, 0};
		InLimbo = false; // +0x81
		SetLocation(coords); // through the class's own vtable slot 109 (0x7EC40C): 0x5F6940
		Mark(MarkType::Down); // slot 73 (+0x124), the answer dropped
	}
	// DynamicVectorClass::AddItem, inlined in the executable: a tile the
	// full vector cannot take is not listed.
	Array.AddItem(this); // 0x87F750
}

// gamemd 0x543AB0 IsometricTileClass::GetClassID(ClassID *) const
long IsometricTileClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x0E272DC0, 0x11D19C0F, 0xA00009B7, 0xD1AFDD24.
	*id = ClassID{0x0E272DC0, 0x9C0F, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
	return 0;
}

// gamemd 0x543990 IsometricTileClass::Load(IStream *)
long IsometricTileClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) >= 0) {
		// The loading constructor in place (0x5F3B50 and the four vtables
		// 0x7EC258, 0x7EC23C, 0x7EC234, 0x7EC22C): nothing to do here.
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type)); // 0xB0C110, +0xAC
	}
	return result;
}

// gamemd 0x5439F0 IsometricTileClass::Save(IStream *, BOOL)
long IsometricTileClass::Save(IStream * stream, int clearDirty)
{
	long result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) >= 0) {
		result = 0;
	}
	return result;
}

void IsometricTileClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	Put32(image, 0xAC, IdOf(Type));
}

void IsometricTileClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	Type = FromId<IsometricTileTypeClass>(Get32(image, 0xAC));
}
