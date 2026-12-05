// A movie's subtitles (see movie/moviesubtitles.h), wave 16v.

#include "movie/moviesubtitles.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "file/filestraw.h"
#include "graphics/surface.h"
#include "platform/wcsicmp.h"
#include "runtime/fixes.h"
#include "runtime/straw.h"
#include "text/strtrim.h"

#include <cstddef>
#include <cstring>
#include <new>

namespace {

// The C runtime's wide string functions (ledger/library.tsv) on the game's
// 16-bit units.

// wcslen (0x7CA405).
std::size_t WideLength(WideChar const * text)
{
	std::size_t length = 0;
	while (text[length] != 0) {
		++length;
	}
	return length;
}

// wcscpy (0x7CA489).
void WideCopy(WideChar * to, WideChar const * from)
{
	while ((*to++ = *from++) != 0) {
	}
}

// wcsncpy (0x7CA422): up to `count` units, the rest of them zeros.
void WideCopyN(WideChar * to, WideChar const * from, std::size_t count)
{
	std::size_t i = 0;
	for (; i < count && from[i] != 0; ++i) {
		to[i] = from[i];
	}
	for (; i < count; ++i) {
		to[i] = 0;
	}
}

// wcschr (0x7CA8C6): the first `unit` (the terminator itself for 0), or
// null.
WideChar * WideFind(WideChar * text, WideChar unit)
{
	for (;; ++text) {
		if (*text == unit) {
			return text;
		}
		if (*text == 0) {
			return nullptr;
		}
	}
}

// wcspbrk (0x7CC409): the first unit that is one of `set`, or null.
WideChar * WideBreak(WideChar * text, WideChar const * set)
{
	for (; *text != 0; ++text) {
		for (WideChar const * s = set; *s != 0; ++s) {
			if (*s == *text) {
				return text;
			}
		}
	}
	return nullptr;
}

// _wcsnicmp (0x7DDE80): the first `count` units compared ignoring ASCII
// case (the runtime's fast path), like Platform_Wcsicmp.
int WideCompareNoCaseN(WideChar const * left, WideChar const * right, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		int a = left[i];
		int b = right[i];
		if (a >= 'A' && a <= 'Z') {
			a += 'a' - 'A';
		}
		if (b >= 'A' && b <= 'Z') {
			b += 'a' - 'A';
		}
		if (a != b) {
			return a - b;
		}
		if (a == 0) {
			return 0;
		}
	}
	return 0;
}

// The white space wcstol and wcstoul skip (iswspace in the C locale).
bool IsWideSpace(WideChar unit)
{
	return unit == ' ' || (unit >= 0x09 && unit <= 0x0D);
}

int DigitValue(WideChar unit)
{
	if (unit >= '0' && unit <= '9') {
		return unit - '0';
	}
	if (unit >= 'a' && unit <= 'z') {
		return unit - 'a' + 10;
	}
	if (unit >= 'A' && unit <= 'Z') {
		return unit - 'A' + 10;
	}
	return 99;
}

// wcstoxl (0x7CB9CF) behind wcstol (0x7CB9B8, `isUnsigned` false) and
// wcstoul (0x7CBB76, true): white space, a sign, then digits of `base`
// (0: "0x" hexadecimal, a leading 0 octal, else decimal; 16 also takes
// the "0x"). No digit: 0. An overflowing value saturates (0xFFFFFFFF for
// wcstoul; 0x7FFFFFFF or 0x80000000 for wcstol, also when the value is
// past the signed range); a '-' negates wcstoul's answer.
unsigned WideToNumber(WideChar const * text, int base, bool isUnsigned)
{
	WideChar const * at = text;
	while (IsWideSpace(*at)) {
		++at;
	}
	bool negative = false;
	if (*at == '-') {
		negative = true;
		++at;
	} else if (*at == '+') {
		++at;
	}
	if (base == 0) {
		if (*at != '0') {
			base = 10;
		} else if (at[1] == 'x' || at[1] == 'X') {
			base = 16;
		} else {
			base = 8;
		}
	}
	if (base == 16 && at[0] == '0' && (at[1] == 'x' || at[1] == 'X')) {
		at += 2;
	}
	unsigned value = 0;
	bool overflow = false;
	bool digits = false;
	unsigned const limit = 0xFFFFFFFFu / static_cast<unsigned>(base);
	for (;; ++at) {
		int const digit = DigitValue(*at);
		if (digit >= base) {
			break;
		}
		digits = true;
		if (value < limit || (value == limit && static_cast<unsigned>(digit) <= 0xFFFFFFFFu % static_cast<unsigned>(base))) {
			value = value * static_cast<unsigned>(base) + static_cast<unsigned>(digit);
		} else {
			overflow = true;
		}
	}
	if (!digits) {
		return 0;
	}
	if (!isUnsigned && (overflow || (negative && value > 0x80000000u) || (!negative && value > 0x7FFFFFFFu))) {
		return negative ? 0x80000000u : 0x7FFFFFFFu;
	}
	if (overflow) {
		return 0xFFFFFFFFu;
	}
	return negative ? 0u - value : value;
}

