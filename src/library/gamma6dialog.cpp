#include "library/gamma6.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "file/filesystem.h"
#include "graphics/shpstruct.h"
#include "ini/cciniclass.h"
#include "side/sideclass.h"

#include <string>
#include <unordered_map>

// Not game functions: library Gamma 6, Ares 0.7's side dialog backgrounds
// (new/sidescountries/uiside: [Side] DialogBackground.Image=,
// DialogBackground.Palette=, each requiring the other); gamma6.h.

namespace Library {
namespace Gamma6 {

namespace {

struct SideDialog
{
	std::string Image;
	std::string Palette;
	bool Loaded = false;
	SHPStruct * Shape = nullptr;
	bool Allocated = false;
	BytePalette * Colours = nullptr;
	ConvertClass * Convert = nullptr;
};

std::unordered_map<int, SideDialog> Dialogs; // by side index

void Release(SideDialog & dialog)
{
	if (dialog.Allocated && dialog.Shape != nullptr) {
		dialog.Shape->~SHPStruct();
		::operator delete(dialog.Shape);
	}
	dialog.Shape = nullptr;
	dialog.Allocated = false;
	if (dialog.Colours != nullptr) {
		::operator delete(dialog.Colours);
		dialog.Colours = nullptr;
	}
	delete dialog.Convert;
	dialog.Convert = nullptr;
	dialog.Loaded = false;
}

} // namespace

void Read_Side_Dialogs(CCINIClass * ini)
{
	if (!In_Series() || ini == nullptr) {
		return;
	}
	if (ini == CCINIClass::INI_Rules) {
		Reset_Dialog();
	}
	char value[0x40];
	for (int side = 0; side < SideClass::Array.Count; ++side) {
		SideClass const * const type = SideClass::Array.Items[side];
		if (type == nullptr) {
			continue;
		}
		for (bool image : {true, false}) {
			char const * const key = image ? "DialogBackground.Image" : "DialogBackground.Palette";
			if (ini->ReadString(type->ID, key, "", value, sizeof(value)) == 0) {
				continue;
			}
			SideDialog & dialog = Dialogs[side];
			Release(dialog);
			(image ? dialog.Image : dialog.Palette) = value;
		}
	}
}

char const * Dialog_File(int side, bool image)
{
	auto const found = Dialogs.find(side);
	if (found == Dialogs.end()) {
		return nullptr;
	}
	std::string const & name = image ? found->second.Image : found->second.Palette;
	return name.empty() ? nullptr : name.c_str();
}

bool Side_Dialog(int side, SHPStruct *& shape, ConvertClass *& convert)
{
	if (!In_Series() || Dialogs.empty()) {
		return false;
	}
	auto const found = Dialogs.find(side);
	if (found == Dialogs.end() || found->second.Image.empty() || found->second.Palette.empty()) {
		return false;
	}
	SideDialog & dialog = found->second;
	if (!dialog.Loaded) {
		dialog.Loaded = true;
		dialog.Shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(dialog.Image.c_str(), dialog.Allocated));
		ConvertClass::CreateFromFile(dialog.Palette.c_str(), dialog.Colours, dialog.Convert);
	}
	// A file that is not there: gamemd's background stays.
	if (dialog.Shape == nullptr || dialog.Convert == nullptr) {
		return false;
	}
	shape = dialog.Shape;
	convert = dialog.Convert;
	return true;
}

void Reset_Dialog()
{
	for (auto & entry : Dialogs) {
		Release(entry.second);
	}
	Dialogs.clear();
}

} // namespace Gamma6
} // namespace Library
