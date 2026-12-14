// Library Gamma 8 (Ares 0.C): promotion sounds, EVA and flashing per type
// and level, [AudioVisual] VeteranFlashTimer (0: no veteran flash); before
// the series gamemd's (the elite flash only). The hook (TechnoClass::
// Update's promotion) is checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "audio/vocclass.h"
#include "ini/cciniclass.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	static World world;
	world.Reset();
	UnitTypeClass & tank = *new UnitTypeClass("G8PTANK"); // kept
	UnitTypeClass & jeep = *new UnitTypeClass("G8PJEEP"); // kept
	new VocClass("G8PVET");   // kept
	new VocClass("G8PELITE"); // kept
	FakeUnit unit;
	unit.Type = &tank;
	FakeUnit other;
	other.Type = &jeep;
	CCINIClass rules;
	rules.WriteString("AudioVisual", "VeteranFlashTimer", "20");
	rules.WriteString("G8PTANK", "Promote.VeteranSound", "G8PVET");
	rules.WriteString("G8PTANK", "Promote.EliteSound", "G8PELITE");
	rules.WriteString("G8PTANK", "Promote.VeteranFlash", "5");
	rules.WriteString("G8PTANK", "Promote.EliteFlash", "70");
	rules.WriteString("G8PTANK", "EVA.VeteranPromoted", "EVA_G8Veteran");
	rules.WriteString("G8PTANK", "EVA.ElitePromoted", "none");

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Gamma8::Read_Promote_General(&rules);
	Check("gamma7: gamemd's", Library::Gamma8::Promote_Sound(&unit, true, 3) == 3
		&& Library::Gamma8::Promote_Flash(&unit, true, 50) == 50 && Library::Gamma8::Promote_Flash(&unit, false, 50) == 50
		&& std::strcmp(Library::Gamma8::Promote_Eva(&unit, false, "EVA_UnitPromoted"), "EVA_UnitPromoted") == 0);

	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Read_Techno_Type(&tank, &rules);
	Library::Read_Techno_Type(&jeep, &rules);
	Library::Gamma8::Read_Promote_General(&rules);
	CheckIs("gamma8: the type's veteran sound", Library::Gamma8::Promote_Sound(&unit, false, 3), VocClass::FindIndex("G8PVET"));
	CheckIs("gamma8: the type's elite sound", Library::Gamma8::Promote_Sound(&unit, true, 3), VocClass::FindIndex("G8PELITE"));
	CheckIs("gamma8: the type's flashes", Library::Gamma8::Promote_Flash(&unit, false, 50), 5);
	CheckIs("gamma8: the elite's", Library::Gamma8::Promote_Flash(&unit, true, 50), 70);
	Check("gamma8: the type's EVA, none silent",
		std::strcmp(Library::Gamma8::Promote_Eva(&unit, false, "EVA_UnitPromoted"), "EVA_G8Veteran") == 0
		&& Library::Gamma8::Promote_Eva(&unit, true, "EVA_UnitPromoted") == nullptr);
	CheckIs("gamma8: another type's sound gamemd's", Library::Gamma8::Promote_Sound(&other, true, 3), 3);
	CheckIs("gamma8: VeteranFlashTimer", Library::Gamma8::Promote_Flash(&other, false, 50), 20);
	CheckIs("gamma8: EliteFlashTimer", Library::Gamma8::Promote_Flash(&other, true, 50), 50);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	CheckIs("gamma8: no veteran flash by default", Library::Gamma8::Promote_Flash(&other, false, 50), 0);
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