// _splitpath (0x7CB673) for the file name alone: what follows the drive
// ("X:") and the last '\\' or '/', up to the last '.' after them, at most
// 255 characters (_MAX_FNAME).
void FileNameOf(char const * path, char * name)
{
	if (path[0] != 0 && path[1] == ':') {
		path += 2;
	}
	char const * start = path;
	char const * dot = nullptr;
	for (char const * p = path; *p != 0; ++p) {
		if (*p == '/' || *p == '\\') {
			start = p + 1;
		} else if (*p == '.') {
			dot = p;
		}
	}
	char const * end = (dot != nullptr && dot >= start) ? dot : start + std::strlen(start);
	std::size_t length = static_cast<std::size_t>(end - start);
	if (length > 255) {
		length = 255;
	}
	std::memcpy(name, start, length);
	name[length] = 0;
}

// mbstowcs (0x7CC2AC) in the C locale: each byte becomes one unit, at most
// `count` of them, the terminator among them when it fits.
void NarrowToWide(WideChar * to, char const * from, std::size_t count)
{
	for (std::size_t i = 0; i < count; ++i) {
		to[i] = static_cast<unsigned char>(from[i]);
		if (from[i] == 0) {
			return;
		}
	}
}

// The executable's shared empty wide string (0x887734).
WideChar EmptyText[1] = {0};

// The subtitle file (0x842194).
char const SubtitleFile[] = "subtitlemd.txt";

} // namespace

// ParseLine's readers for Duration, Color and Text, __fastcall like the
// others.

// The duration, kept when it reads as 0.
// gamemd 0x6CA680 SubtitleParser::ReadDuration(wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadDuration(WideChar * value, SubTitle * line)
{
	unsigned const duration = SubtitleParser::ParseTime(value);
	if (duration != 0) {
		line->Duration = duration;
	}
}

// "r:g:b", each by wcstoul in base 10 (only each answer's low byte kept,
// as SetColor reads). Each ':' found (wcschr 0x7CA8C6) is cut, unchecked:
// a value without its two ':' writes the terminator through the null
// answer (a fault).
// gamemd 0x6CA730 SubtitleParser::ReadColor(wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadColor(WideChar * value, SubTitle * line)
{
	if constexpr (!Fixes::Enabled) {
		WideChar * const first = WideFind(value, ':');
		*first = 0;
		unsigned const red = WideToNumber(value, 10, true); // 0x7CBB76
		WideChar * const green = first + 1;
		WideChar * const second = WideFind(green, ':');
		*second = 0;
		unsigned const greenValue = WideToNumber(green, 10, true);
		unsigned const blueValue = WideToNumber(second + 1, 10, true);
		line->SetColor(static_cast<int>(red), static_cast<int>(greenValue), static_cast<int>(blueValue)); // 0x6C9940
		return;
	}
	// FIX SubtitleColorColons (see ParseLine 0x6CA310): the parts missing
	// are read as 0.
	WideChar * const first = WideFind(value, ':');
	WideChar * green = EmptyText;
	if (first != nullptr) {
		*first = 0;
		green = first + 1;
	}
	unsigned const red = WideToNumber(value, 10, true);
	WideChar * blue = EmptyText;
	if (first != nullptr) {
		WideChar * const second = WideFind(green, ':');
		if (second != nullptr) {
			*second = 0;
			blue = second + 1;
		}
	}
	unsigned const greenValue = WideToNumber(green, 10, true);
	unsigned const blueValue = WideToNumber(blue, 10, true);
	line->SetColor(static_cast<int>(red), static_cast<int>(greenValue), static_cast<int>(blueValue)); // 0x6C9940
}

