// VERIFIES 0x436950
// BuildingLightClass::Load (wave 14b, lower range): ObjectClass's Load
// (converted), whose answer is handed on, then the owner and the followed
// object swizzled. Expected values by hand from the disassembly; the
// light's motion travels in the saved image (Save, 0x4369C0, converted).
#include "w12n_common.h"

#include "buildinglight/buildinglightclass.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

template<class T>
T * Fake(unsigned id)
{
	return reinterpret_cast<T *>(static_cast<std::uintptr_t>(id));
}

void TestLoad()
{
	BuildingLightClass light;
	light.Speed = 2.5;
	light.Origin = CoordStruct{100, 200, 300};
	light.Destination = CoordStruct{-4, 5, -6};
	light.Acceleration = 0.125;
	light.Direction = true;
	light.BehaviourMode = SpotlightBehaviour::Circle;
	light.FollowingObject = Fake<ObjectClass>(0x5100);
	light.OwnerObject = Fake<TechnoClass>(0x5200);
	ByteStream stream;
	long const saved = light.BuildingLightClass::Save(&stream, 1);
	Check("save: 0, the address and the 0xE8-byte image", saved == 0 && stream.Bytes.size() == 4 + 0xE8);
	if (stream.Bytes.size() == 4 + 0xE8) {
		double speed = 0.0;
		std::memcpy(&speed, &stream.Bytes[4 + 0xB0], sizeof speed);
		Check("save: the motion at its offsets", speed == 2.5 && stream.Word(4 + 0xB8) == 100
			&& stream.Word(4 + 0xCC) == static_cast<unsigned>(-6) && stream.Bytes[4 + 0xD8] == 1
			&& stream.Word(4 + 0xDC) == 2 && stream.Word(4 + 0xE0) == 0x5100 && stream.Word(4 + 0xE4) == 0x5200);
	}

	BuildingLightClass back;
	long const loaded = back.BuildingLightClass::Load(&stream);
	Check("load: 0", loaded == 0);
	Check("load: the motion back", back.Speed == 2.5 && back.Origin.X == 100 && back.Origin.Y == 200
		&& back.Origin.Z == 300 && back.Destination.X == -4 && back.Destination.Y == 5 && back.Destination.Z == -6
		&& back.Acceleration == 0.125 && back.Direction && back.BehaviourMode == SpotlightBehaviour::Circle);
	FakeObject followed(AbstractType::Infantry);
	FakeTechno owner(AbstractType::Building);
	SwizzleManagerClass::Instance.Here_I_Am(0x5100, static_cast<ObjectClass *>(&followed));
	SwizzleManagerClass::Instance.Here_I_Am(0x5200, static_cast<TechnoClass *>(&owner));
	SwizzleManagerClass::Instance.Reset();
	Check("load: the owner and the followed object resolved", back.FollowingObject == &followed
		&& back.OwnerObject == &owner);

	// A failed read: its answer, nothing swizzled or changed.
	BuildingLightClass failing;
	failing.Speed = 9.0;
	FailingStream nothing;
	long const failed = failing.BuildingLightClass::Load(&nothing);
	Check("load: a failed read, its answer", static_cast<unsigned>(failed) == 0x80004005u && failing.Speed == 9.0
		&& failing.OwnerObject == nullptr);
	ClearSwizzles();
	SwizzleManagerClass::Instance.Reset();
	light.FollowingObject = nullptr;
	light.OwnerObject = nullptr;
	back.FollowingObject = nullptr;
	back.OwnerObject = nullptr;
}

} // namespace

int main()
{
	static World theWorld;
	TestLoad();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
