#include "campaign/campaignclass.h"

#include "platform/stricmp.h"

CampaignClass ** CampaignClass::ArrayItems = nullptr;
int CampaignClass::ArrayCount = 0;

// gamemd 0x46CC90 CampaignClass::FindIndex(char const *)
int CampaignClass::FindIndex(char const * id)
{
	// The original passes a null ID straight to _stricmp (a fault in the
	// old runtime); it is answered with -1 here, as no match would be.
	if (id != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}
