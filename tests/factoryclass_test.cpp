// VERIFIES 0x4C9C60 (FactoryClass::HasProgressChanged), VERIFIES 0x4C9E60
// (Suspend), VERIFIES 0x4CA120 (GetProgress), VERIFIES 0x4CA130 (IsDone),
// VERIFIES 0x4CA1A0 (CompletedProduction), VERIFIES 0x4CA620
// (RemoveOneFromQueue), VERIFIES 0x4CA6B0 (IsQueued), VERIFIES 0x4CA670
// (CountTotal) and VERIFIES 0x4CA180 (GetCostPerStep). Expected states
// worked out by hand from the pseudocode's branches.
#include "factory/factoryclass.h"
#include "w12a_typerules.h"
#include "fakes.h"

#include "game/globals.h"
#include "techno/technoclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "types/technotypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// TechnoClass is abstract; the test needs an object that names its type.
class Techno : public FakeTechno
{
public:
	explicit Techno(TechnoTypeClass * type) : Type(type) {}
	TechnoTypeClass * GetTechnoType() const override { return Type; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
	TechnoTypeClass * Type;
};

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	Unsorted::CurrentFrame = 500;
	BuildingTypeClass productType{};  // TechnoTypeClass is abstract
	Techno product(&productType);
	FactoryClass factory;
	Check("fresh: nothing changed", !factory.HasProgressChanged());
	Check("fresh: not done", !factory.IsDone() && factory.GetProgress() == 0);

	factory.Object = &product;
	factory.Production.Value = 53;
	Check("one step short: not done", !factory.IsDone() && !factory.CompletedProduction());
	factory.Production.Value = 54;
	factory.Production.Rate = 7;
	Check("full count with an object: done", factory.IsDone() && factory.GetProgress() == 54);
	Check("completed", factory.CompletedProduction());
	Check("completed lets the object go", factory.Object == nullptr);
	Check("completed halts and flags", factory.IsSuspended && factory.IsDifferent && factory.Production.Value == 0);
	Check("completed stops the stage", factory.Production.Rate == 0 && factory.Production.Timer.StartTime == 500 && factory.Production.Timer.TimeLeft == 0);
	Check("progress changed once", factory.HasProgressChanged() && !factory.HasProgressChanged() && !factory.IsDifferent);
	Check("after completion: not done", !factory.IsDone() && !factory.CompletedProduction());

	// Special items: done tests -1, completion tests 0.
	factory.Production.Value = 54;
	factory.SpecialItem = 0;
	Check("quirk: special item 0 is done", factory.IsDone());
	Check("quirk: but does not complete", !factory.CompletedProduction() && factory.SpecialItem == 0);
	factory.SpecialItem = 5;
	Check("special item 5 completes", factory.CompletedProduction() && factory.SpecialItem == -1 && factory.Production.Value == 0);

	// Suspend
	factory.IsSuspended = false;
	factory.Production.Rate = 3;
	Unsorted::CurrentFrame = 600;
	Check("suspend", factory.Suspend(true) && factory.IsSuspended && factory.IsManual);
	Check("suspend stops the stage", factory.Production.Rate == 0 && factory.Production.Timer.StartTime == 600);
	Check("suspend twice", !factory.Suspend(false) && factory.IsManual);

	// The queue
	BuildingTypeClass a{};
	BuildingTypeClass b{};
	BuildingTypeClass c{};
	factory.QueuedObjects.AddItem(&a);
	factory.QueuedObjects.AddItem(&b);
	factory.QueuedObjects.AddItem(&a);
	Check("queued", factory.IsQueued(&a) && factory.IsQueued(&b) && !factory.IsQueued(&c));
	Check("count total: queue only", factory.CountTotal(&a) == 2 && factory.CountTotal(&b) == 1 && factory.CountTotal(&c) == 0);
	Techno inProduction(&a);
	factory.Object = &inProduction;
	Check("count total: in production counts one", factory.CountTotal(&a) == 3 && factory.CountTotal(&b) == 1);
	factory.Object = nullptr;
	Check("remove one of two", factory.RemoveOneFromQueue(&a) && factory.QueuedObjects.Count == 2);
	Check("the first one went", factory.QueuedObjects.Items[0] == &b && factory.QueuedObjects.Items[1] == &a);
	Check("remove a missing one", !factory.RemoveOneFromQueue(&c) && factory.QueuedObjects.Count == 2);
	Check("remove the last of a kind", factory.RemoveOneFromQueue(&a) && !factory.IsQueued(&a) && factory.IsQueued(&b));

	// GetCostPerStep
	{
		FactoryClass costs;
		costs.Balance = 540;
		costs.Production.Value = 0;
		Check("no object: 0", costs.GetCostPerStep() == 0);
		costs.Object = &product;
		Check("54 steps left", costs.GetCostPerStep() == 10);
		costs.Production.Value = 50;
		Check("4 steps left", costs.GetCostPerStep() == 135);
		costs.Balance = 539;
		Check("integer division", costs.GetCostPerStep() == 134);
		costs.Production.Value = 54;
		Check("no step left: the whole balance", costs.GetCostPerStep() == 539);
		costs.Balance = -100;
		costs.Production.Value = 51;
		Check("negative balance truncates toward zero", costs.GetCostPerStep() == -33);
		costs.Object = nullptr;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
