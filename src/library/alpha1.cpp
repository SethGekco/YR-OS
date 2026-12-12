#include "library/alpha1.h"

#include "ini/cciniclass.h"
#include "library/library.h"

// Not game functions: library Alpha 1 (alpha1.h).

namespace Library {
namespace Alpha1 {

GeneralSettings General;

void Read_General(CCINIClass * ini)
{
	// The help's value is `yes`; read as the game reads its own booleans.
	General.LoadSpecialYuriUI = ini->ReadBool("General", "LoadSpecialYuriUI", General.LoadSpecialYuriUI);
}

bool Special_Yuri_UI()
{
	return Active(Id::Alpha1) && General.LoadSpecialYuriUI;
}

void Reset()
{
	General = GeneralSettings();
}

} // namespace Alpha1
} // namespace Library
