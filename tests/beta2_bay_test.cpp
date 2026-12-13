// Library Beta 2 (NPatch SE): new factories (Using_a_new_factory_type.htm):
// ChronoBay=, DropPodBay=, ParaDropBay= with ParaDropPlane=, as read and
// as the kind a building lets its products out by.

#include "w10a_world.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "ini/cciniclass.h"
#include "library/beta2.h"
#include "library/library.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

void TestKinds()
{
	AircraftTypeClass & plane = *new AircraftTypeClass; // kept: types outlive the arrays they are lent to
	std::strcpy(plane.ID, "B2PLANE");
	AircraftTypeClass * aircraft[1] = {&plane};
	LentArray<AircraftTypeClass *> lent(AircraftTypeClass::Array, aircraft, 1);

	BuildingTypeClass chrono;
	std::strcpy(chrono.ID, "B2CHRONO");
	BuildingTypeClass pod;
	std::strcpy(pod.ID, "B2POD");
	BuildingTypeClass para;
	std::strcpy(para.ID, "B2PARA");
	BuildingTypeClass noPlane;
	std::strcpy(noPlane.ID, "B2NOPLANE");
	CCINIClass ini;
	ini.WriteString("B2CHRONO", "ChronoBay", "yes");
	ini.WriteString("B2CHRONO", "WholeBib", "true");
	ini.WriteString("B2POD", "DropPodBay", "yes");
	ini.WriteString("B2PARA", "ParaDropBay", "yes");
	ini.WriteString("B2PARA", "ParaDropPlane", "B2PLANE");
	ini.WriteString("B2NOPLANE", "ParaDropBay", "yes");
	ini.WriteString("B2NOPLANE", "ParaDropPlane", "NOSUCH");

	Library::Clear();
	Library::Select(Library::Id::Beta1);
	Library::Read_Techno_Type(&chrono, &ini);
	Check("beta1: not read", Library::Beta2::Bay_Kind(&chrono, nullptr) == 0);

	Library::Clear();
	Library::Select(Library::Id::Beta2);
	for (BuildingTypeClass * type : {&chrono, &pod, &para, &noPlane}) {
		Library::Read_Techno_Type(type, &ini);
	}
	int planeIndex = -2;
	Check("beta2: the chrono bay", Library::Beta2::Bay_Kind(&chrono, nullptr) == 1);
	Check("beta2: the drop pod bay", Library::Beta2::Bay_Kind(&pod, nullptr) == 2);
	Check("beta2: the paradrop bay with its plane", Library::Beta2::Bay_Kind(&para, &planeIndex) == 3
		&& planeIndex == 0);
	Check("beta2: a plane that is no aircraft type: none", Library::Beta2::Bay_Kind(&noPlane, nullptr) == 0);
	CCINIClass off;
	off.WriteString("B2POD", "DropPodBay", "no");
	Library::Read_Techno_Type(&pod, &off);
	Check("a later read turns it off", Library::Beta2::Bay_Kind(&pod, nullptr) == 0);
	Check("nothing to let out: gamemd's way", Library::Beta2::Kick_Out_Bay(nullptr, nullptr) == -1);
	Library::Clear();
	Check("cleared: none", Library::Beta2::Bay_Kind(&chrono, nullptr) == 0);
}

} // namespace

int main()
{
	static World world;
	TestKinds();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
