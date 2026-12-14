// Library Gamma 6 (Ares 0.7): the drop pod's trailer, [General]
// DropPodTrailer= (SMOKEY when not given), looked up once, made with or
// without DropPodWeapon. Cloakable infantry uncloak to fire only in range,
// as vehicles (Type 2). The hooks (DropPodLocomotionClass::Process,
// InfantryClass::UpdateFiring's CLOAKED answer) are checked by the code
// review.

#include "w12n_common.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"

#include <cstdio>

using namespace W12n;

namespace {

struct Hidden : FakeInfantry
{
	bool IsCloseEnough(AbstractClass * target, int weaponIndex) const override
	{
		AskedWeapon = weaponIndex;
		AskedTarget = target;
		return Close;
	}
	bool Close = false;
	mutable int AskedWeapon = -1;
	mutable AbstractClass * AskedTarget = nullptr;
};

} // namespace

int main()
{
	AnimTypeClass & smokey = *new AnimTypeClass("SMOKEY"); // kept
	AnimTypeClass & sparks = *new AnimTypeClass("G6PODSPARKS"); // kept
	CCINIClass plain;
	plain.WriteString("General", "Name", "rules");
	CCINIClass own;
	own.WriteString("General", "DropPodTrailer", "G6PODSPARKS");
	CCINIClass none;
	none.WriteString("General", "DropPodTrailer", "none");

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_General(&own);
	Check("gamma5: no trailer of the library's", Library::Gamma6::Drop_Pod_Trailer_Type() == nullptr);
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&plain);
	Check("gamma6: SMOKEY", Library::Gamma6::Drop_Pod_Trailer_Type() == &smokey);
	Library::Read_General(&own);
	Check("gamma6: the given one", Library::Gamma6::Drop_Pod_Trailer_Type() == &sparks);
	Library::Read_General(&none);
	Check("gamma6: none, no trailer", Library::Gamma6::Drop_Pod_Trailer_Type() == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	Check("cleared: SMOKEY", Library::Gamma6::Drop_Pod_Trailer_Type() == &smokey);

	Hidden soldier;
	FakeUnit foe;
	soldier.Target = &foe;
	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Check("gamma5: uncloaks out of range", Library::Gamma6::Uncloak_To_Fire(&soldier, 1));
	Library::Select(Library::Id::Gamma6);
	Check("gamma6: not out of range", !Library::Gamma6::Uncloak_To_Fire(&soldier, 1)
		&& soldier.AskedWeapon == 1 && soldier.AskedTarget == &foe);
	soldier.Close = true;
	Check("gamma6: in range", Library::Gamma6::Uncloak_To_Fire(&soldier, 0) && soldier.AskedWeapon == 0);
	Library::Clear();
	soldier.Target = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