// The text, copied (SetText).
// gamemd 0x6CA7B0 SubtitleParser::ReadText(wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadText(WideChar * value, SubTitle * line)
{
	line->SetText(value); // 0x6C9960
}

namespace {

// ParseLine's table of keys (0x8421A8).
struct LineReader
{
	WideChar const * Name;
	void (*Read)(WideChar * value, SubTitle * line);
};

LineReader const LineReaders[] = {
	{u"Time", &SubtitleParser::ReadTime},         // 0x6CA670
	{u"Duration", &SubtitleParser::ReadDuration},                 // 0x6CA680
	{u"Position", &SubtitleParser::ReadPosition}, // 0x6CA6A0
	{u"Color", &SubtitleParser::ReadColor},                       // 0x6CA730
	{u"Text", &SubtitleParser::ReadText},                         // 0x6CA7B0
};

// ReadPosition's table of places (0x8421D8).
struct PlaceName
{
	WideChar const * Name;
	int Align;
};

PlaceName const PlaceNames[] = {
	{u"Left", SubTitle::Left},
	{u"Right", SubTitle::Right},
	{u"Center", SubTitle::Center},
};

// The line number one higher, in the two units after the line (see
// SubtitleParser::Line).
void CountLine(SubtitleParser & parser)
{
	unsigned const number = static_cast<unsigned>(parser.LineNumber()) + 1;
	parser.Line[SubtitleParser::LineLength] = static_cast<WideChar>(number & 0xFFFF);
	parser.Line[SubtitleParser::LineLength + 1] = static_cast<WideChar>(number >> 16);
}

} // namespace

// --- SubTitle ----------------------------------------------------------------

// gamemd 0x6C9900 SubTitle::SubTitle()
SubTitle::SubTitle() = default;

// gamemd 0x6C9930 SubTitle::~SubTitle()
SubTitle::~SubTitle()
{
	if (Text != nullptr) {
		::operator delete(Text); // 0x7C8B3D
	}
}

// gamemd 0x6C9940 SubTitle::SetColor(int, int, int) (?)
void SubTitle::SetColor(int red, int green, int blue)
{
	Color = ((static_cast<unsigned>(red) & 0xFF) << 16) | ((static_cast<unsigned>(green) & 0xFF) << 8)
		| (static_cast<unsigned>(blue) & 0xFF);
}

// gamemd 0x6C9960 SubTitle::SetText(const wchar_t *) (?)
void SubTitle::SetText(WideChar const * text)
{
	if (Text != nullptr) {
		::operator delete(Text); // 0x7C8B3D
		Text = nullptr;
	}
	if (text != nullptr) {
		Text = static_cast<WideChar *>(::operator new((WideLength(text) + 1) * sizeof(WideChar), std::nothrow)); // 0x7C8E17
		if (Text != nullptr) {
			WideCopy(Text, text);
		}
	}
}

// --- MovieSubtitles ----------------------------------------------------------

// gamemd 0x6C99D0 MovieSubtitles::Load(const char *) (?)
MovieSubtitles * MovieSubtitles::Load(char const * name)
{
	if (name == nullptr || name[0] == 0) {
		return nullptr;
	}
	// The constructor in line (inlined: 0x6C9AC0), Previous zeroed here.
	MovieSubtitles * const subtitles = new (std::nothrow) MovieSubtitles; // 0x7C8E17, 0x34 bytes
	if (subtitles == nullptr) {
		return nullptr;
	}
	char file[256];
	FileNameOf(name, file); // _splitpath 0x7CB673
	if (subtitles->LoadFile(file)) {
		// XSurface's and BSurface's constructors in line: 640 x 255, two
		// bytes a pixel (a buffer of 0x4FB00 bytes, 0x43AD00), then Fill
		// (slot 6) with 0.
		BSurface * const picture = new (std::nothrow) BSurface(0x280, 0xFF); // 0x7C8E17, 0x20 bytes
		if (picture != nullptr) {
			picture->Fill(0);
			subtitles->Picture = picture;
		}
	}
	return subtitles;
}

// gamemd 0x6C9AE0 MovieSubtitles::Free() (?)
void MovieSubtitles::Free()
{
	if (Lines != nullptr) {
		for (int i = 0; i < Lines->Count; ++i) {
			SubTitle * const line = Lines->Items[i];
			if (line != nullptr) {
				delete line; // 0x6C9930, 0x7C8B3D
			}
		}
		delete Lines; // slot 0 (deleting)
	}
	if (Picture != nullptr) {
		delete Picture; // slot 0 (deleting)
	}
}

