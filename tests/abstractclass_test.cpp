// VERIFIES 0x410170 (AbstractClass::AbstractClass()), VERIFIES 0x4101F0
// (AbstractClass::AbstractClass(NoInit)) and VERIFIES 0x40DCB0
// (AbstractClass::GetRTTIName). The constructor's values are the
// pseudocode's stores; the names are the executable's table at 0x816EE0,
// including its Temporal/RadSite order and the "Unknown" fallback.
#include "abstract/abstractclass.h"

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

class Thing : public AbstractClass
{
public:
	Thing() = default;
	explicit Thing(AbstractClass::NoInit tag) : AbstractClass(tag) {}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
};

bool Same(char const * got, char const * want)
{
	return std::strcmp(got, want) == 0;
}

} // namespace

int main()
{
	Thing thing;
	Check("UniqueID starts at -1", thing.UniqueID == -1);
	Check("flags cleared", thing.AbstractFlags == 0);
	Check("Unknown18 cleared", thing.Unknown18 == 0);
	Check("RefCount cleared", thing.RefCount == 0);
	Check("not dirty", !thing.Dirty);
	Check("Fetch_ID reads UniqueID", thing.Fetch_ID() == -1);

	// The no-init constructor only exists to set the vtable; it must be
	// usable and leave a working object.
	Thing loaded(AbstractClass::NoInit{});
	Check("no-init object answers WhatAmI", loaded.WhatAmI() == AbstractType::Abstract);

	Check("name of None", Same(AbstractClass::GetRTTIName(AbstractType::None), "<none>"));
	Check("name of Unit", Same(AbstractClass::GetRTTIName(AbstractType::Unit), "Unit"));
	Check("name of Cell", Same(AbstractClass::GetRTTIName(AbstractType::Cell), "Cell"));
	Check("name of Building", Same(AbstractClass::GetRTTIName(AbstractType::Building), "Building"));
	Check("name of Abstract", Same(AbstractClass::GetRTTIName(AbstractType::Abstract), "Abstract"));
	Check("name of 69 is RadSite", Same(AbstractClass::GetRTTIName(static_cast<AbstractType>(69)), "RadSite"));
	Check("name of 70 is Temporal", Same(AbstractClass::GetRTTIName(static_cast<AbstractType>(70)), "Temporal"));
	Check("name of 73 is DiskLaser", Same(AbstractClass::GetRTTIName(static_cast<AbstractType>(73)), "DiskLaser"));
	Check("74 is Unknown", Same(AbstractClass::GetRTTIName(static_cast<AbstractType>(74)), "Unknown"));
	Check("-1 is Unknown", Same(AbstractClass::GetRTTIName(static_cast<AbstractType>(-1)), "Unknown"));

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
