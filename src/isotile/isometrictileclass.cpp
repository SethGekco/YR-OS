#include "isotile/isometrictileclass.h"

#include "core/basicstructures.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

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