// gamemd 0x6C9B40 MovieSubtitles::LoadFile(const char *) (?)
bool MovieSubtitles::LoadFile(char const * name)
{
	if (name == nullptr || name[0] == 0) {
		return false;
	}
	CCFileClass file(SubtitleFile); // 0x4739F0; destroyed in line (0x43AE50, 0x431B80)
	if (!file.Exists(false)) {      // 0x473C50
		return false;
	}
	FileStraw straw(&file);           // in line; destroyed by 0x7BA590
	SubtitleParser parser(&straw);    // 0x6C9EC0; its destructor 0x6C9F00 does nothing
	Lines = parser.FindMovie(name);   // 0x6C9F10
	return Lines != nullptr;
}

// gamemd 0x6C9C60 MovieSubtitles::Update(unsigned) (?)
bool MovieSubtitles::Update(unsigned time)
{
	if (Lines == nullptr) {
		return false;
	}
	bool changed = false;
	while (NextLine < Lines->Count) {
		SubTitle * const line = Lines->Items[NextLine];
		if (line->Time > time) {
			break;
		}
		CurrentLine = line;
		++NextLine;
		if (Callback != nullptr) {
			Callback(line);
		} else {
			DrawLine(line); // 0x6C9D40
			changed = true;
		}
	}
	if (CurrentLine != nullptr && time >= CurrentLine->Time + CurrentLine->Duration) {
		CurrentLine = nullptr;
		if (Callback == nullptr && Picture != nullptr) {
			Picture->FillRect(Drawn, 0); // slot 5
			changed = true;
			Previous = Drawn;
			Drawn = RectangleStruct{0, 0, 0, 0};
		}
	}
	return changed;
}

// gamemd 0x6C9D20 MovieSubtitles::Rewind() (?)
void MovieSubtitles::Rewind()
{
	NextLine = 0;
	CurrentLine = nullptr;
}

// gamemd 0x6C9D30 MovieSubtitles::SetCallback(void *) (?)
void MovieSubtitles::SetCallback(SubtitleCallback callback)
{
	Callback = callback;
}

// gamemd 0x6C9D40 MovieSubtitles::DrawLine(const SubTitle *) (?)
void MovieSubtitles::DrawLine(SubTitle const * line)
{
	if (Picture == nullptr) {
		return;
	}
	Picture->FillRect(Drawn, 0); // slot 5
	BitFont * const font = BitFont::Instance; // 0x89C4D0, used unchecked
	if constexpr (Fixes::Enabled) {
		// FIX SubtitleDrawNoFont: the executable calls the font's methods
		// through a null BitFont::Instance (a fault); this draws nothing
		// more (Drawn and Previous stay).
		if (font == nullptr) {
			return;
		}
	}
	// The colour packed for the display (Drawing's shifts, 0x8A0DD0 ..
	// 0x8A0DE4); x86 shifts count modulo 32.
	unsigned const color = line->Color;
	unsigned const red = (color >> 16) & 0xFF;
	unsigned const green = (color >> 8) & 0xFF;
	unsigned const blue = color & 0xFF;
	unsigned const packed = ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| ((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31))
		| ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31));
	font->SetColor(static_cast<unsigned short>(packed)); // 0x433C70

	int const width = Picture->GetWidth();   // slot 31
	int const height = Picture->GetHeight(); // slot 32
	LTRBStruct const bounds{0, 0, width, height};
	font->SetBounds(&bounds); // 0x433CA0
	int textWidth = 0;
	int textHeight = 0;
	font->GetTextDimension(line->Text, &textWidth, &textHeight, width); // 0x433CF0
	int const y = (line->Row - 1) * font->LineHeight; // +0x1C
	int x = 0;
	if (line->Align == SubTitle::Center) {
		x = (width - textWidth) / 2;
	} else if (line->Align == SubTitle::Right) {
		x = width - textWidth;
	}
	BitText::Instance.DrawText(font, Picture, line->Text, x, y, width, height, 0, 0, 0); // 0x89C4B8; 0x434CD0
	Previous = Drawn;
	Drawn = RectangleStruct{x, y, textWidth, textHeight};
}

// --- SubtitleParser ----------------------------------------------------------

