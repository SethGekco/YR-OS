// Library Gamma 2 (Ares 0.2): carryalls (Carryall.SizeLimit=,
// Carryall.Allowed=).

#include "w10a_world.h"
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/technotypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <initializer_list>

using namespace W10a;

namespace {

void TestCarryalls()
{
	AircraftTypeClass & lifter = *new AircraftTypeClass("G2CLIFT"); // kept: types outlive the arrays
	lifter.Carryall = true;
	UnitTypeClass & light = *new UnitTypeClass("G2CLIGHT");
	static_cast<TechnoTypeClass &>(light).Size = 2.0;
	UnitTypeClass & heavy = *new UnitTypeClass("G2CHEAVY");
	static_cast<TechnoTypeClass &>(heavy).Size = 6.0;
	UnitTypeClass & beast = *new UnitTypeClass("G2CBEAST");
	beast.Organic = true;
	static_cast<TechnoTypeClass &>(beast).Size = 1.0;
	UnitTypeClass & tamed = *new UnitTypeClass("G2CTAMED");
	tamed.Organic = true;
	static_cast<TechnoTypeClass &>(tamed).Size = 1.0;
	UnitTypeClass & bolted = *new UnitTypeClass("G2CBOLT");
	static_cast<TechnoTypeClass &>(bolted).Size = 1.0;
	CCINIClass ini;
	ini.WriteString("G2CLIFT", "Carryall.SizeLimit", "4");
	ini.WriteString("G2CTAMED", "Carryall.Allowed", "yes");
	ini.WriteString("G2CBOLT", "Carryall.Allowed", "no");
	FakeAircraft carryall;
	carryall.Type = &lifter;
	FakeUnit unit;
	FakeUnit drone;
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&lifter, &light, &heavy, &beast, &tamed,
				 &bolted}) {
			Library::Read_Techno_Type(type, &ini);
		}
	};
	auto const may = [&](UnitTypeClass * type) {
		unit.Type = type;
		return Library::Gamma2::May_Tote(&carryall, &unit);
	};

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	read();
	Check("gamma1: anything", may(&heavy) && may(&beast) && may(&bolted));

	Library::Select(Library::Id::Gamma2);
	read();
	Check("within the size limit", may(&light));
	Check("past the size limit", !may(&heavy));
	Check("Organic=yes: not without the key", !may(&beast));
	Check("Carryall.Allowed=yes overrules Organic=", may(&tamed));
	Check("Carryall.Allowed=no", !may(&bolted));
	unit.ParasiteEatingMe = &drone;
	Check("a parasite inside: not", !may(&light));
	unit.ParasiteEatingMe = nullptr;
	Check("no carryall asking: gamemd's", Library::Gamma2::May_Tote(nullptr, &unit));

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Check("cleared: no limit", may(&heavy) && may(&bolted));
	Library::Clear();
	unit.Type = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestCarryalls();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
