// InfantryClass's slots of the AbstractClass interface (wave 16b, lower
// range): the saved game, the sync CRC and an expiring pointer.

#include "infantry/infantryclass.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "swizzle/swizzlemanagerclass.h"
#include "target/targetindex.h"
#include "trigger/triggerimage.h"

// gamemd 0x521960 InfantryClass::Load(IStream *)
long OPENYR_SYSTEM_CALL InfantryClass::Load(IStream * stream)
{
	// IndexClass::Remove_Index inlined on TargetIndex (0xB0E840; the
	// search 0x41C590) under the id the object has before the load.
	TargetIndex.Remove_Index(Fetch_ID()); // the IRTTITypeInfo interface's slot 4
	long const result = FootClass::Load(stream); // 0x4DB3C0
	if (static_cast<int>(result) < 0) {
		return result;
	}
	LocomotionClass * const loaded = Locomotor; // +0x674
	// The loading constructor: FootClass's (0x4D3540), then InfantryClass's
	// vtables (0x7EB058, 0x7EB03C, 0x7EB034, 0x7EB02C), the language's
	// part.
	ConstructNoInit();
	// The holder takes the loaded locomotor back (AddRef) and the copy is
	// released: one reference, as loaded.
	Locomotor = loaded;
	if (loaded != nullptr) {
		loaded->AddRef();
	}
	bool release = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryLoadNullLocomotor: the executable releases the copy
		// through a null locomotor when none was loaded (a read of address
		// 0); this releases only a loaded one.
		release = loaded != nullptr;
	}
	if (release) {
		loaded->Release();
	}
	// IndexClass::Add_Index inlined (the growth 0x41C500).
	TargetIndex.Add_Index(Fetch_ID(), this);
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110
	swizzle.Swizzle(reinterpret_cast<void **>(&Type));             // +0x6C0; 0x6CF240
	// Quirk kept: TechnoClass::Load handed these two over already.
	swizzle.Swizzle(reinterpret_cast<void **>(&Disguise));         // +0x518
	swizzle.Swizzle(reinterpret_cast<void **>(&DisguisedAsHouse)); // +0x51C
	return 0;
}

// gamemd 0x521B00 InfantryClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL InfantryClass::Save(IStream * stream, int clearDirty)
{
	return FootClass::Save(stream, clearDirty); // 0x4DB690
}

// gamemd 0x51AA10 InfantryClass::PointerExpired(AbstractClass *, bool)
void InfantryClass::PointerExpired(AbstractClass * object, bool removed)
{
	FootClass::PointerExpired(object, removed); // 0x4D9960
	if (Type == object) { // +0x6C0
		Type = nullptr;
	}
}

// gamemd 0x521C90 InfantryClass::ComputeCRC(CRCEngine &) const
void InfantryClass::ComputeCRC(CRCEngine & crc) const
{
	FootClass::ComputeCRC(crc); // 0x4DBAD0
	crc(static_cast<int>(SequenceAnim)); // +0x6C4; 0x4A1D50
	// CDTimerClass::GetTimeLeft inlined.
	int left = unknown_Timer_6C8.TimeLeft; // +0x6D0
	if (unknown_Timer_6C8.StartTime != -1) { // +0x6C8
		int const elapsed = Unsorted::CurrentFrame - unknown_Timer_6C8.StartTime; // 0xA8ED84
		left = elapsed < left ? left - elapsed : 0;
	}
	crc(left);
	crc(PanicDurationLeft);  // +0x6D4
	crc(Technician);         // +0x6D9; 0x4A1CA0
	crc(unknown_bool_6DA);   // +0x6DA
	crc(Crawling);           // +0x6DB
	crc(unknown_bool_6DC);   // +0x6DC
	crc(unknown_bool_6DD);   // +0x6DD
}

void InfantryClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	FootClass::Pack_Image(image);
	if (Size() < 0x6F0) {
		return;
	}
	Put32(image, 0x6C0, IdOf(Type));
	Put32(image, 0x6C4, static_cast<unsigned>(static_cast<int>(SequenceAnim)));
	Put32(image, 0x6C8, static_cast<unsigned>(unknown_Timer_6C8.StartTime));
	Put32(image, 0x6CC, static_cast<unsigned>(unknown_Timer_6C8.Clock));
	Put32(image, 0x6D0, static_cast<unsigned>(unknown_Timer_6C8.TimeLeft));
	Put32(image, 0x6D4, static_cast<unsigned>(PanicDurationLeft));
	image[0x6D8] = PermanentBerzerk ? 1 : 0;
	image[0x6D9] = Technician ? 1 : 0;
	image[0x6DA] = unknown_bool_6DA ? 1 : 0;
	image[0x6DB] = Crawling ? 1 : 0;
	image[0x6DC] = unknown_bool_6DC ? 1 : 0;
	image[0x6DD] = unknown_bool_6DD ? 1 : 0;
	Put32(image, 0x6E0, static_cast<unsigned>(unknown_6E0));
	image[0x6E4] = unknown_bool_6E4 ? 1 : 0;
	Put32(image, 0x6E8, static_cast<unsigned>(unknown_int_6E8));
}

void InfantryClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	FootClass::Unpack_Image(image);
	if (Size() < 0x6F0) {
		return;
	}
	Type = FromId<InfantryTypeClass>(Get32(image, 0x6C0));
	SequenceAnim = static_cast<Sequence>(static_cast<int>(Get32(image, 0x6C4)));
	unknown_Timer_6C8.StartTime = static_cast<int>(Get32(image, 0x6C8));
	unknown_Timer_6C8.Clock = static_cast<int>(Get32(image, 0x6CC));
	unknown_Timer_6C8.TimeLeft = static_cast<int>(Get32(image, 0x6D0));
	PanicDurationLeft = static_cast<int>(Get32(image, 0x6D4));
	PermanentBerzerk = image[0x6D8] != 0;
	Technician = image[0x6D9] != 0;
	unknown_bool_6DA = image[0x6DA] != 0;
	Crawling = image[0x6DB] != 0;
	unknown_bool_6DC = image[0x6DC] != 0;
	unknown_bool_6DD = image[0x6DD] != 0;
	unknown_6E0 = static_cast<int>(Get32(image, 0x6E0));
	unknown_bool_6E4 = image[0x6E4] != 0;
	unknown_int_6E8 = static_cast<int>(Get32(image, 0x6E8));
}
