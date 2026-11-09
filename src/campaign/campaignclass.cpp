#include "campaign/campaignclass.h"

#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "types/technotypeclass.h"  // ClassID

#include <new>

DynamicVectorClass<CampaignClass *> CampaignClass::Array;
CampaignClass **& CampaignClass::ArrayItems = CampaignClass::Array.Items;
int & CampaignClass::ArrayCount = CampaignClass::Array.Count;

// gamemd 0x46CB60 CampaignClass::CampaignClass(const char*)
CampaignClass::CampaignClass(char const * id)
	: AbstractTypeClass(id)
	, idxCD(-1)
	, FinalMovie(-1)
{
	// The vtable pointers are stored, then DynamicVectorClass::AddItem
	// inlined; the scenario and the description (wcscpy of the empty wide
	// string at 0x887734) are emptied last.
	Array.AddItem(this);
	Scenario[0] = '\0';
	Description[0] = 0;
}

// gamemd 0x46CE10 CampaignClass::CreateFromINIList(CCINIClass*)
void CampaignClass::CreateFromINIList(INIClass * ini)
{
	char const * const section = "Battles";
	int const keys = ini->GetKeyCount(section);
	for (int i = 0; i < keys; ++i) {
		char id[0x20];
		ini->ReadString(section, ini->GetKeyName(section, i), "", id, sizeof(id));
		CampaignClass * campaign = nullptr;
		for (int j = 0; j < Array.Count; ++j) {
			if (Platform_Stricmp(Array.Items[j]->ID, id) == 0) {
				campaign = Array.Items[j];
				break;
			}
		}
		if (campaign == nullptr) {
			// operator new then the constructor, inlined. The original goes
			// on to call LoadFromINI through a null pointer when the block
			// could not be had; the entry is skipped here instead.
			campaign = new (std::nothrow) CampaignClass(id);
			if (campaign == nullptr) {
				continue;
			}
		}
		campaign->LoadFromINI(ini); // vtable slot 25
	}
}

// gamemd 0x46CC90 CampaignClass::FindIndex(char const *)
int CampaignClass::FindIndex(char const * id)
{
	// The original passes a null ID straight to _stricmp (a fault in the
	// old runtime); it is answered with -1 here, as no match would be.
	if (id != nullptr) {
		for (int i = 0; i < Array.Count; ++i) {
			if (Platform_Stricmp(Array.Items[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x46CF80 CampaignClass::GetClassID(ClassID *) const
long CampaignClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xFFDAC848, 0x11D21517, 0x60007581, 0xB55B0508.
	*id = ClassID{0xFFDAC848, 0x1517, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}
