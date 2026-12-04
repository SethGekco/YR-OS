#include "ui/checklistclass.h"

#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "graphics/surface.h"
#include "platform/wcsicmp.h"
#include "runtime/fixes.h"
#include "ui/tabbedtextprint.h"

#include <new>

namespace {

// Not a game function: ListClass's line pointer as the entry it is here.
CheckListClass::Entry * AsEntry(WideChar const * line)
{
	return reinterpret_cast<CheckListClass::Entry *>(const_cast<WideChar *>(line));
}

WideChar const * AsLine(CheckListClass::Entry * entry)
{
	return reinterpret_cast<WideChar const *>(entry);
}

// The pixel of palette entry `index` in FileSystem's PALETTE_PAL
// (0x87F6C4), as ListClass's DrawEntry reads it.
unsigned PalettePixel(int index)
{
	ConvertClass const * const convert = ShapeButtonClass::PalettePal;
	if (convert->BytesPerPixel == 1) {
		return static_cast<unsigned char const *>(convert->PaletteData)[index];
	}
	return static_cast<unsigned short const *>(convert->PaletteData)[index];
}

} // namespace

// gamemd 0x488280 CheckListClass::CheckListClass(unsigned int, int, int, int, int, TextPrintType, SHPStruct*, SHPStruct*)
CheckListClass::CheckListClass(unsigned id, int x, int y, int width, int height, unsigned flags,
	SHPStruct * upShape, SHPStruct * downShape)
	: ListClass(id, x, y, width, height, flags, upShape, downShape) // 0x557230
{
	IsReadOnly = false;
}

// gamemd 0x4882D0 CheckListClass::~CheckListClass() (?)
// gamemd 0x4886E0 CheckListClass::~CheckListClass() (deleting)
CheckListClass::~CheckListClass()
{
	while (List.Count != 0) {
		Entry * const entry = AsEntry(ListClass::GetItem(0)); // 0x557AC0
		ListClass::RemoveItemAt(0);                           // 0x557730
		delete entry;                                          // 0x7C8B3D
	}
}

// gamemd 0x4884A0 CheckListClass::Action(unsigned int, unsigned int *, KeyModifier) (?)
bool CheckListClass::Action(unsigned flags, unsigned * key, KeyModifier)
{
	if (IsReadOnly) {
		return false;
	}
	bool const answer = ListClass::Action(flags, key, KeyModifier::None); // 0x557830
	if ((flags & static_cast<unsigned>(GadgetFlag::LeftPress)) != 0) {
		Entry * entry = AsEntry(ListClass::GetItem(SelectedIndex));
		bool const was = entry != nullptr && entry->Checked;
		entry = AsEntry(ListClass::GetItem(SelectedIndex));
		if (entry != nullptr && entry->Checked != !was) {
			entry->Checked = !was;
			MarkRedraw(); // slot 18
		}
	}
	return answer;
}

// gamemd 0x488310 CheckListClass::AddItem(const wchar_t*) (?)
int CheckListClass::AddItem(WideChar const * text)
{
	Entry * const entry = new (std::nothrow) Entry; // 0x7C8E17
	if (entry == nullptr) {
		return ListClass::AddItem(nullptr);
	}
	entry->Text = text;
	entry->Checked = false;
	return ListClass::AddItem(AsLine(entry)); // 0x5576A0
}

// gamemd 0x488350 CheckListClass::GetCurrentItem() (?)
WideChar const * CheckListClass::GetCurrentItem()
{
	Entry * const entry = AsEntry(ListClass::GetCurrentItem()); // 0x557AE0
	return entry != nullptr ? entry->Text : nullptr;
}

// gamemd 0x488360 CheckListClass::GetItem(int) (?)
WideChar const * CheckListClass::GetItem(int index)
{
	Entry * const entry = AsEntry(ListClass::GetItem(index)); // 0x557AC0
	return entry != nullptr ? entry->Text : nullptr;
}

// gamemd 0x488450 CheckListClass::SetChecked(int, bool) (?)
void CheckListClass::SetChecked(int index, bool checked)
{
	Entry * const entry = AsEntry(ListClass::GetItem(index)); // 0x557AC0
	if (entry != nullptr && entry->Checked != checked) {
		entry->Checked = checked;
		MarkRedraw(); // slot 18
	}
}

