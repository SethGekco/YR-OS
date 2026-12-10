// SuperClass::Load (wave 14b, upper range): a saved weapon read back.
// Expected values by hand from the disassembly of 0x6CDEF0: the image
// (Internal_Load) first, a failure answered as it is with nothing more
// done; a weapon saved with an animation joins the animation notification
// list again; the type, owner and animation are swizzled; the blink timer
// (+0x48) is cleared; the answer is 0. The image round trip goes through
// SuperClass::Save (0x6CDFD0) and the image packers (not game functions).
// VERIFIES 0x6CDEF0
#include "abstract/abstractclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "super/superclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A stream over a byte vector.
struct ByteStream : IStream
{
	long OPENYR_SYSTEM_CALL Read(void * buffer, unsigned long count, unsigned long * read) override
	{
		std::size_t const left = Bytes.size() - Position;
		std::size_t const take = count < left ? count : left;
		if (take != 0) {
			std::memcpy(buffer, Bytes.data() + Position, take);
		}
		Position += take;
		if (read != nullptr) {
			*read = static_cast<unsigned long>(take);
		}
		return 0;
	}
	long OPENYR_SYSTEM_CALL Write(void const * buffer, unsigned long count, unsigned long * written) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buffer);
		Bytes.insert(Bytes.end(), bytes, bytes + count);
		if (written != nullptr) {
			*written = count;
		}
		return 0;
	}
	unsigned Word(std::size_t offset) const
	{
		return static_cast<unsigned>(Bytes[offset]) | static_cast<unsigned>(Bytes[offset + 1]) << 8
			| static_cast<unsigned>(Bytes[offset + 2]) << 16 | static_cast<unsigned>(Bytes[offset + 3]) << 24;
	}
	std::vector<unsigned char> Bytes;
	std::size_t Position = 0;
};

// A stream whose reads fail.
struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override { return static_cast<long>(static_cast<int>(0x80004005u)); }
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

bool Listed(SuperClass * weapon)
{
	DynamicVectorClass<AbstractClass *> const & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == weapon) {
			return true;
		}
	}
	return false;
}

void Unlist(SuperClass * weapon)
{
	DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidAnim.Array;
	int const index = list.FindItemIndex(weapon);
	if (index >= 0) {
		list.RemoveItem(index);
	}
}

} // namespace

int main()
{
	SuperClass weapon{};
	weapon.CustomChargeTime = 300;
	weapon.Type = Fake<SuperWeaponTypeClass>(0x1100);
	weapon.Owner = Fake<HouseClass>(0x2200);
	weapon.RechargeTimer.StartTime = 40;
	weapon.RechargeTimer.TimeLeft = 900;
	weapon.BlinkState = true;
	weapon.BlinkTimer = 0x123456789LL;
	weapon.SpecialSoundDuration = 15;
	weapon.SpecialSoundLocation = CoordStruct{100, 200, 300};
	weapon.CanHold = true;
	weapon.ChronoMapCoords = CellStruct{12, -3};
	weapon.Animation = Fake<AnimClass>(0x3300);
	weapon.IsPresent = true;
	weapon.IsReady = true;
	weapon.ReadyFrame = 777;
	weapon.CameoChargeState = 20;
	weapon.ChargeDrainState = 2;

	ByteStream stream;
	Check("save: 0, the address and the 0x80-byte image", weapon.Save(&stream, 1) == 0
		&& stream.Bytes.size() == 4 + 0x80);
	Check("save: type, owner and animation as ids", stream.Word(4 + 0x28) == 0x1100 && stream.Word(4 + 0x2C) == 0x2200
		&& stream.Word(4 + 0x68) == 0x3300);
	Check("save: the blink timer", stream.Word(4 + 0x48) == 0x23456789u && stream.Word(4 + 0x4C) == 1);

	SuperClass back{};
	back.BlinkTimer = 55;
	Check("load: 0", back.Load(&stream) == 0);
	Check("load: the fields back", back.CustomChargeTime == 300 && back.RechargeTimer.StartTime == 40
		&& back.RechargeTimer.TimeLeft == 900 && back.BlinkState && back.SpecialSoundDuration == 15
		&& back.SpecialSoundLocation.X == 100 && back.SpecialSoundLocation.Y == 200
		&& back.SpecialSoundLocation.Z == 300 && back.CanHold && back.ChronoMapCoords.X == 12
		&& back.ChronoMapCoords.Y == -3 && back.IsPresent && back.IsReady && !back.IsOneTime && !back.IsSuspended
		&& back.ReadyFrame == 777 && back.CameoChargeState == 20 && back.ChargeDrainState == 2);
	Check("load: the blink timer cleared", back.BlinkTimer == 0);
	Check("load: listed for the animation's death", Listed(&back));

	// The pointers are swizzled: the objects announce their new places.
	SuperWeaponTypeClass * const type = Fake<SuperWeaponTypeClass>(0x7100);
	HouseClass * const house = Fake<HouseClass>(0x7200);
	AnimClass * const anim = Fake<AnimClass>(0x7300);
	SwizzleManagerClass::Instance.Here_I_Am(0x1100, type);
	SwizzleManagerClass::Instance.Here_I_Am(0x2200, house);
	SwizzleManagerClass::Instance.Here_I_Am(0x3300, anim);
	SwizzleManagerClass::Instance.Reset();
	Check("load: the pointers resolved", back.Type == type && back.Owner == house && back.Animation == anim);
	Unlist(&back);
	back.Type = nullptr;
	back.Owner = nullptr;
	back.Animation = nullptr;

	// Saved without an animation: not listed.
	weapon.Animation = nullptr;
	ByteStream plain;
	weapon.Save(&plain, 0);
	SuperClass bare{};
	Check("load without an animation: 0, not listed", bare.Load(&plain) == 0 && bare.Animation == nullptr
		&& !Listed(&bare));
	// Its type and owner announced again (an id nobody announces would
	// fault in the executable's ResolvePointers).
	SwizzleManagerClass::Instance.Here_I_Am(0x1100, type);
	SwizzleManagerClass::Instance.Here_I_Am(0x2200, house);
	SwizzleManagerClass::Instance.Reset();
	bare.Type = nullptr;
	bare.Owner = nullptr;

	// A failed read is the answer, and nothing more is done.
	SuperClass empty{};
	empty.BlinkTimer = 9;
	FailingStream nothing;
	nothing.Bytes = stream.Bytes;
	long const failed = empty.Load(&nothing);
	Check("failed read: its answer, nothing more", failed == static_cast<long>(static_cast<int>(0x80004005u))
		&& empty.BlinkTimer == 9 && !Listed(&empty));

	weapon.Type = nullptr;
	weapon.Owner = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
