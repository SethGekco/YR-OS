// Library Gamma 6 (Ares 0.7): a side's dialog background, [Side]
// DialogBackground.Image= with DialogBackground.Palette= (each requiring
// the other); a file that is not there keeps gamemd's. The hook
// (OwnerDraw's dialog painting in game) is checked by the code review.

#include "w12n_common.h"

#include "ini/cciniclass.h"
#include "library/gamma6.h"
#include "library/library.h"
#include "side/sideclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

int main()
{
	SideClass & dressed = *new SideClass("G6DRESSEDSIDE"); // kept
	SideClass & half = *new SideClass("G6HALFSIDE"); // kept
	CCINIClass rules;
	rules.WriteString("G6DRESSEDSIDE", "DialogBackground.Image", "G6DLG.SHP");
	rules.WriteString("G6DRESSEDSIDE", "DialogBackground.Palette", "G6DLG.PAL");
	rules.WriteString("G6HALFSIDE", "DialogBackground.Image", "G6HALF.SHP");
	SHPStruct * shape = nullptr;
	ConvertClass * convert = nullptr;

	Library::Clear();
	Library::Select(Library::Id::Gamma5);
	Library::Read_General(&rules);
	Check("gamma5: not read", Library::Gamma6::Dialog_File(SideClass::Array.FindItemIndex(&dressed), true) == nullptr);
	Library::Select(Library::Id::Gamma6);
	Library::Read_General(&rules);
	char const * const image = Library::Gamma6::Dialog_File(SideClass::Array.FindItemIndex(&dressed), true);
	char const * const palette = Library::Gamma6::Dialog_File(SideClass::Array.FindItemIndex(&dressed), false);
	Check("gamma6: both read", image != nullptr && std::strcmp(image, "G6DLG.SHP") == 0 && palette != nullptr
		&& std::strcmp(palette, "G6DLG.PAL") == 0);
	Check("gamma6: the image alone, gamemd's", !Library::Gamma6::Side_Dialog(SideClass::Array.FindItemIndex(&half), shape, convert)
		&& shape == nullptr);
	Check("gamma6: files not there, gamemd's", !Library::Gamma6::Side_Dialog(SideClass::Array.FindItemIndex(&dressed), shape, convert)
		&& shape == nullptr && convert == nullptr);
	Library::Clear();
	Check("cleared", Library::Gamma6::Dialog_File(SideClass::Array.FindItemIndex(&dressed), true) == nullptr);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