// gamemd 0x6C9EC0 SubtitleParser::SubtitleParser(Straw *) (?)
SubtitleParser::SubtitleParser(Straw * input)
	: Input(input)
{
	// The line number (+0x804) is set to 0; Line's units are value-
	// initialized here (the original leaves them).
	WideChar mark = 0;
	input->Get(&mark, 2); // slot 2
	if (mark != 0xFEFF) {
		// "not unicode" logged (0x84226C, dropped).
	}
}

int SubtitleParser::LineNumber() const
{
	return static_cast<int>(static_cast<unsigned>(Line[LineLength]) | (static_cast<unsigned>(Line[LineLength + 1]) << 16));
}

// gamemd 0x6CA940 SubtitleParser::ReadLine(Straw *, wchar_t *, int) (?)
bool SubtitleParser::ReadLine(Straw * input, WideChar * buffer, int max)
{
	int count = 0;
	buffer[0] = 0;
	if (max > 0) {
		do {
			WideChar unit = 0;
			if (input->Get(&unit, 2) != 2) { // slot 2
				buffer[count] = 0;
				return true;
			}
			if (unit == '\n') {
				break;
			}
			if (unit != '\r') {
				buffer[count] = unit;
				++count;
			}
		} while (count < max);
	}
	buffer[count] = 0;
	return false;
}

// gamemd 0x6C9F10 SubtitleParser::FindMovie(const char *) (?)
DynamicVectorClass<SubTitle *> * SubtitleParser::FindMovie(char const * name)
{
	if (!FindEntry(name)) { // inlined: 0x6CA1E0
		return nullptr;
	}
	// VectorClass(0, 0) (0x6CABA0), the DynamicVectorClass vtable, a growth
	// of 10 and no items: DynamicVectorClass's constructor in line.
	auto * const lines = new (std::nothrow) DynamicVectorClass<SubTitle *>(0, nullptr); // 0x7C8E17, 0x18 bytes
	if (lines == nullptr) {
		return nullptr;
	}

	// Its lines. ReadLine's body is in line here.
	for (;;) {
		bool const end = ReadLine(Input, Line, LineLength);
		CountLine(*this);
		WideChar * text = Line;
		wcstrim(text);
		bool done = false;
		std::size_t const length = WideLength(text);
		if (length != 0 && text[0] != ';') {
			if (text[0] == '<' && text[length - 1] == '>') {
				++text;
				text[WideLength(text) - 1] = 0;
				wcstrim(text);
				if (WideLength(text) != 0) {
					SubTitle * const line = new (std::nothrow) SubTitle; // 0x7C8E17, 0x6C9900
					if (line == nullptr) {
						// "***** Failed to create SubTitle!" logged
						// (0x842304, dropped); the entry ends.
						done = true;
					} else if (ParseLine(text, line)) { // 0x6CA310
						// AddItem in line. Quirk kept: when the vector
						// cannot grow the line is lost (not freed).
						lines->AddItem(line);
					} else {
						delete line; // 0x6C9930, 0x7C8B3D
					}
				}
			} else if (WideCompareNoCaseN(text, u"EndMovie", 8) == 0) { // 0x842328
				done = true;
			}
		}
		// The read's end flag is not looked at (the executable reads the
		// line in line and keeps no flag): an entry without EndMovie reads
		// empty lines on forever.
		if (done) {
			break;
		}
		if constexpr (Fixes::Enabled) {
			// FIX SubtitleEntryNoEnd: the executable reads on forever at the
			// end of the input when the entry has no EndMovie (the game
			// hangs); this ends the entry there.
			if (end) {
				break;
			}
		}
	}
	if (lines->Count == 0) {
		delete lines; // slot 0 (deleting)
		return nullptr;
	}
	return lines;
}

