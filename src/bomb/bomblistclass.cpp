#include "bomb/bomblistclass.h"

#include "bomb/bombclass.h"

BombListClass BombListClass::Instance;

// gamemd 0x439080 BombListClass::AddDetector(TechnoClass *)
void BombListClass::AddDetector(TechnoClass * detector)
{
	// Detectors.AddItem inlined (the vector grows by its increment when
	// full and allowed to); a failure to grow drops the detector silently.
	Detectors.AddItem(detector);
}

// gamemd 0x4390D0 BombListClass::RemoveDetector(TechnoClass *)
void BombListClass::RemoveDetector(TechnoClass * detector)
{
	// FindItemIndex through the vtable, then RemoveItem inlined.
	int const index = Detectors.FindItemIndex(detector);
	if (index != -1 && index < Detectors.Count) {
		Detectors.RemoveItem(index);
	}
}

// gamemd 0x439150 BombListClass::PointerGotInvalid(AbstractClass *)
void BombListClass::PointerGotInvalid(AbstractClass * invalid)
{
	// The pointer is looked for among the bombs (not the detectors) and
	// removed from there when found.
	BombClass * const asBomb = static_cast<BombClass *>(invalid);
	int const index = Bombs.FindItemIndex(asBomb);
	if (index != -1 && index < Bombs.Count) {
		Bombs.RemoveItem(index);
	}
	// A bomb whose planter is going away keeps no pointer to it.
	for (int i = 0; i < Bombs.Count; ++i) {
		BombClass * bomb = Bombs.Items[i];
		// Compared as addresses: TechnoClass is not yet derived from
		// AbstractClass here (MERGE).
		if (bomb != nullptr && static_cast<void const *>(bomb->Owner) == static_cast<void const *>(invalid)) {
			bomb->Owner = nullptr;
		}
	}
}
