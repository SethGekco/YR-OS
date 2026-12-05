// The owner-drawn dialogs' font cache (ui/ownerdraw.h), wave 26 (w26b13):
// RecordList's search and the font maker, which no caller in the
// executable reaches.
#include "ui/ownerdraw.h"

#include "platform/gdi.h"
#include "platform/gdistate.h"
#include "platform/gdiwindow.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"

#include <cmath>
#include <cstddef>
#include <cstring>
#include <new>

namespace {

// The executable's LOGFONTA ends its stack frame: a face name of 32
// characters or more is copied on over the return address (a fault). The
// spill takes what C++ cannot write past the structure. Modelling.
struct FontRequest
{
	Platform::LogFont Font;
	char Spill[0x100];
};

// strcpy of `name` into the bytes of `target` from `offset` on, as far as
// the object goes (the executable writes on; Modelling).
template<class T>
void Copy_Name(T & target, std::size_t offset, char const * name)
{
	std::size_t const room = sizeof(T) - offset;
	std::size_t length = std::strlen(name) + 1;
	if (length > room) {
		length = room;
	}
	std::memcpy(reinterpret_cast<char *>(&target) + offset, name, length);
}

// The block grown as the executable does it in line: twice the count, 10
// at least, zeroed (operator new 0x7C8E17), the records copied as bytes,
// the old block freed (operator delete 0x7C8B3D, also of null).
void Grow(OwnerDraw::RecordList & list)
{
	int capacity = list.Count * 2;
	if (capacity < 10) {
		capacity = 10;
	}
	std::size_t const bytes = static_cast<std::size_t>(capacity) * sizeof(OwnerDraw::FontRecord);
	void * const block = ::operator new(bytes);
	std::memset(block, 0, bytes);
	if (list.Items != nullptr) {
		std::memcpy(block, list.Items, static_cast<std::size_t>(list.Count) * sizeof(OwnerDraw::FontRecord));
	}
	::operator delete(list.Items);
	list.Items = block;
	list.Capacity = capacity;
}

} // namespace

// gamemd 0x775DB0 OwnerDraw::Find_Font(HDC, char const *, int, int, unsigned) (?)
void * OwnerDraw::Find_Font(void * dc, char const * name, int width, int height, unsigned style)
{
	RecordList & list = RecordList::Instance; // 0xB72F38
	FontRecord record;
	for (int index = 0; index < list.Count; ++index) {
		if (index >= 0 && index < list.Count) {
			record = static_cast<FontRecord *>(list.Items)[index]; // 0x24 words copied
		}
		if (std::strcmp(record.Name, name) == 0 && record.Width == width && record.Height == height
			&& record.Style == style) {
			return record.Font;
		}
	}
	if (dc == nullptr) {
		return nullptr;
	}
	void * const font = Make_Font(dc, name, width, height, style); // 0x7760B0
	if (font == nullptr) {
		return nullptr;
	}
	if constexpr (Fixes::Enabled) {
		// FIX FontRecordNameBound: the executable copies the whole name
		// (strcpy) into the record's 0x80 bytes and on into the words
		// behind it (a name of 0x90 characters or more into its own stack
		// frame); this stops at 0x7F characters.
		std::strncpy(record.Name, name, sizeof(record.Name) - 1);
		record.Name[sizeof(record.Name) - 1] = 0;
	} else {
		Copy_Name(record, 0, name);
	}
	record.Height = height;
	record.Style = style;
	record.Width = width;
	record.Font = font;
	int const index = list.Count; // added at the end
	if (list.Capacity <= index && list.Capacity <= list.Count) {
		Grow(list);
	}
	if (list.Capacity <= list.Count) {
		Grow(list);
	}
	FontRecord * const items = static_cast<FontRecord *>(list.Items);
	if (index < list.Count) {
		std::memmove(items + index + 1, items + index,
			static_cast<std::size_t>(list.Count - index) * sizeof(FontRecord)); // 0x7CA090
	}
	if (items + index != nullptr) {
		items[index] = record;
	}
	++list.Count;
	return font;
}

// gamemd 0x7760B0 OwnerDraw::Make_Font(HDC, char const *, int, int, unsigned) (?)
void * OwnerDraw::Make_Font(void * dc, char const * name, int width, int height, unsigned style)
{
	Platform::Save_DC(dc);                              // 0x7E10A4
	Platform::Set_Graphics_Mode(dc, 2);                 // 0x7E10A8 GM_ADVANCED
	Platform::Modify_World_Transform(dc, nullptr, 1);   // 0x7E109C MWT_IDENTITY
	Platform::Set_Viewport_Org(dc, 0, 0, nullptr);      // 0x7E1098
	Platform::Set_Window_Org(dc, 0, 0, nullptr);        // 0x7E10A0
	Point2D point;
	point.X = width;
	point.Y = height;
	Platform::DP_To_LP(dc, &point, 1); // 0x7E1090
	FontRequest request{};
	Platform::LogFont & font = request.Font;
	font.Width = 0;
	font.Escapement = 0;
	font.Orientation = 0;
	font.Height = -point.Y;
	font.CharSet = 0;
	font.OutPrecision = 0;
	font.Weight = (style & 1) != 0 ? 700 : 0;
	font.ClipPrecision = 0;
	font.Underline = static_cast<unsigned char>((style >> 2) & 1);
	font.StrikeOut = static_cast<unsigned char>((style >> 3) & 1);
	font.Italic = static_cast<unsigned char>((style >> 1) & 1);
	font.Quality = 0;
	font.PitchAndFamily = 0;
	if constexpr (Fixes::Enabled) {
		// FIX FontFaceBound: the executable copies the whole name into
		// the 32 bytes of lfFaceName, which end its stack frame (a name of
		// 32 characters or more overwrites the return address); this
		// stops at 31 characters.
		std::strncpy(font.FaceName, name, sizeof(font.FaceName) - 1);
		font.FaceName[sizeof(font.FaceName) - 1] = 0;
	} else {
		Copy_Name(request, offsetof(Platform::LogFont, FaceName), name);
	}
	void * made = Platform::Create_Font_Indirect(&font); // 0x7E1060
	if (width != 0) {
		void * const before = Platform::Select_Object(dc, made); // 0x7E105C
		Platform::TextMetric metrics;
		Platform::Get_Text_Metrics(dc, &metrics);                 // 0x7E1064
		Platform::Delete_Object(Platform::Select_Object(dc, before)); // 0x7E10AC
		// fild, fabs, fimul AveCharWidth, fild, fabs, fdivp, fadd 0.5
		// (0x7E1738), _ftol: chopped at each step.
		double const across = std::fabs(static_cast<double>(point.X));
		double const down = std::fabs(static_cast<double>(point.Y));
		double const wide = FPU::Chop_Divide(FPU::Chop_Multiply(across, metrics.AveCharWidth), down);
		font.Width = FPU::Ftol(FPU::Chop_Add(wide, 0.5)); // 0x7C5F00
		made = Platform::Create_Font_Indirect(&font);
	}
	Platform::Restore_DC(dc, -1); // 0x7E108C
	return made;
}
