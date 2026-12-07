// VERIFIES 0x45E7B0 (BuildingTypeClass::FindIndex), VERIFIES 0x427CB0
// (AnimTypeClass::FindIndex), VERIFIES 0x46CC90 (CampaignClass::FindIndex),
// VERIFIES 0x48DBE0 (Theater::FindIndex) and VERIFIES 0x48DF80
// (GroundType::GetLandTypeFromName). Expected values worked out by hand:
// case-insensitive matches against the arrays the test fills, the six
// theater IDs and the twelve land names.
#include "animtype/animtypeclass.h"
#include "w12a_typerules.h"
#include "buildingtype/buildingtypeclass.h"
#include "campaign/campaignclass.h"
#include "ground/groundtype.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "theater/theater.h"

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

template<class T>
void Name(T & type, char const * id)
{
	std::strncpy(type.ID, id, sizeof(type.ID) - 1);
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	BuildingTypeClass buildings[3];
	Name(buildings[0], "GACNST");
	Name(buildings[1], "GAPOWR");
	Name(buildings[2], "NAHAND");
	BuildingTypeClass * buildingItems[3] = {&buildings[0], &buildings[1], &buildings[2]};
	BuildingTypeClass::ArrayItems = buildingItems;
	BuildingTypeClass::ArrayCount = 3;
	Check("building: exact", BuildingTypeClass::FindIndex("GAPOWR") == 1);
	Check("building: case", BuildingTypeClass::FindIndex("nahand") == 2);
	Check("building: first", BuildingTypeClass::FindIndex("GaCnSt") == 0);
	Check("building: missing", BuildingTypeClass::FindIndex("GAWALL") == -1);
	Check("building: prefix is not a match", BuildingTypeClass::FindIndex("GAPOW") == -1);
	Check("building: null", BuildingTypeClass::FindIndex(nullptr) == -1);
	BuildingTypeClass::ArrayCount = 0;
	Check("building: empty array", BuildingTypeClass::FindIndex("GACNST") == -1);

	AnimTypeClass anims[2];
	Name(anims[0], "FIRE1");
	Name(anims[1], "SMOKEY");
	AnimTypeClass * animItems[2] = {&anims[0], &anims[1]};
	AnimTypeClass::ArrayItems = animItems;
	AnimTypeClass::ArrayCount = 2;
	Check("anim: found", AnimTypeClass::FindIndex("smokey") == 1);
	Check("anim: missing", AnimTypeClass::FindIndex("FIRE2") == -1);
	Check("anim: null", AnimTypeClass::FindIndex(nullptr) == -1);

	// The campaigns' destructor (0x46D090, wave 14b) announces them to the
	// type listeners, which RulesClass::PointerGotInvalid hears: rules that
	// outlive them, never deleted.
	RulesClass::Instance = new RulesClass;
	CampaignClass campaigns[2];
	Name(campaigns[0], "ALL1");
	Name(campaigns[1], "SOV1");
	CampaignClass * campaignItems[2] = {&campaigns[0], &campaigns[1]};
	CampaignClass::ArrayItems = campaignItems;
	CampaignClass::ArrayCount = 2;
	Check("campaign: found", CampaignClass::FindIndex("sov1") == 1);
	Check("campaign: missing", CampaignClass::FindIndex("YURI1") == -1);

	Check("theater temperate", Theater::FindIndex("TEMPERATE") == 0);
	Check("theater snow, any case", Theater::FindIndex("snow") == 1);
	Check("theater urban", Theater::FindIndex("Urban") == 2);
	Check("theater desert", Theater::FindIndex("DESERT") == 3);
	Check("theater new urban", Theater::FindIndex("NEWURBAN") == 4);
	Check("theater lunar", Theater::FindIndex("LUNAR") == 5);
	Check("theater unknown", Theater::FindIndex("ARCTIC") == -1);
	Check("theater null", Theater::FindIndex(nullptr) == -1);

	Check("land clear", GroundType::GetLandTypeFromName("Clear") == LandType::Clear);
	Check("land weeds, any case", GroundType::GetLandTypeFromName("WEEDS") == LandType::Weeds);
	Check("land tunnel", GroundType::GetLandTypeFromName("tunnel") == LandType::Tunnel);
	Check("land <none>", GroundType::GetLandTypeFromName("<none>") == LandType::None);
	Check("land <NONE>", GroundType::GetLandTypeFromName("<NONE>") == LandType::None);
	Check("land unknown", GroundType::GetLandTypeFromName("Lava") == LandType::None);
	if constexpr (Fixes::Enabled) {
		// The executable hands the null to _stricmp (a fault); FIX
		// GroundTypeNullName answers None.
		Check("land null (fixed)", GroundType::GetLandTypeFromName(nullptr) == LandType::None);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
