#include "techno/radioclass.h"

// gamemd 0x65AD30 RadioClass::GetNthLink(int index) const
TechnoClass * RadioClass::GetNthLink(int index) const
{
	// Unchecked index into the link vector, as in the original.
	return RadioLinks_Items[index];
}

// gamemd 0x65AE30 RadioClass::HasAnyLink() const
bool RadioClass::HasAnyLink() const
{
	for (int i = 0; i < RadioLinks_Capacity; ++i) {
		if (RadioLinks_Items[i] != nullptr) {
			return true;
		}
	}
	return false;
}
