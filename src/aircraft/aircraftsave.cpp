// AircraftClass's slots of the AbstractClass interface (wave 16b, lower
// range): the saved game, the sync CRC and an expiring pointer.

#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "trigger/triggerimage.h"

// gamemd 0x41B430 AircraftClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AircraftClass::Load(IStream * stream)
{
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840; the
	// search 0x41C590) under the id the object has before the load.
	TargetIndex.Remove_Index(Fetch_ID()); // the IRTTITypeInfo interface's slot 4
	long const result = FootClass::Load(stream); // 0x4DB3C0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	LocomotionClass * const loaded = Locomotor; // +0x674
	// The loading constructor: FootClass's (0x4D3540), then AircraftClass's
	// vtables (0x7E22A4, 0x7E2288, 0x7E2280, 0x7E2278 and IFlyControl's
	// 0x7E2250 at +0x6C0), the language's part.
	ConstructNoInit();
	// The holder (emptied by FootClass's loading constructor) takes the
	// loaded locomotor back (AddRef) and the copy is released: one
	// reference, as loaded. The copy is released unchecked: a null loaded
	// locomotor is released through null.
	LocomotionClass * const held = Locomotor;
	if (held != loaded) {
		Locomotor = loaded;
		if (loaded != nullptr) {
			loaded->AddRef(); // slot 1
		}
		if (held != nullptr) {
			held->Release(); // slot 2
		}
	}
	bool release = true;
	if constexpr (Fixes::Enabled) {
		// FIX AircraftLoadNoLocomotor: the executable releases a null loaded
		// locomotor through null (a fault); this releases nothing then.
		release = loaded != nullptr;
	}
	if (release) {
		loaded->Release(); // unchecked
	}
	// IndexClass::Add_Index inlined (the growth 0x41C500).
	TargetIndex.Add_Index(Fetch_ID(), this);
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));             // +0x6C4; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&DockNowHeadingTo)); // +0x6CC
	return 0;
}

// gamemd 0x41B5C0 AircraftClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL AircraftClass::Save(IStream * stream, int clearDirty)
{
	return FootClass::Save(stream, clearDirty); // 0x4DB690
}

// gamemd 0x41B660 AircraftClass::PointerExpired(AbstractClass *, bool)
void AircraftClass::PointerExpired(AbstractClass * object, bool removed)
{
	FootClass::PointerExpired(object, removed); // 0x4D9960
	if (DockNowHeadingTo == object) { // +0x6CC
		DockNowHeadingTo = nullptr;
	}
	if (Type == object) { // +0x6C4
		Type = nullptr;
	}
}

// gamemd 0x41B610 AircraftClass::ComputeCRC(CRCEngine &) const
void AircraftClass::ComputeCRC(CRCEngine & crc) const
{
	FootClass::ComputeCRC(crc); // 0x4DBAD0
	crc(HasPassengers);         // +0x6C9; 0x4A1CA0
	crc(unknown_bool_6D0);      // +0x6D0
	crc(unknown_bool_6D1);      // +0x6D1
	crc(static_cast<int>(NumParadropsLeft)); // +0x6D3, sign-extended; 0x4A1D50
}

void AircraftClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	FootClass::Pack_Image(image);
	if (Size() < 0x6D8) {
		return;
	}
	Put32(image, 0x6C4, IdOf(Type));
	image[0x6C8] = ShouldLoseAmmo ? 1 : 0;
	image[0x6C9] = HasPassengers ? 1 : 0;
	image[0x6CA] = IsKamikaze ? 1 : 0;
	Put32(image, 0x6CC, IdOf(DockNowHeadingTo));
	image[0x6D0] = unknown_bool_6D0 ? 1 : 0;
	image[0x6D1] = unknown_bool_6D1 ? 1 : 0;
	image[0x6D2] = IsLocked ? 1 : 0;
	image[0x6D3] = static_cast<unsigned char>(NumParadropsLeft);
	image[0x6D4] = IsCarryallNotLanding ? 1 : 0;
	image[0x6D5] = IsReturningFromAttackRun ? 1 : 0;
}

void AircraftClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	FootClass::Unpack_Image(image);
	if (Size() < 0x6D8) {
		return;
	}
	Type = FromId<AircraftTypeClass>(Get32(image, 0x6C4));
	ShouldLoseAmmo = image[0x6C8] != 0;
	HasPassengers = image[0x6C9] != 0;
	IsKamikaze = image[0x6CA] != 0;
	DockNowHeadingTo = FromId<BuildingClass>(Get32(image, 0x6CC));
	unknown_bool_6D0 = image[0x6D0] != 0;
	unknown_bool_6D1 = image[0x6D1] != 0;
	IsLocked = image[0x6D2] != 0;
	NumParadropsLeft = static_cast<signed char>(image[0x6D3]);
	IsCarryallNotLanding = image[0x6D4] != 0;
	IsReturningFromAttackRun = image[0x6D5] != 0;
}
