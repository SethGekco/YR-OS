// Library Gamma 7 (Ares 0.A, 0.B): NoManualFire, NoManualUnload,
// NoManualEnter, NoSelfGuardArea and MassSelectable. The action filter
// (Manual_Object_Action, Manual_Cell_Action) over a doer whose own answer
// the test sets; No_Self_Guard_Area; Mass_Selectable's default and keys.
// The hooks (DisplayClass::DecideAction and OrderSelection,
// InfantryClass::MouseOverObject on itself, TacticalClass's band
// selection) are checked by the code review.

#include "w10a_world.h"
#include "fakes.h"

#include "buildingtype/buildingtypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma7.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W10a;

namespace {

// A unit whose mouse answers are the test's.
struct Doer : FakeUnit
{
	int MouseOverObject(ObjectClass const *, bool) const override { return Answer; }
	int MouseOverCell(CellStruct const *, bool, bool) const override { return Answer; }
	int Answer = 0;
};

} // namespace

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & tank = *new UnitTypeClass("G7MNTANK");     // kept
	UnitTypeClass & prison = *new UnitTypeClass("G7MNPRISON"); // kept
	UnitTypeClass & apc = *new UnitTypeClass("G7MNAPC");       // kept
	InfantryTypeClass & medic = *new InfantryTypeClass("G7MNMEDIC"); // kept
	BuildingTypeClass & tick = *new BuildingTypeClass("G7MNTICK");   // kept
	BuildingTypeClass & big = *new BuildingTypeClass("G7MNBIG");     // kept
	prison.Passengers = 3;
	apc.Passengers = 5;
	CCINIClass rules;
	rules.WriteString("G7MNTANK", "NoManualFire", "yes");
	rules.WriteString("G7MNPRISON", "NoManualUnload", "yes");
	rules.WriteString("G7MNAPC", "NoManualEnter", "yes");
	rules.WriteString("G7MNMEDIC", "NoSelfGuardArea", "yes");
	rules.WriteString("G7MNTICK", "MassSelectable", "no");
	rules.WriteString("G7MNBIG", "MassSelectable", "yes");
	auto const read = [&]() {
		for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &prison, &apc, &medic, &tick, &big}) {
			Library::Read_Techno_Type(type, &rules);
		}
	};
	Doer doer;
	doer.Type = &tank;
	Doer carrier;
	carrier.Type = &apc;
	FakeInfantry soldier;
	soldier.Type = &medic;
	CellStruct const cell{5, 5};

	Library::Clear();
	Library::Select(Library::Id::Gamma6);
	read();
	doer.Answer = 5;
	Check("gamma6: NoManualFire= not read", Library::Gamma7::Manual_Object_Action(&doer, &carrier) == 5);
	Check("gamma6: the default mass selection", Library::Gamma7::Mass_Selectable(&tick, true));

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	read();
	doer.Answer = 5;
	CheckIs("gamma7: NoManualFire: no attack on an object", Library::Gamma7::Manual_Object_Action(&doer, &carrier), 0);
	CheckIs("gamma7: none on the ground", Library::Gamma7::Manual_Cell_Action(&doer, &cell, false), 0);
	doer.Answer = 52;
	CheckIs("gamma7: no area attack", Library::Gamma7::Manual_Cell_Action(&doer, &cell, false), 0);
	doer.Answer = 1;
	CheckIs("gamma7: moving stays", Library::Gamma7::Manual_Cell_Action(&doer, &cell, false), 1);
	doer.Answer = 3;
	CheckIs("gamma7: NoManualEnter: select over the transport", Library::Gamma7::Manual_Object_Action(&doer, &carrier), 7);
	doer.Answer = 31;
	CheckIs("gamma7: no no-enter either", Library::Gamma7::Manual_Object_Action(&doer, &carrier), 7);

	doer.Type = &prison;
	doer.Answer = 4;
	CheckIs("gamma7: NoManualUnload: select over itself", Library::Gamma7::Manual_Object_Action(&doer, &doer), 7);
	doer.Answer = 30;
	CheckIs("gamma7: no no-deploy either", Library::Gamma7::Manual_Object_Action(&doer, &doer), 7);
	doer.Answer = 5;
	CheckIs("gamma7: it may attack", Library::Gamma7::Manual_Object_Action(&doer, &carrier), 5);
	prison.DeploysInto = &tick;
	doer.Answer = 4;
	CheckIs("gamma7: a vehicle that deploys into a building still deploys", Library::Gamma7::Manual_Object_Action(&doer, &doer), 4);
	prison.DeploysInto = nullptr;
	doer.Type = &apc;
	CheckIs("gamma7: another transport unloads", Library::Gamma7::Manual_Object_Action(&doer, &doer), 4);

	Check("gamma7: NoSelfGuardArea", Library::Gamma7::No_Self_Guard_Area(&soldier));
	Check("gamma7: not for a vehicle", !Library::Gamma7::No_Self_Guard_Area(&doer));
	Check("gamma7: MassSelectable=no", !Library::Gamma7::Mass_Selectable(&tick, true));
	Check("gamma7: MassSelectable=yes", Library::Gamma7::Mass_Selectable(&big, false));
	BuildingTypeClass & plain = *new BuildingTypeClass("G7MNPLAIN"); // kept
	Check("gamma7: unset: the default", Library::Gamma7::Mass_Selectable(&plain, true) && !Library::Gamma7::Mass_Selectable(&plain, false));

	Library::Clear();
	doer.Type = &tank;
	doer.Answer = 5;
	CheckIs("cleared: attack again", Library::Gamma7::Manual_Object_Action(&doer, &carrier), 5);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
