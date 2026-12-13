#include "library/beta1.h"

#include "ini/cciniclass.h"
#include "library/library.h"

// Not game functions: library Beta 1 (NPatch 1.00); beta1.h.

namespace Library {
namespace Beta1 {

namespace {

bool SpecialThirdUI = false;

} // namespace

bool In_Series()
{
	return Beta_Series() >= 1;
}

void Read_General(CCINIClass * ini)
{
	SpecialThirdUI = ini->ReadBool("UISettings", "UseSpecialThirdUI", SpecialThirdUI);
}

bool Use_Special_Third_UI()
{
	return In_Series() && SpecialThirdUI;
}

void Reset()
{
	SpecialThirdUI = false;
}

} // namespace Beta1
} // namespace Library
