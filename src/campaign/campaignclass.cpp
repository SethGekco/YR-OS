#include "campaign/campaignclass.h"

#include "ini/cciniclass.h"
#include "ini/iniclass.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "text/convert.h"
#include "types/technotypeclass.h"  // ClassID

#include <cctype>
#include <cstring>
#include <new>

// gamemd 0x4E6EE0 CampaignClass::Array initializer (?)
// gamemd 0x4E6F20 CampaignClass::Array exit routine (?)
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
			// operator new then the constructor, inlined. A failed
			// allocation is used anyway: LoadFromINI below is called
			// through the null answer (a fault).
			campaign = new (std::nothrow) CampaignClass(id);
			if constexpr (Fixes::Enabled) {
				// FIX CampaignNoMemory: the executable calls LoadFromINI
				// through the null answer of a failed allocation (a
				// fault); this skips the entry.
				if (campaign == nullptr) {
					continue;
				}
			}
		}
		campaign->LoadFromINI(ini); // vtable slot 25
	}
}

// gamemd 0x46CC90 CampaignClass::FindIndex(char const *)
int CampaignClass::FindIndex(char const * id)
{
	// The executable passes a null ID straight to _stricmp (a fault in the
	// old runtime) when there is a campaign to compare it with.
	if constexpr (Fixes::Enabled) {
		// FIX CampaignFindIndexNullId: the executable compares a null ID
		// with _stricmp (a fault); this answers -1, as no match would be.
		if (id == nullptr) {
			return -1;
		}
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(Array.Items[i]->ID, id) == 0) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x46CCD0 CampaignClass::LoadFromINI(CCINIClass *)
bool CampaignClass::LoadFromINI(INIClass * ini)
{
	ini->Reset(); // 0x526B00
	if (!AbstractTypeClass::LoadFromINI(ini)) { // 0x410A60
		return false;
	}
	char const * const section = ID; // +0x24
	idxCD = ini->ReadInteger(section, "CD", idxCD);                    // 0x81B1D4; +0x98
	FinalMovie = ini->ReadMovie(section, "FinalMovie", FinalMovie);    // 0x4757D0; +0x29C
	// The original passes the scenario as both the default and the buffer
	// (a strncpy onto itself when the key is missing); a copy serves as the
	// default here, with the same result.
	char previous[sizeof(Scenario)];
	std::memcpy(previous, Scenario, sizeof(previous));
	ini->ReadString(section, "Scenario", previous, Scenario, 0x200); // +0x9C
	for (char * p = Scenario; *p != '\0'; ++p) {
		*p = static_cast<char>(std::toupper(static_cast<unsigned char>(*p))); // _strupr 0x7DCFC4
	}
	if (!ini->ReadBool(section, "DebugOnly", false)) {
		static_cast<CCINIClass *>(ini)->ReadStringtableEntry(section, "Description", Description, 0x80); // 0x529160; +0x2A0
		return true;
	}
	// A debug campaign shows its description text as it is, marked.
	// Memory-unsafe in the executable, kept: its buffer is 0x400 bytes, so
	// a text of more than 1,003 characters runs the strcat (in line) past
	// it, and the widening has no limit (-1), so more than 127 characters
	// run past the 128-unit Description, past the end of the object.
	if constexpr (Fixes::Enabled) {
		// FIX CampaignDebugDescriptionBound: the executable strcats the mark
		// past its 0x400-byte buffer for a text of more than 1,003
		// characters and widens without a limit past the 128-unit
		// Description; this holds the longest text with its mark and stops
		// the widening at 127 units and the terminator.
		char text[0x400 + sizeof(" - for debug/testing")];
		ini->ReadString(section, "Description", nullptr, text, 0x400);
		std::strcat(text, " - for debug/testing"); // 0x81B18C
		CharToWideString(Description, text, 127); // 0x735060
		return true;
	}
	char text[0x400];
	ini->ReadString(section, "Description", nullptr, text, 0x400);
	std::strcat(text, " - for debug/testing"); // 0x81B18C, unbounded
	CharToWideString(Description, text, -1); // 0x735060, no limit
	return true;
}

// gamemd 0x46CF80 CampaignClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL CampaignClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xFFDAC848, 0x11D21517, 0x60007581, 0xB55B0508.
	*id = ClassID{0xFFDAC848, 0x1517, 0x11D2, {0x81, 0x75, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

#include "platform/com.h"
#include "runtime/crc.h"
#include "trigger/triggerimage.h"

// gamemd 0x46CC10 CampaignClass::~CampaignClass()
// gamemd 0x46D090 CampaignClass::~CampaignClass() (deleting)
CampaignClass::~CampaignClass()
{
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	// DynamicVectorClass::RemoveItem inlined after the search (slot 4).
	CampaignClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// Then AbstractTypeClass::~AbstractTypeClass (0x4109C0).
}

// gamemd 0x46CFC0 CampaignClass::ComputeCRC(CRCEngine &) const
void CampaignClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(idxCD);      // +0x98; 0x4A1D50
	crc(Scenario);   // +0x9C; 0x4A1DB0
	crc(FinalMovie); // +0x29C
}

// gamemd 0x46D000 CampaignClass::Load(IStream *)
long OPENYR_SYSTEM_CALL CampaignClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// `this` is tested for null before the no-init constructor runs; it is
	// never null here.
	ConstructNoInit(); // 0x410960, then the vtables again
	return 0;
}

// gamemd 0x46D050 CampaignClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL CampaignClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	return static_cast<int>(result) < 0 ? result : 0;
}

void CampaignClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractTypeClass::Pack_Image(image);
	Put32(image, 0x98, static_cast<unsigned>(idxCD));
	std::memcpy(image + 0x9C, Scenario, sizeof Scenario);
	Put32(image, 0x29C, static_cast<unsigned>(FinalMovie));
	for (int i = 0; i < 128; ++i) {
		image[0x2A0 + 2 * i] = static_cast<unsigned char>(Description[i]);
		image[0x2A1 + 2 * i] = static_cast<unsigned char>(Description[i] >> 8);
	}
}

void CampaignClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractTypeClass::Unpack_Image(image);
	idxCD = static_cast<int>(Get32(image, 0x98));
	std::memcpy(Scenario, image + 0x9C, sizeof Scenario);
	FinalMovie = static_cast<int>(Get32(image, 0x29C));
	for (int i = 0; i < 128; ++i) {
		Description[i] = static_cast<WideChar>(image[0x2A0 + 2 * i] | image[0x2A1 + 2 * i] << 8);
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for CampaignClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F01B0 VectorClass<CampaignClass *>::~VectorClass() (deleting)
// gamemd 0x4F0200 DynamicVectorClass<CampaignClass *>::~DynamicVectorClass() (deleting)
template VectorClass<CampaignClass *>::~VectorClass();
// gamemd 0x4EC300 VectorClass<CampaignClass *>::operator==(VectorClass<CampaignClass *> const &) const
template bool VectorClass<CampaignClass *>::operator==(VectorClass<CampaignClass *> const &) const;
// gamemd 0x4EC340 VectorClass<CampaignClass *>::SetCapacity(int, CampaignClass * *)
template bool VectorClass<CampaignClass *>::SetCapacity(int, CampaignClass * *);
// gamemd 0x4EC480 DynamicVectorClass<CampaignClass *>::SetCapacity(int, CampaignClass * *)
template bool DynamicVectorClass<CampaignClass *>::SetCapacity(int, CampaignClass * *);
// gamemd 0x4EC3F0 VectorClass<CampaignClass *>::Clear()
template void VectorClass<CampaignClass *>::Clear();
// gamemd 0x4E8A20 DynamicVectorClass<CampaignClass *>::Clear()
template void DynamicVectorClass<CampaignClass *>::Clear();
// gamemd 0x4EC420 VectorClass<CampaignClass *>::FindItemIndex(CampaignClass * const &) const
template int VectorClass<CampaignClass *>::FindItemIndex(CampaignClass * const &) const;
// gamemd 0x4EC530 DynamicVectorClass<CampaignClass *>::FindItemIndex(CampaignClass * const &) const
template int DynamicVectorClass<CampaignClass *>::FindItemIndex(CampaignClass * const &) const;
// gamemd 0x4EC460 VectorClass<CampaignClass *>::GetItemIndex(CampaignClass * const *) const
// gamemd 0x4E8A50 VectorClass<CampaignClass *>::GetItemIndex(CampaignClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<CampaignClass *>::GetItemIndex(CampaignClass * const *) const;
// gamemd 0x4E8A70 VectorClass<CampaignClass *>::GetItem(int) const
template CampaignClass * VectorClass<CampaignClass *>::GetItem(int) const;
