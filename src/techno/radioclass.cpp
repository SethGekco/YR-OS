#include "techno/radioclass.h"

// gamemd 0x65AD30 RadioClass::GetNthLink(int index) const
TechnoClass * RadioClass::GetNthLink(int index) const
{
	// Unchecked index into the link vector, as in the original.
	return RadioLinks.Items[index];
}

// gamemd 0x65AE30 RadioClass::HasAnyLink() const
bool RadioClass::HasAnyLink() const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		if (RadioLinks.Items[i] != nullptr) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65AD50 RadioClass::ContainsLink(TechnoClass const * techno) const
bool RadioClass::ContainsLink(TechnoClass const * techno) const
{
	// The original computes FindLinkIndex inline and tests it against -1.
	return FindLinkIndex(techno) != -1;
}

// gamemd 0x65AD90 RadioClass::FindLinkIndex(TechnoClass const * techno) const
int RadioClass::FindLinkIndex(TechnoClass const * techno) const
{
	if (techno != nullptr) {
		for (int i = 0; i < RadioLinks.Capacity; ++i) {
			if (RadioLinks.Items[i] == techno) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x65ADC0 RadioClass::HasFreeLink() const
bool RadioClass::HasFreeLink() const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		if (RadioLinks.Items[i] == nullptr) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65ADF0 RadioClass::HasFreeLink(TechnoClass const * techno) const
bool RadioClass::HasFreeLink(TechnoClass const * techno) const
{
	for (int i = 0; i < RadioLinks.Capacity; ++i) {
		TechnoClass * link = RadioLinks.Items[i];
		if (link == nullptr || link == techno) {
			return true;
		}
	}
	return false;
}

// gamemd 0x65AE60 RadioClass::SetLinkCount(int)
void RadioClass::SetLinkCount(int count)
{
	int const old = RadioLinks.Capacity;
	if (old < count) {
		RadioLinks.SetCapacity(count, nullptr); // through the vector's vtable (slot 2)
		// The new slots are emptied. The original writes them whether or not
		// the block was had (a failed allocation writes through null); here
		// a null block skips the fill.
		if (RadioLinks.Items != nullptr) {
			for (int i = old; i < count; ++i) {
				RadioLinks.Items[i] = nullptr;
			}
		}
	}
}
