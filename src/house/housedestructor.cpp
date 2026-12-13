// The house's destructor (wave 17a, foundation pass).

#include "house/houseclass.h"

#include "game/globals.h"
#include "library/alpha8.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/waypointpathclass.h"
#include "object/pointerexpirednotification.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "super/superclass.h"
#include "trigger/tagclass.h"

HouseClass * HouseClass::Unknown_89C374 = nullptr;

// gamemd 0x4F7140 HouseClass::~HouseClass()
// gamemd 0x50E380 HouseClass::~HouseClass() (deleting)
HouseClass::~HouseClass()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha8 IsStolenTech= (1.10): the house's thefts.
		Library::Alpha8::Forget_House(this);
		// LIBRARY Gamma1 (Ares 0.1): its stolen technologies.
		Library::Gamma1::Forget_House_Techs(this);
	}
	// The vtables of the object and of its three interfaces (+0x24, +0x28,
	// +0x2C) are set back to the house's first: the language's part.
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	Type = nullptr;                                    // +0x34

	for (WaypointPathClass *& path : PlanningPaths) { // +0x210, 12
		if (path != nullptr) {
			delete path; // slot 8 with the flag
		}
		path = nullptr;
	}

	// Every superweapon deleted, the count read again each step; the list
	// then cleared (slot 3).
	for (int i = 0; i < Supers.Count; ++i) { // +0x264
		if (Supers.Items[i] != nullptr) {   // +0x258
			delete Supers.Items[i];
		}
	}
	Supers.Clear();

	// An outside AI is released (slot 2) only while a game is on.
	if (AIGeneral != nullptr && Game::IsActive) { // +0x57E0; 0xA8E9A0
		AIGeneral->Release();
		AIGeneral = nullptr;
	}

	// The related tags deleted from the front until the list is empty: a
	// dying tag announces itself and this house, listed for tags, takes it
	// out (PointerExpired). The front entry stays when it is null or the
	// house is not listed for tags: the loop goes round forever then.
	while (RelatedTags.Count > 0) { // +0x48
		TagClass * const tag = RelatedTags.Items[0]; // +0x3C
		int const count = RelatedTags.Count;
		if (tag != nullptr) {
			delete tag; // slot 8 with the flag
		}
		if constexpr (Fixes::Enabled) {
			// FIX HouseTagsFrontStays: the executable loops forever when
			// the front entry stays (a null entry, or a house not listed
			// for tags); this takes it out as RemoveItem would.
			if (RelatedTags.Count == count && RelatedTags.Items[0] == tag) {
				RelatedTags.RemoveItem(0);
			}
		}
	}

	// The starting units freed from the last (operator delete 0x7C8B3D),
	// their list then cleared (slot 3).
	for (int i = StartingUnits.Count - 1; i >= 0; --i) { // +0x17C
		delete StartingUnits.Items[i];                    // +0x170
	}
	StartingUnits.Clear();

	// Each connection point released (slot 2) until it answers 0, its
	// entry then null; the list cleared (slot 3).
	for (int i = 0; i < WaypointPath.Count; ++i) { // +0x16074
		bool release = true;
		if constexpr (Fixes::Enabled) {
			// FIX HouseReleaseNullPoint: the executable calls Release
			// (slot 2) through a null entry (a fault); this passes it over.
			release = WaypointPath.Items[i] != nullptr; // +0x16068
		}
		if (release) {
			while (WaypointPath.Items[i]->Release() != 0) {
			}
		}
		WaypointPath.Items[i] = nullptr;
	}
	WaypointPath.Clear();
	unknown_1607C = nullptr; // +0x1607C

	// Out of five notification lists: each searched (slot 4), the entry
	// then taken out (DynamicVectorClass::RemoveItem, 0x45ADD0).
	for (PointerExpiredNotification * list :
		{&PointerExpiredNotification::NotifyInvalidType, &PointerExpiredNotification::NotifyInvalidFactory,
			&PointerExpiredNotification::NotifyInvalidWaypoint, &PointerExpiredNotification::NotifyInvalidTag,
			&PointerExpiredNotification::NotifyInvalidObject}) { // 0xB0F670, 0xB0F640, 0xB0F5F0, 0xB0F618, 0xB0F720
		int const index = list->Array.FindItemIndex(this);
		if (index != -1) {
			list->Array.RemoveItem(index);
		}
	}

	if (Unknown_89C374 == this) { // 0x89C374
		Unknown_89C374 = nullptr;
	}

	// Out of HouseClass::Array (0xA80228): searched through its vtable
	// (slot 4), then taken out by 0x510820, DynamicVectorClass<T>::
	// RemoveItem (runtime/vectorclass.h), whose body is here on the two
	// words the model keeps of the vector: only the upper bound is tested.
	int index = -1;
	for (int i = 0; i < ArrayCount; ++i) { // 0xA80238
		if (ArrayItems[i] == this) {       // 0xA8022C
			index = i;
			break;
		}
	}
	if (index != -1 && index < ArrayCount) {
		--ArrayCount;
		for (int i = index + 1; i <= ArrayCount; ++i) {
			ArrayItems[i - 1] = ArrayItems[i];
		}
	}

	// The members' destructors follow (WaypointPath, the base plan, the
	// three drop ships 0x4B69D0, ScoutNodes, AngerNodes, the twelve
	// counters 0x49F9D0, the ten unit trackers 0x749010, Supers,
	// StartingUnits, the eleven building lists and RelatedTags), then
	// AbstractClass's (0x4101F0). The deleting form (0x50E380) frees the
	// block afterwards (operator delete 0x7C8B3D).
}
