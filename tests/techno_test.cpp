// VERIFIES 0x65AD30
// VERIFIES 0x65AE30
// VERIFIES 0x70C610
// VERIFIES 0x705D20
// VERIFIES 0x705D10
// VERIFIES 0x74FF90
// VERIFIES 0x750010
// VERIFIES 0x750090
// VERIFIES 0x7500B0
// VERIFIES 0x65AD30 (RadioClass::GetNthLink), 0x65AE30
// (RadioClass::HasAnyLink), 0x70C610 (TechnoClass::SetArchiveTarget),
// 0x705D20 / 0x705D10 (TechnoClass planning token accessors), 0x74FF90
// (VeterancyStruct::IsVeteran), 0x750010 (IsElite), 0x750090 (SetVeteran),
// 0x7500B0 (SetElite). Expected values read off the pseudocode.
#include "techno/radioclass.h"
#include "fakes.h"
#include "techno/technoclass.h"
#include "techno/veterancystruct.h"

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

// TechnoClass is abstract (its type and weapon lookups are virtual); the
// methods tested here touch neither.
class PlainTechno : public FakeTechno
{
public:
	TechnoTypeClass * GetTechnoType() const override { return nullptr; }
	WeaponStruct * GetWeapon(int) override { return nullptr; }
};

} // namespace

int main()
{
	// RadioClass
	{
		PlainTechno dummy1;
		PlainTechno dummy2;
		TechnoClass * links[3] = {nullptr, nullptr, nullptr};
		FakeRadio radio{};
		radio.RadioLinks.Items = links;
		radio.RadioLinks.Capacity = 3;
		Check("no links", !radio.HasAnyLink());
		links[2] = &dummy1;
		Check("last link counts", radio.HasAnyLink());
		Check("GetNthLink", radio.GetNthLink(2) == &dummy1 && radio.GetNthLink(0) == nullptr);
		links[2] = nullptr;
		links[0] = &dummy2;
		Check("first link counts", radio.HasAnyLink());
		radio.RadioLinks.Capacity = 0;
		radio.RadioLinks.Items = nullptr;
		Check("empty vector has none", !radio.HasAnyLink());
	}
	// TechnoClass
	{
		PlainTechno techno;
		AbstractClass * target = reinterpret_cast<AbstractClass *>(0x1234);
		techno.SetArchiveTarget(target);
		Check("archive target", techno.ArchiveTarget == target);
		PlanningTokenClass * token = reinterpret_cast<PlanningTokenClass *>(0x5678);
		techno.SetPlanningToken(token);
		Check("planning token set", techno.PlanningToken == token);
		Check("planning token get", techno.GetPlanningToken() == token);
		// The destructor would destroy the made-up token.
		techno.SetPlanningToken(nullptr);
	}
	// VeterancyStruct
	{
		VeterancyStruct v{0.0f};
		Check("rookie", !v.IsVeteran() && !v.IsElite());
		v.Veterancy = 0.999f;
		Check("almost veteran", !v.IsVeteran() && !v.IsElite());
		v.Veterancy = 1.0f;
		Check("veteran at 1.0", v.IsVeteran() && !v.IsElite());
		v.Veterancy = 1.999f;
		Check("veteran below 2.0", v.IsVeteran() && !v.IsElite());
		v.Veterancy = 2.0f;
		Check("elite at 2.0", !v.IsVeteran() && v.IsElite());
		v.Veterancy = 50.0f;
		Check("elite above", v.IsElite());
		v.Veterancy = -0.25f;
		Check("negative is neither", !v.IsVeteran() && !v.IsElite());
		v.SetVeteran(true);
		Check("SetVeteran", v.Veterancy == 1.0f);
		v.SetElite(true);
		Check("SetElite", v.Veterancy == 2.0f);
		v.SetVeteran(false);
		Check("SetVeteran(false) resets", v.Veterancy == 0.0f);
		v.SetElite(true);
		v.SetElite(false);
		Check("SetElite(false) resets", v.Veterancy == 0.0f);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