// gamemd 0x6CA310 SubtitleParser::ParseLine(wchar_t *, SubTitle *) (?)
bool SubtitleParser::ParseLine(WideChar * text, SubTitle * line)
{
	// FIX SubtitleColorColons: the executable's Color reader (0x6CA730)
	// writes the terminator through wcschr's null answer for a value
	// without its two ':' (a fault); this reads the missing parts as 0.
	WideChar * key = text;
	WideChar * equals = WideFind(key, '=');
	for (;;) {
		if (equals == nullptr) {
			// "Error on line %d: syntax error" logged (0x8423B8, dropped).
			return false;
		}
		*equals = 0;
		wcstrim(key);
		WideChar * value = equals + 1;
		wcstrim(value);
		WideChar * rest;
		if (*value == '"') {
			++value;
			WideChar * const quote = WideFind(value, '"');
			if (quote == nullptr) {
				// "Error on line %d: mismatched quotes" logged (0x842390,
				// dropped).
				return false;
			}
			*quote = 0;
			rest = quote + 1;
			wcstrim(rest);
			if (*rest == ',') {
				++rest;
			}
		} else {
			WideChar * const separator = WideBreak(value, u", "); // 0x8423D8
			if (separator == nullptr) {
				rest = EmptyText; // 0x887734
			} else {
				*separator = 0;
				rest = separator + 1;
			}
		}
		if (WideLength(key) == 0) {
			// "Error on line %d: missing token" logged (0x84236C, dropped).
			return false;
		}
		ReadPair(key, value, line); // inlined: 0x6CA4A0
		wcstrim(rest);
		if (WideLength(rest) == 0) {
			return true;
		}
		equals = WideFind(rest, '=');
		key = rest;
	}
}

// gamemd 0x6CA5A0 SubtitleParser::ParseTime(const wchar_t *) (?)
unsigned SubtitleParser::ParseTime(WideChar const * text)
{
	WideChar copy[12];
	WideCopyN(copy, text, 12); // 0x7CA422
	copy[11] = 0;
	// Each ':' cut and the part before it read (wcstoul, base 10), the
	// three ':' unchecked: a time with fewer writes the terminator through
	// wcschr's null answer (a fault).
	if constexpr (!Fixes::Enabled) {
		WideChar * const first = WideFind(copy, ':'); // 0x7CA8C6
		*first = 0;
		unsigned const hours = WideToNumber(copy, 10, true); // 0x7CBB76
		WideChar * const second = WideFind(first + 1, ':');
		*second = 0;
		unsigned const minutes = WideToNumber(first + 1, 10, true);
		WideChar * const third = WideFind(second + 1, ':');
		*third = 0;
		unsigned const seconds = WideToNumber(second + 1, 10, true);
		unsigned const hundredths = WideToNumber(third + 1, 10, true);
		return ((hours * 60 + minutes) * 60 + seconds) * 60 + hundredths * 60 / 100;
	}
	// FIX SubtitleTimeColons: the executable writes the terminator through
	// wcschr's null answer for a time with fewer than three ':' (a fault);
	// this reads the missing parts as 0.
	unsigned parts[4] = {0, 0, 0, 0};
	WideChar * at = copy;
	for (int i = 0; i < 4 && at != nullptr; ++i) {
		WideChar * next = nullptr;
		if (i < 3) {
			WideChar * const colon = WideFind(at, ':');
			if (colon != nullptr) {
				*colon = 0;
				next = colon + 1;
			}
		}
		parts[i] = WideToNumber(at, 10, true);
		at = next;
	}
	return ((parts[0] * 60 + parts[1]) * 60 + parts[2]) * 60 + parts[3] * 60 / 100;
}

// gamemd 0x6CA670 SubtitleParser::ReadTime(wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadTime(WideChar * value, SubTitle * line)
{
	line->Time = ParseTime(value); // 0x6CA5A0
}

// gamemd 0x6CA6A0 SubtitleParser::ReadPosition(wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadPosition(WideChar * value, SubTitle * line)
{
	WideChar * const colon = WideFind(value, ':');
	if (colon != nullptr) {
		*colon = 0;
		line->Row = static_cast<int>(WideToNumber(value, 0, false)); // wcstol 0x7CB9B8
		value = colon + 1;
	}
	for (PlaceName const & place : PlaceNames) {
		if (Platform_Wcsicmp(value, place.Name) == 0) {
			line->Align = place.Align;
			return;
		}
	}
	line->Align = SubTitle::Center;
}

