#include "ionblast/ionblastclass.h"

DynamicVectorClass<IonBlastClass *> IonBlastClass::Array;

// gamemd 0x53CB10 IonBlastClass::IonBlastClass(CoordStruct)
IonBlastClass::IonBlastClass(CoordStruct location)
{
	Location = location;
	Lifetime = 0;
	DisableIonBeam = 0;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x53CB90 IonBlastClass::~IonBlastClass()
IonBlastClass::~IonBlastClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}
