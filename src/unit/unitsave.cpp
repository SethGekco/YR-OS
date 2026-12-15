// UnitClass's slots of the AbstractClass interface (wave 16b, upper
// range): the saved game, the sync CRC and an expiring pointer.

#include "unit/unitclass.h"

#include "runtime/fixes.h"
#include "ebolt/ebolt.h"
#include "library/delta4.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "trigger/triggerimage.h"
#include "unittype/unittypeclass.h"

// gamemd 0x744470 UnitClass::Load(IStream *)
long OPENYR_SYSTEM_CALL UnitClass::Load(IStream * stream)
{
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840; the
	// search 0x41C590) under the id the object has before the load.
	TargetIndex.Remove_Index(Fetch_ID()); // the IRTTITypeInfo interface's slot 4
	long const result = FootClass::Load(stream); // 0x4DB3C0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	ILocomotion * const loaded = Locomotor; // +0x674
	// The loading constructor: FootClass's (0x4D3540, which clears the
	// locomotor holder), then UnitClass's vtables (0x7F5C70, 0x7F5C54,
	// 0x7F5C4C, 0x7F5C44), the language's part.
	FootClass::ConstructNoInit();
	// The holder takes the loaded locomotor back (AddRef; what it held,
	// nothing after the constructor, would be released) and the copy is
	// released, unchecked: one reference, as loaded.
	Locomotor = loaded;
	if (loaded != nullptr) {
		loaded->AddRef();
	}
	if constexpr (Fixes::Enabled) {
		// FIX UnitLoadNullLocomotor: the executable releases the loaded
		// locomotor unchecked (a call through null when none was saved);
		// this skips it.
		if (loaded == nullptr) {
			goto released;
		}
	}
	loaded->Release();
released:
	// IndexClass::Add_Index inlined (the growth 0x41C500).
	TargetIndex.Add_Index(Fetch_ID(), this);
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));        // +0x6C4; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&FollowerCar)); // +0x6C8
	// The saved bolt is the saving game's; Save let go of it anyway.
	ElectricBolt = nullptr; // +0x6DC
	return 0;
}

// gamemd 0x744600 UnitClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL UnitClass::Save(IStream * stream, int clearDirty)
{
	if (ElectricBolt != nullptr) { // +0x6DC
		// EBolt's destructor body (0x4C2C10) is run on the bolt, which is
		// not freed: it lets go of its owner (this unit's ElectricBolt and
		// its own Owner nulled), the same body as EBolt::ClearOwner.
		ElectricBolt->ClearOwner();
		ElectricBolt = nullptr;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): its other bolts too.
		Library::Delta4::Drop_Bolts(this);
	}
	return FootClass::Save(stream, clearDirty); // 0x4DB690
}

// gamemd 0x7446E0 UnitClass::PointerExpired(AbstractClass *, bool)
void UnitClass::PointerExpired(AbstractClass * object, bool removed)
{
	FootClass::PointerExpired(object, removed); // 0x4D9960
	if (FollowerCar == object) { // +0x6C8
		FollowerCar = nullptr;
	}
	if (Type == object) { // +0x6C4
		Type = nullptr;
	}
}

// gamemd 0x744640 UnitClass::ComputeCRC(CRCEngine &) const
void UnitClass::ComputeCRC(CRCEngine & crc) const
{
	FootClass::ComputeCRC(crc); // 0x4DBAD0
	// The type is read unchecked: its kind (slot 11) and its id (the
	// IRTTITypeInfo interface's slot 4).
	crc(static_cast<int>(Type->WhatAmI())); // +0x6C4; 0x4A1D50
	crc(Type->Fetch_ID());
	if (FollowerCar != nullptr) { // +0x6C8
		crc(FollowerCar->Fetch_ID());
	}
	crc(FlagHouseIndex);          // +0x6CC
	crc(IsFollowerCar);           // +0x6D0; 0x4A1CA0
	crc(Unloading);               // +0x6D1
	crc(IsHarvesting);            // +0x6D2
	crc(ShouldScatterInNextIdle); // +0x687
}

void UnitClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	FootClass::Pack_Image(image);
	if (Size() < 0x8E8) {
		return;
	}
	Put32(image, 0x6C0, static_cast<unsigned>(CurrentFiringFrame));
	Put32(image, 0x6C4, IdOf(Type));
	Put32(image, 0x6C8, IdOf(FollowerCar));
	Put32(image, 0x6CC, static_cast<unsigned>(FlagHouseIndex));
	image[0x6D0] = IsFollowerCar ? 1 : 0;
	image[0x6D1] = Unloading ? 1 : 0;
	image[0x6D2] = IsHarvesting ? 1 : 0;
	image[0x6D3] = TerrainPalette ? 1 : 0;
	Put32(image, 0x6D4, static_cast<unsigned>(unknown_int_6D4));
	Put32(image, 0x6D8, static_cast<unsigned>(DeathFrameCounter));
	Put32(image, 0x6DC, IdOf(ElectricBolt));
	image[0x6E0] = Deployed ? 1 : 0;
	image[0x6E1] = Deploying ? 1 : 0;
	image[0x6E2] = Undeploying ? 1 : 0;
	Put32(image, 0x6E4, static_cast<unsigned>(NonPassengerCount));
	for (int i = 0; i < 0x100; ++i) {
		Put16(image, 0x6E8 + 2 * i, static_cast<unsigned>(ToolTipText[i]));
	}
}

void UnitClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	FootClass::Unpack_Image(image);
	if (Size() < 0x8E8) {
		return;
	}
	CurrentFiringFrame = static_cast<int>(Get32(image, 0x6C0));
	Type = FromId<UnitTypeClass>(Get32(image, 0x6C4));     // an id until swizzled
	FollowerCar = FromId<UnitClass>(Get32(image, 0x6C8)); // likewise
	FlagHouseIndex = static_cast<int>(Get32(image, 0x6CC));
	IsFollowerCar = image[0x6D0] != 0;
	Unloading = image[0x6D1] != 0;
	IsHarvesting = image[0x6D2] != 0;
	TerrainPalette = image[0x6D3] != 0;
	unknown_int_6D4 = static_cast<int>(Get32(image, 0x6D4));
	DeathFrameCounter = static_cast<int>(Get32(image, 0x6D8));
	// The bolt (+0x6DC) is not taken back: Load nulls it.
	Deployed = image[0x6E0] != 0;
	Deploying = image[0x6E1] != 0;
	Undeploying = image[0x6E2] != 0;
	NonPassengerCount = static_cast<int>(Get32(image, 0x6E4));
	for (int i = 0; i < 0x100; ++i) {
		ToolTipText[i] = static_cast<WideChar>(Get16(image, 0x6E8 + 2 * i));
	}
}
