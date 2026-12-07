// VERIFIES 0x46CB60 (CampaignClass::CampaignClass(const char*)),
// VERIFIES 0x46CE10 (CreateFromINIList) and VERIFIES 0x46CC90 (FindIndex).
// Expected states worked out by hand from the pseudocode.
#include "campaign/campaignclass.h"

#include "ini/cciniclass.h"
#include "runtime/fixes.h"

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

} // namespace

int main()
{
	CampaignClass * first = new CampaignClass("CAMP1");
	Check("constructor: id, cd and movie -1, empty texts", std::strcmp(first->ID, "CAMP1") == 0 && first->idxCD == -1
		&& first->FinalMovie == -1 && first->Scenario[0] == '\0' && first->Description[0] == 0
		&& std::strcmp(first->Name, "CAMP1") == 0);
	Check("constructor: appended to Array", CampaignClass::Array.Count == 1 && CampaignClass::Array.Items[0] == first
		&& CampaignClass::ArrayCount == 1 && CampaignClass::ArrayItems[0] == first);

	// A CCINIClass: the campaigns' own LoadFromINI (0x46CCD0) reads the
	// description through its string table.
	CCINIClass ini;
	ini.WriteString("Battles", "1", "camp1");
	ini.WriteString("Battles", "2", "CAMP2");
	ini.WriteString("Battles", "3", "CAMP3");
	ini.WriteString("CAMP1", "Name", "First");
	ini.WriteString("CAMP2", "Name", "Second");
	CampaignClass::CreateFromINIList(&ini);
	Check("existing campaign reused, two made", CampaignClass::Array.Count == 3);
	Check("names loaded", std::strcmp(first->Name, "First") == 0 && std::strcmp(CampaignClass::Array.Items[1]->Name, "Second") == 0);
	Check("a campaign without a section keeps its id as name", std::strcmp(CampaignClass::Array.Items[2]->ID, "CAMP3") == 0
		&& std::strcmp(CampaignClass::Array.Items[2]->Name, "CAMP3") == 0);
	Check("find index", CampaignClass::FindIndex("camp2") == 1 && CampaignClass::FindIndex("CAMP9") == -1);
	if constexpr (Fixes::Enabled) {
		// The executable hands a null ID to _stricmp (a fault); FIX
		// CampaignFindIndexNullId answers -1.
		Check("find index: null (fixed)", CampaignClass::FindIndex(nullptr) == -1);
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
