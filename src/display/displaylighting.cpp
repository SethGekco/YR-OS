// DisplayClass: the whole map's lighting made again (wave 17b, lower range).
#include "display/displayclass.h"

#include "cell/cellclass.h"
#include "lighting/lightconvertclass.h"

// gamemd 0x4AE450 DisplayClass::ResetAllLighting() (?)
void DisplayClass::ResetAllLighting()
{
	LightConvertClass::ResetAll(); // 0x545000
	// The cells of the global map (0x87F7E8), whatever `this` is.
	MapClass::Instance.CellIteratorReset(); // 0x578350
	CellClass * cell = MapClass::Instance.CellIteratorNext(); // 0x578290
	MapClass::InvalidCell.LightConvert = nullptr; // 0xABDC84
	while (cell != nullptr) {
		cell->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x483E30
		cell = MapClass::Instance.CellIteratorNext();
	}
	RedrawSidebar(1); // slot 14 (+0x38), 0x4F42F0
}