// The vectors of lines (each a template body of runtime/vectorclass.h).
// gamemd 0x6CABA0 VectorClass<SubTitle *>::VectorClass(int, SubTitle * *)
template VectorClass<SubTitle *>::VectorClass(int, SubTitle * *);
// gamemd 0x6CAB50 VectorClass<SubTitle *>::~VectorClass() (deleting)
// gamemd 0x6CA9C0 DynamicVectorClass<SubTitle *>::~DynamicVectorClass() (deleting)
template VectorClass<SubTitle *>::~VectorClass();
// gamemd 0x6CA820 VectorClass<SubTitle *>::operator==(VectorClass<SubTitle *> const &) const
template bool VectorClass<SubTitle *>::operator==(VectorClass<SubTitle *> const &) const;
// gamemd 0x6CAA10 VectorClass<SubTitle *>::SetCapacity(int, SubTitle * *)
template bool VectorClass<SubTitle *>::SetCapacity(int, SubTitle * *);
// gamemd 0x6CA860 DynamicVectorClass<SubTitle *>::SetCapacity(int, SubTitle * *)
template bool DynamicVectorClass<SubTitle *>::SetCapacity(int, SubTitle * *);
// gamemd 0x6CAAC0 VectorClass<SubTitle *>::Clear()
template void VectorClass<SubTitle *>::Clear();
// gamemd 0x6CA7C0 DynamicVectorClass<SubTitle *>::Clear()
template void DynamicVectorClass<SubTitle *>::Clear();
// gamemd 0x6CAAF0 VectorClass<SubTitle *>::FindItemIndex(SubTitle * const &) const
template int VectorClass<SubTitle *>::FindItemIndex(SubTitle * const &) const;
// gamemd 0x6CA910 DynamicVectorClass<SubTitle *>::FindItemIndex(SubTitle * const &) const
template int DynamicVectorClass<SubTitle *>::FindItemIndex(SubTitle * const &) const;
// gamemd 0x6CAB30 VectorClass<SubTitle *>::GetItemIndex(SubTitle * const *) const
// gamemd 0x6CA7F0 VectorClass<SubTitle *>::GetItemIndex(SubTitle * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SubTitle *>::GetItemIndex(SubTitle * const *) const;
// gamemd 0x6CA810 VectorClass<SubTitle *>::GetItem(int) const
template SubTitle * VectorClass<SubTitle *>::GetItem(int) const;

// gamemd 0x6CA1E0 SubtitleParser::FindEntry(char const *) (?)
bool SubtitleParser::FindEntry(char const * name)
{
	// mbstowcs (0x7CC2AC) into the 0x20 units on the stack: a name of 32
	// characters or more is left unterminated and compared on past them.
	WideChar wideAt[0x21];
	WideChar * const wide = wideAt;
	if constexpr (Fixes::Enabled) {
		// FIX SubtitleMovieNameBound: the executable's 0x20 units hold no
		// terminator for a name of 32 characters or more, which is compared
		// on into the stack (garbage C++ cannot reproduce); this has one
		// more unit, zeroed, so the first 32 are compared.
		std::memset(wideAt, 0, sizeof(wideAt));
	}
	NarrowToWide(wide, name, 0x20);

	// The entry's first line.
	for (;;) {
		bool const end = ReadLine(Input, Line, LineLength); // in line
		CountLine(*this);
		WideChar * text = Line;
		wcstrim(text); // 0x727D60 (answers its argument)
		if (WideLength(text) == 0 || text[0] == ';') {
			if (end) {
				return false;
			}
			continue;
		}
		// Not a BeginMovie line, or without a name, or another movie's:
		// read on (without looking at the end; the next read finds it).
		if (WideCompareNoCaseN(text, u"BeginMovie", 10) != 0) { // 0x842354; 0x7DDE80
			continue;
		}
		WideChar * const named = WideFind(text, ' ');
		if (named == nullptr) {
			continue;
		}
		wcstrim(named);
		if (Platform_Wcsicmp(named, wide) != 0) { // 0x7DD0F8
			continue;
		}
		// "Found movie entry %s" logged (0x84233C, dropped).
		return true;
	}
}

// gamemd 0x6CA4A0 SubtitleParser::ReadPair(wchar_t const *, wchar_t *, SubTitle *) (?)
void SubtitleParser::ReadPair(WideChar const * key, WideChar * value, SubTitle * line)
{
	if (key == nullptr) {
		return;
	}
	// The table (0x8421A8) ends with a null name; its first is tested too.
	for (LineReader const & reader : LineReaders) {
		if (Platform_Wcsicmp(reader.Name, key) == 0) { // 0x7DD0F8
			reader.Read(value, line);
			return;
		}
	}
}

// gamemd 0x6CA4F0 SubtitleParser::NextText() (?)
WideChar * SubtitleParser::NextText()
{
	for (;;) {
		bool const end = ReadLine(Input, Line, LineLength); // in line
		CountLine(*this);
		WideChar * text = Line;
		wcstrim(text); // 0x727D60
		if (WideLength(text) != 0 && text[0] != ';') { // 0x7CA405
			return text;
		}
		if (end) {
			return nullptr;
		}
	}
}
