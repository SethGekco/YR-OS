// Library Delta 3 (Phobos 0.3), batch d-7b: [JumpjetControls] re-enabled
// as the TechnoTypes' defaults and the jumpjet layer deviation
// (delta3jumpjet.cpp Read_Jumpjet_Keys, Layer_Deviates), the latter
// through JumpjetLocomotionClass::In_Which_Layer.

#include "w12n_common.h"

#include "fakes.h"

#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "locomotion/jumpjetlocomotionclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

// A jumpjet locomotor whose movement is not run.
struct TestJump : JumpjetLocomotionClass
{
	bool OPENYR_SYSTEM_CALL Process() override { return true; }
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct) override {}
	void OPENYR_SYSTEM_CALL Stop_Moving() override {}
	long OPENYR_SYSTEM_CALL Save(IStream *, int) override { return 0; }
	long OPENYR_SYSTEM_CALL Piggyback_CLSID(ClassID *) override { return 0; }
};

// A unit whose slot 21 is the test's.
class AirUnit : public FakeUnit
{
public:
	bool IsInAir() const override { return InAir; }
	bool InAir = true;
};

UnitTypeClass & Type(char const * id)
{
	UnitTypeClass * const type = new UnitTypeClass(id); // kept
	return *type;
}

void TestControls()
{
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("JumpjetControls", "CruiseHeight", "700");
	rules.WriteString("JumpjetControls", "TurnRate", "6");
	rules.WriteString("JumpjetControls", "Crash", "7.5");
	rules.WriteString("JumpjetControls", "NoWobbles", "yes");
	rules.WriteString("JumpjetControls", "WobblesPerSecond", "0.25");
	rules.WriteString("D3JKOWN", "JumpjetHeight", "300");
	UnitTypeClass & plain = Type("D3JKPLAIN");
	UnitTypeClass & own = Type("D3JKOWN");
	UnitTypeClass & later = Type("D3JKLATER");
	CheckIs("gamemd's constructor: height 500", plain.JumpjetHeight, 500);

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Library::Read_Techno_Type(&plain, &rules);
	CheckIs("Delta2: the type's own default", plain.JumpjetHeight, 500);

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	Library::Read_Techno_Type(&plain, &rules);
	Library::Read_Techno_Type(&own, &rules);
	CheckIs("CruiseHeight= for JumpjetHeight=", plain.JumpjetHeight, 700);
	CheckIs("TurnRate= for JumpjetTurnRate=", plain.JumpjetTurnRate, 6);
	Check("Crash= for JumpjetCrash=", plain.JumpjetCrash == 7.5f);
	Check("NoWobbles= for JumpjetNoWobbles=", plain.JumpjetNoWobbles);
	Check("WobblesPerSecond= for JumpjetWobbles=", plain.JumpjetWobbles == 0.25f);
	CheckIs("a key not given: the type's", plain.JumpjetSpeed, 14);
	CheckIs("the type's own key stays", own.JumpjetHeight, 500);
	CCINIClass map;
	Library::Read_Techno_Type(&later, &map);
	CheckIs("a map's pass gives no defaults", later.JumpjetHeight, 500);

	CCINIClass::INI_Rules = savedRules;
	Library::Clear();
}

void TestLayer(World & world)
{
	world.Reset();
	CCINIClass * const savedRules = CCINIClass::INI_Rules;
	CCINIClass rules;
	CCINIClass::INI_Rules = &rules;
	rules.WriteString("D3JKSTAY", "JumpjetAllowLayerDeviation", "no");
	rules.WriteString("D3JKGO", "JumpjetAllowLayerDeviation", "yes");
	UnitTypeClass & stay = Type("D3JKSTAY");
	UnitTypeClass & go = Type("D3JKGO");
	UnitTypeClass & plain = Type("D3JKLAYER");
	TestJump * const jump = new TestJump; // kept
	AirUnit unit;
	unit.Type = &plain;
	unit.Location = CoordStruct{4 * 256 + 128, 4 * 256 + 128, 0};
	jump->LinkedTo = &unit;
	jump->Owner = &unit;
	jump->Height = 300;
	unit.Height = 600;

	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	for (UnitTypeClass * type : {&stay, &go, &plain}) {
		Library::Read_Techno_Type(type, &rules);
	}
	Check("by default: the top layer above the cruise height", jump->In_Which_Layer() == Layer::Top);
	unit.Type = &stay;
	Check("JumpjetAllowLayerDeviation=no: the air layer", jump->In_Which_Layer() == Layer::Air);
	unit.Height = 0;
	Check("on the ground still the ground layer", jump->In_Which_Layer() == Layer::Ground);
	unit.Height = 600;

	rules.WriteString("JumpjetControls", "AllowLayerDeviation", "no");
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta3::Read_Jumpjet_Rules(&rules);
	for (UnitTypeClass * type : {&stay, &go, &plain}) {
		Library::Read_Techno_Type(type, &rules);
	}
	unit.Type = &plain;
	Check("[JumpjetControls] AllowLayerDeviation=no: the air layer", jump->In_Which_Layer() == Layer::Air);
	unit.Type = &go;
	Check("the type's yes over it", jump->In_Which_Layer() == Layer::Top);

	Library::Clear();
	Library::Select(Library::Id::Delta2);
	unit.Type = &stay;
	Check("Delta2: gamemd's layers", jump->In_Which_Layer() == Layer::Top);

	jump->LinkedTo = nullptr;
	jump->Owner = nullptr;
	CCINIClass::INI_Rules = savedRules;
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestControls();
	TestLayer(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