// gamemd 0x488480 CheckListClass::IsChecked(int) (?)
bool CheckListClass::IsChecked(int index)
{
	Entry * const entry = AsEntry(ListClass::GetItem(index)); // 0x557AC0
	return entry != nullptr ? entry->Checked : false;
}

// gamemd 0x4886C0 CheckListClass::RemoveItemAt(int) (?)
void CheckListClass::RemoveItemAt(int index)
{
	// Quirk kept: the entry is not deleted (it is lost).
	ListClass::RemoveItemAt(index); // 0x557730
}

// gamemd 0x488380 CheckListClass::RemoveItem(const wchar_t*) (?)
void CheckListClass::RemoveItem(WideChar const * text)
{
	for (int index = 0; index < GetCount(); ++index) { // slot 37
		Entry * const entry = AsEntry(ListClass::GetItem(index));
		if (entry == nullptr) {
			continue;
		}
		if constexpr (Fixes::Enabled) {
			// FIX CheckListRemoveNoText: the executable hands _wcsicmp an entry's null text (AddItem of null) and faults; this passes such an entry over.
			if (entry->Text == nullptr) {
				continue;
			}
		}
		if (Platform_Wcsicmp(entry->Text, text) == 0) { // _wcsicmp, 0x7DD0F8
			ListClass::RemoveItemAt(index);
			delete entry;
			return;
		}
	}
}

// gamemd 0x4883F0 CheckListClass::SetSelectedItem(const wchar_t*) (?)
void CheckListClass::SetSelectedItem(WideChar const * text)
{
	for (int index = 0; index < GetCount(); ++index) { // slot 37
		Entry * const entry = AsEntry(ListClass::GetItem(index));
		if (entry != nullptr && entry->Text != nullptr && Platform_Wcsicmp(entry->Text, text) == 0) { // as above
			SetSelectedIndex(index); // slot 46
			return;
		}
	}
}

// gamemd 0x4886D0 CheckListClass::SetSelectedIndex(int) (?)
void CheckListClass::SetSelectedIndex(int index)
{
	ListClass::SetSelectedIndex(index); // 0x557F40
}

// gamemd 0x488520 CheckListClass::DrawEntry(int, int, int, int, bool) (?)
void CheckListClass::DrawEntry(int index, int x, int y, int width, bool selected)
{
	if (index >= GetCount()) { // slot 37
		return;
	}
	Entry * const entry = AsEntry(ListClass::GetItem(index));
	if (entry == nullptr) {
		return;
	}
	// 100 characters, zeroed: the mark, a space, then the text through
	// swprintf (0x7CA564) with the text as the format. The original's
	// copy is unbounded and reads arguments for any '%' conversion the
	// text holds; here the text is cut at 97 characters, "%%" gives '%'
	// and any other '%' is copied as it is.
	WideChar line[100] = {};
	line[0] = entry->Checked ? WideChar(3) : WideChar(0x20);
	line[1] = 0x20;
	if (entry->Text != nullptr) {
		int out = 2;
		for (WideChar const * at = entry->Text; *at != 0 && out < 99; ++at) {
			if (at[0] == u'%' && at[1] == u'%') {
				++at;
			}
			line[out++] = *at;
		}
	}
	unsigned style = TextFlags;
	int const scheme = GetColorScheme(); // 0x4E12D0
	if (selected) {
		style |= 0x2000;
		unsigned const color = PalettePixel(ColorScheme::Array.Items[scheme]->unknown_31C); // 0xB054D4
		RectangleStruct const bar = {x, y, width, LineHeight};
		DSurface::Temp->FillRect(bar, color); // slot 5
	} else if ((style & 0x4000) == 0) {
		style |= 0x1000;
	}
	Point2D const where = {x, y};
	RectangleStruct whole;
	Point2D printed;
	Tabbed_Text_Print_Wide(&printed, line, DSurface::Temp, DSurface::Temp->GetRect(&whole), &where,
		ColorScheme::Array.Items[scheme], 0, style, static_cast<unsigned>(width), Tabs); // 0x4A6500, slot 30
}
