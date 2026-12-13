// Library Gamma 2 (Ares 0.2): the warhead's Iron Curtain by 0.2's rules,
// IronCurtain.Cap= and IronCurtain.Modifier=.

#include "w12n_common.h"

#include "house/houseclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

World * world = nullptr;

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	for (double & verse : warhead.Verses) {
		verse = 1.0; // as the constructor with a name gives them
	}
	return warhead;
}

void TestCapped()
{
	world->Reset();
	static UnitTypeClass unitType;
	FakeUnit unit;
	unit.Type = &unitType;
	Unsorted::CurrentFrame = 1000;

	// Cap -1: absolute.
	Library::Gamma1::Curtain_Capped(&unit, 100, -1, nullptr);
	Check("cap -1: the duration", unit.IsIronCurtained() && unit.IronCurtainTimer.GetTimeLeft() == 100);
	Unsorted::CurrentFrame = 1040;
	Library::Gamma1::Curtain_Capped(&unit, 100, -1, nullptr);
	Check("cap -1: set again, not added", unit.IronCurtainTimer.GetTimeLeft() == 100);
	Library::Gamma1::Curtain_Capped(&unit, 30, -1, nullptr);
	Check("cap -1: a shorter one sets it shorter", unit.IronCurtainTimer.GetTimeLeft() == 30);
	Library::Gamma1::Curtain_Capped(&unit, -10, -1, nullptr);
	Check("cap -1: a negative one shortens", unit.IronCurtainTimer.GetTimeLeft() == 20);

	// Cap 0: added without limit.
	Library::Gamma1::Curtain_Capped(&unit, 500, 0, nullptr);
	Check("cap 0: added", unit.IronCurtainTimer.GetTimeLeft() == 520);
	Library::Gamma1::Curtain_Capped(&unit, -1, 0, nullptr);
	Check("cap 0, -1: removed", !unit.IsIronCurtained() && unit.IronCurtainTimer.GetTimeLeft() == 0);

	// Cap above 0: added up to it, never shortened by a positive one.
	Library::Gamma1::Curtain_Capped(&unit, 100, 150, nullptr);
	Check("cap 150: a fresh one", unit.IronCurtainTimer.GetTimeLeft() == 100);
	Library::Gamma1::Curtain_Capped(&unit, 100, 150, nullptr);
	Check("cap 150: added up to the cap", unit.IronCurtainTimer.GetTimeLeft() == 150);
	Library::Gamma1::Curtain_Capped(&unit, 300, 0, nullptr);
	Library::Gamma1::Curtain_Capped(&unit, 10, 150, nullptr);
	Check("cap 150: a longer curtain is not shortened", unit.IronCurtainTimer.GetTimeLeft() == 450);
	Library::Gamma1::Curtain_Capped(&unit, -50, 150, nullptr);
	Check("cap 150, negative: shortened and at most the cap", unit.IronCurtainTimer.GetTimeLeft() == 150);
	Library::Gamma1::Curtain_Capped(&unit, -500, 150, nullptr);
	Check("negative past the end: ended", !unit.IsIronCurtained());
	Library::Gamma1::Curtain_Capped(&unit, -50, -1, nullptr);
	Check("shortening nothing: nothing", !unit.IsIronCurtained());
	Library::Gamma1::Curtain_Capped(nullptr, 100, -1, nullptr);
}

void TestArea()
{
	world->Reset();
	static UnitTypeClass plain;
	std::strcpy(plain.ID, "G2PLAINTANK");
	static UnitTypeClass halved;
	std::strcpy(halved.ID, "G2HALFTANK");
	static UnitTypeClass immune;
	std::strcpy(immune.ID, "G2IMMUNETANK");
	WarheadTypeClass & curtain = Warhead("G2CURTAIN");
	curtain.CellSpread = 2.0f;
	curtain.AffectsAllies = true;
	CCINIClass ini;
	ini.WriteString("G2CURTAIN", "IronCurtain.Duration", "200");
	ini.WriteString("G2HALFTANK", "IronCurtain.Modifier", "50%");
	ini.WriteString("G2IMMUNETANK", "IronCurtain.Modifier", "0%");

	FakeUnit a;
	a.Type = &plain;
	FakeUnit b;
	b.Type = &halved;
	FakeUnit c;
	c.Type = &immune;
	FakeUnit far;
	far.Type = &plain;
	Place(a, Centre(5, 5));
	Place(b, Centre(5, 6));
	Place(c, Centre(6, 5));
	Place(far, Centre(12, 12));
	Unsorted::CurrentFrame = 2000;

	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&curtain, &ini);
	Library::Gamma1::Curtain_After_Damage(&curtain, Centre(5, 5), nullptr);
	Check("gamma1: not after the damage", !a.IsIronCurtained());
	Library::Gamma1::Apply_Iron_Curtain(&curtain, Centre(5, 5), nullptr);
	Check("gamma1: before it", a.IsIronCurtained() && a.IronCurtainTimer.GetTimeLeft() == 200);
	a.IronCurtainTimer.Start(0);
	b.IronCurtainTimer.Start(0);
	c.IronCurtainTimer.Start(0);

	Library::Clear();
	Library::Select(Library::Id::Gamma2);
	Library::Read_Warhead_Type(&curtain, &ini);
	Library::Read_Techno_Type(&plain, &ini);
	Library::Read_Techno_Type(&halved, &ini);
	Library::Read_Techno_Type(&immune, &ini);
	Library::Gamma1::Apply_Iron_Curtain(&curtain, Centre(5, 5), nullptr);
	Check("gamma2: not before the damage", !a.IsIronCurtained());
	Library::Gamma1::Curtain_After_Damage(&curtain, Centre(5, 5), nullptr);
	Check("gamma2: after it", a.IsIronCurtained() && a.IronCurtainTimer.GetTimeLeft() == 200);
	Check("IronCurtain.Modifier=50%", b.IsIronCurtained() && b.IronCurtainTimer.GetTimeLeft() == 100);
	Check("IronCurtain.Modifier=0%: immune", !c.IsIronCurtained());
	Check("out of the spread: none", !far.IsIronCurtained());
	Library::Gamma1::Curtain_After_Damage(&curtain, Centre(5, 5), nullptr);
	Check("cap -1: absolute, not added", a.IronCurtainTimer.GetTimeLeft() == 200);

	a.IronCurtainTimer.Start(0);
	curtain.Verses[plain.Armor] = 0.0;
	Library::Gamma1::Curtain_After_Damage(&curtain, Centre(5, 5), nullptr);
	Check("Verses 0%: none", !a.IsIronCurtained());
	curtain.Verses[plain.Armor] = 1.0;

	HouseClass & mine = *new HouseClass; // kept
	mine.ArrayIndex = 0;
	FakeUnit firer;
	firer.Type = &plain;
	firer.Owner = &mine;
	a.Owner = &mine;
	curtain.AffectsAllies = false;
	Library::Gamma1::Curtain_After_Damage(&curtain, Centre(5, 5), &firer);
	Check("AffectsAllies=no: its own house spared", !a.IsIronCurtained());
	a.Owner = nullptr;
	firer.Owner = nullptr;
	Library::Clear();
	Check("cleared: no modifier", Library::Gamma2::Curtain_Modifier(&immune) == 1.0
		&& Library::Gamma2::Curtain_Cap(&curtain) == -1);
}

} // namespace

int main()
{
	world = new World;
	TestCapped();
	TestArea();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
