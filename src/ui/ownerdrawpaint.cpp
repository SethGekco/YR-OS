#include "ui/ownerdraw.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/wstring.h"

#include <cstddef>
#include <cstring>
#include <string>
#include <new>

namespace OwnerDraw {

unsigned short ColorShiftRed = 0;   // 0xAC48B8
unsigned short ColorShiftGreen = 0; // 0xAC48BA
unsigned short ColorShiftBlue = 0;  // 0xAC48BC
int BlendAlpha = 0;                 // 0xB78834
int BlendInverse = 0;               // 0xB78838
unsigned DefaultBorderColor = 0;    // 0xAC4624
unsigned BevelLightColor = 0;       // 0xAC1B98
unsigned BevelShadowColor = 0;      // 0xAC1B94
TooltipBlitStateStruct TooltipBlitState = {}; // 0xAC1CB8
ConvertClass * CloseButtonConvert = nullptr;  // 0xB0FB78
ConvertClass * SideButtonConvert = nullptr;   // 0xB0FBE8
ConvertClass * YuriFlagConvert = nullptr;     // 0xB0FC08
int IMEResult = 0;                            // 0xB73570
unsigned PrimaryTextColor = 0;                // 0xAC18A4
unsigned TooltipBackgroundColor = 0;          // 0xAC48B0

} // namespace OwnerDraw

namespace {

// A COLORREF (0x00BBGGRR) as a pixel, as each body inlines it: red, green
// and blue each shifted right and then left by the Drawing shifts (the
// count taken modulo 32, as the x86 shifts take it).
unsigned PixelOf(unsigned colorRef)
{
	unsigned const red = colorRef & 0xFF;
	unsigned const green = (colorRef >> 8) & 0xFF;
	unsigned const blue = (colorRef >> 16) & 0xFF;
	return ((blue >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))
		| ((green >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))
		| ((red >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));
}

unsigned short Read16(unsigned char const * at)
{
	unsigned short value;
	std::memcpy(&value, at, 2);
	return value;
}

void Write16(unsigned char * at, unsigned short value)
{
	std::memcpy(at, &value, 2);
}

// `color` blended into `pixel` at `alpha` out of 255, channel by channel
// through the masks (the blending bodies inline it). The red and green
// sums are cut to their masks; the blue one is not (it cannot leave its
// bits). The executable cuts the red one with the 32-bit word that holds
// the red and the green masks; the sum is below 0x10000, so only the red
// mask counts.
unsigned short Blend(unsigned short color, unsigned short pixel, unsigned alpha, unsigned inverse)
{
	unsigned const red = OwnerDraw::ColorShiftRed;
	unsigned const green = OwnerDraw::ColorShiftGreen;
	unsigned const blue = OwnerDraw::ColorShiftBlue;
	unsigned const r = (((red & color) * alpha + (red & pixel) * inverse) >> 8) & red;
	unsigned const g = (((color & green) * alpha + (pixel & green) * inverse) >> 8) & green;
	unsigned const b = ((blue & color) * alpha + (blue & pixel) * inverse) >> 8;
	return static_cast<unsigned short>(r | g | b);
}

// The pixels per row of a locked surface: its pitch halved toward zero
// (cdq; sub; sar 1).
int WordsPerRow(Surface * surface)
{
	return surface->GetPitch() / 2; // slot 29
}

} // namespace

// gamemd 0x61F190 InitUIColorShifts()
void InitUIColorShifts()
{
	using namespace OwnerDraw;
	ColorShiftRed = 0xFF;
	ColorShiftRed = static_cast<unsigned short>(ColorShiftRed >> (Drawing::GetRedShiftRight() & 31)); // 0x4BBC40
	ColorShiftRed = static_cast<unsigned short>(ColorShiftRed << (Drawing::GetRedShiftLeft() & 31));  // 0x4BBC30
	ColorShiftGreen = 0xFF;
	ColorShiftGreen = static_cast<unsigned short>(ColorShiftGreen >> (Drawing::GetGreenShiftRight() & 31)); // 0x4BBC60
	ColorShiftGreen = static_cast<unsigned short>(ColorShiftGreen << (Drawing::GetGreenShiftLeft() & 31));  // 0x4BBC50
	ColorShiftBlue = 0xFF;
	ColorShiftBlue = static_cast<unsigned short>(ColorShiftBlue >> (Drawing::GetBlueShiftRight() & 31)); // 0x4BBC80
	ColorShiftBlue = static_cast<unsigned short>(ColorShiftBlue << (Drawing::GetBlueShiftLeft() & 31));  // 0x4BBC70
}

// gamemd 0x72B050 OwnerDraw::GetCloseButtonConvert()
ConvertClass * OwnerDraw::GetCloseButtonConvert()
{
	return CloseButtonConvert;
}

// gamemd 0x72F4B0 OwnerDraw::GetSideButtonConvert()
ConvertClass * OwnerDraw::GetSideButtonConvert()
{
	return SideButtonConvert;
}

// gamemd 0x72F4D0 OwnerDraw::GetYuriFlagConvert() (?)
ConvertClass * OwnerDraw::GetYuriFlagConvert()
{
	return YuriFlagConvert;
}

// gamemd 0x778120 OwnerDraw::GetIMEResult()
int OwnerDraw::GetIMEResult()
{
	return IMEResult;
}

// gamemd 0x6219D0 OwnerDraw::DimBands(RectangleStruct const*, Surface*, int, int) (?)
void OwnerDraw::DimBands(RectangleStruct const * rect, Surface * surface, int left, int top)
{
	unsigned char * const buffer = static_cast<unsigned char *>(surface->Lock(0, 0)); // slot 23
	if (buffer == nullptr) {
		return;
	}
	int const words = WordsPerRow(surface);
	// Each channel's mask shifted down by one and cut to the mask (the
	// blue one is not cut); a halved pixel keeps those bits.
	auto const dim = [](unsigned char * at) {
		unsigned const green = ColorShiftGreen;
		unsigned const red = ColorShiftRed;
		unsigned const blue = ColorShiftBlue;
		unsigned const mask = ((green >> 1) & green) | ((red >> 1) & red) | (blue >> 1);
		Write16(at, static_cast<unsigned short>((Read16(at) >> 1) & mask));
	};
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) {
		for (int x = rect->X; x < rect->X + left; ++x) {
			dim(buffer + (y * words + x) * 2);
		}
	}
	for (int y = rect->Y; y < rect->Y + top; ++y) {
		for (int x = rect->X + left; x < rect->X + rect->Width; ++x) {
			dim(buffer + (y * words + x) * 2);
		}
	}
	surface->Unlock(); // slot 24
}

// gamemd 0x621B80 OwnerDraw::BlendRect(RectangleStruct const*, Surface*, unsigned short, int) (?)
void OwnerDraw::BlendRect(RectangleStruct const * rect, Surface * surface, unsigned short color, int alpha)
{
	unsigned char * const buffer = static_cast<unsigned char *>(surface->Lock(0, 0)); // slot 23
	if (buffer == nullptr) {
		return;
	}
	int const words = WordsPerRow(surface);
	unsigned const weight = static_cast<unsigned>(alpha) & 0xFF;
	unsigned const inverse = 0xFF - weight;
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) {
		for (int x = rect->X; x < rect->X + rect->Width; ++x) {
			unsigned char * const at = buffer + (y * words + x) * 2;
			BlendInverse = static_cast<int>(inverse);
			BlendAlpha = static_cast<int>(weight);
			Write16(at, Blend(color, Read16(at), weight, inverse));
		}
	}
	surface->Unlock(); // slot 24
}

// gamemd 0x6217E0 OwnerDraw::BlendGradientRect(RectangleStruct*, Surface*, unsigned short, int)
void OwnerDraw::BlendGradientRect(RectangleStruct * rect, Surface * surface, unsigned short color, int widthScale)
{
	// imul in 32 bits, then sar 16.
	int count = static_cast<int>(static_cast<unsigned>(widthScale) * static_cast<unsigned>(rect->Width)) >> 16;
	bool blending = true;
	if (count < 0) {
		return;
	}
	if (count == 0) {
		count = 1;
	}
	unsigned char * const buffer = static_cast<unsigned char *>(surface->Lock(0, 0)); // slot 23
	if (buffer == nullptr) {
		return;
	}
	for (int row = 0; row < rect->Height; ++row) {
		int const words = WordsPerRow(surface);
		unsigned char * at = buffer + (words * (rect->Y + row) + rect->X) * 2;
		int const quarter = rect->Height / 4;
		// Quirk: under four rows the quarter is 0 and every row is plain.
		if (row == quarter * 3) {
			blending = true;
		}
		if (row == quarter) {
			blending = false;
		}
		int share = 0xFF;
		for (int n = 0; n < count; ++n, share += 0xFF, at += 2) {
			if (!blending) {
				Write16(at, color);
				continue;
			}
			if constexpr (Fixes::Enabled) {
				// FIX BlendGradientZeroWidth: the executable divides by the
				// rectangle's width (idiv) for a blended pixel and faults on
				// 0; this stops the drawing there.
				if (rect->Width == 0) {
					surface->Unlock();
					return;
				}
			}
			unsigned const weight = static_cast<unsigned>(share / rect->Width) & 0xFF;
			BlendAlpha = static_cast<int>(weight);
			BlendInverse = static_cast<int>(0xFF - weight);
			Write16(at, Blend(color, Read16(at), weight, 0xFF - weight));
		}
	}
	surface->Unlock(); // slot 24
}

// gamemd 0x610B50 OwnerDraw::RestoreTooltipBackground()
bool OwnerDraw::RestoreTooltipBackground()
{
	TooltipBlitStateStruct & state = TooltipBlitState;
	if (state.Active == 0 || state.BackgroundRestored == 1 || state.BackingSurface == nullptr) {
		return false;
	}
	RectangleStruct const to = state.Rect;
	RectangleStruct const from{0, 0, state.Rect.Width, state.Rect.Height};
	DSurface::Primary->CopyFromPart(&to, state.BackingSurface, &from, false, true); // slot 2; 0x887308
	state.BackgroundRestored = 1;
	return true;
}

// gamemd 0x610950 OwnerDraw::DrawTooltip(bool)
bool OwnerDraw::DrawTooltip(bool captureBackground)
{
	TooltipBlitStateStruct & state = TooltipBlitState;
	if (state.Active == 0) { // 0xAC1DCC
		return false;
	}
	if (captureBackground) {
		if (state.BackingSurface != nullptr) {
			delete state.BackingSurface; // slot 0 with 1
		}
		state.BackingSurface = nullptr;
		// The BSurface constructor in line: two bytes a pixel, a buffer of
		// its own (Buffer 0x43AD00).
		state.BackingSurface = new BSurface(state.Rect.Width, state.Rect.Height, 2, nullptr); // 0x7C8E17
		RectangleStruct const to{0, 0, state.Rect.Width, state.Rect.Height};
		state.BackingSurface->CopyFromPart(&to, DSurface::Primary, &state.Rect, false, true); // slot 2
	}
	RectangleStruct rect = state.Rect;
	state.BackgroundRestored = 0; // 0xAC1DD0
	unsigned const fill = TooltipBackgroundColor == 0xFFFFFFFFu ? 0xFFFFFFFFu : PixelOf(TooltipBackgroundColor);
	DSurface::Primary->Lock(0, 0);           // slot 23
	DSurface::Primary->FillRect(rect, fill); // slot 5
	DSurface::Primary->Unlock();             // slot 24
	DimBands(&rect, DSurface::Primary, 8, 4); // 0x6219D0
	WideChar const * const text = state.Text; // 0xAC1CCC
	int length = 0;
	while (text[length] != 0) { // wcslen, 0x7CA405
		++length;
	}
	PrintTextFixedLength(PrimaryTextColor, nullptr, &rect, text, length, 1, 1, DSurface::Primary, 0); // 0x6211D0
	rect.X += 1;
	rect.Y += 1;
	rect.Width -= 2;
	rect.Height -= 2;
	DrawBeveledBorder(DSurface::Primary, &rect, 1, -1); // 0x6208F0
	return true;
}

// gamemd 0x620F60 OwnerDraw::DrawPlainText(Surface *, wchar_t const *, RECT *, BitFont *, COLORREF) (?)
int OwnerDraw::DrawPlainText(Surface * surface, WideChar const * text, LTRBStruct * rect, BitFont * font, unsigned color)
{
	unsigned const pixel = PixelOf(color);
	int const left = rect->Left;
	int const top = rect->Top;
	int const width = rect->Right - left;
	int const height = rect->Bottom - top;
	if (font == nullptr) {
		font = BitFont::Instance; // 0x89C4D0
	}
	font->SetField41(true);                             // 0x433C90
	font->SetBounds(rect);                              // 0x433CA0
	font->SetColor(static_cast<unsigned short>(pixel)); // 0x433C70
	BitText::Instance.DrawText(font, surface, text, left, top, width, height, 0, 0, 0); // 0x434CD0, 0x89C4B8
	return 0;
}

// gamemd 0x621150 OwnerDraw::Notch_Factor(int) (?)
double OwnerDraw::Notch_Factor(int value)
{
	int const marks[3] = {0x2B, 0x80, 0xD5};
	double factor = 1.0f; // 0x7E2AC8
	for (int const mark : marks) {
		int distance;
		if (value > mark - 16 && value <= mark) {
			distance = mark - value;
		} else if (value > mark && value <= mark + 16) {
			distance = value - mark;
		} else {
			continue;
		}
		// fild, fmul 1/16, fmul 0.6f, fadd 0.4f (0x7EF718, 0x7EF714, 0x7EF710)
		factor = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(distance, 0.0625f), 0.6f), 0.4f);
	}
	return factor;
}

// gamemd 0x621040 OwnerDraw::DrawWideText(Surface*, const wchar_t*, RECT*, BitFont*, COLORREF, int, int, int, int, int)
int OwnerDraw::DrawWideText(Surface * surface, WideChar const * text, LTRBStruct * rect, BitFont * font,
	unsigned color, int style, int, int, int backgroundMode, int colorAdjust)
{
	unsigned const pixel = PixelOf(color);
	int const left = rect->Left;
	int const width = rect->Right - left;
	int top = rect->Top;
	int const height = rect->Bottom - top;
	if ((style & 4) != 0) { // the low byte is tested
		int textWidth = 0;
		int textHeight = 0;
		font->GetTextDimension(text, &textWidth, &textHeight, width); // 0x433CF0
		top += (height - textHeight) / 2;                              // cdq / sub / sar
	}
	font->SetField41(true);                                 // 0x433C90
	font->SetBounds(rect);                                  // 0x433CA0
	font->SetColor(static_cast<unsigned short>(pixel));     // 0x433C70
	BitText::Instance.DrawText(font, surface, text, left, top, width, height, static_cast<char>(style),
		backgroundMode, colorAdjust); // 0x434CD0, 0x89C4B8
	return 0;
}

// gamemd 0x6211D0 OwnerDraw::PrintTextFixedLength(unsigned int, BitFont*, RectangleStruct*, const wchar_t*, int, int, int, Surface*, int)
int OwnerDraw::PrintTextFixedLength(unsigned color, BitFont * font, RectangleStruct * rect, WideChar const * text,
	int length, int horizontalAlign, int verticalAlign, Surface * surface, int animPos)
{
	if (!DSurface::IsFocused) { // 0xA8ED80
		return 0;
	}
	if (surface == nullptr) {
		surface = DSurface::Alternate; // 0x887310
	}
	unsigned const pixel = PixelOf(color);
	int x = rect->X;
	int y = rect->Y;
	int const width = rect->Width;
	int const height = rect->Height;
	if (font == nullptr) {
		font = BitFont::Instance; // 0x89C4D0
	}
	if constexpr (Fixes::Enabled) {
		// FIX PrintTextFixedNoFont: without a font (none given and no
		// BitFont::Instance) the executable calls through a null pointer;
		// this prints nothing.
		if (font == nullptr) {
			return 0;
		}
	}
	int textWidth = 0;
	int textHeight = 0;
	font->GetTextDimension(text, &textWidth, &textHeight, width); // 0x433CF0
	// Each half rounds toward zero (cdq; sub; sar 1).
	if (horizontalAlign == 1) {
		x += (width - textWidth + 1) / 2;
	} else if (horizontalAlign == 2) {
		x -= (textWidth + 1) / 2;
	} else if (horizontalAlign == 3) {
		x += -1 - textWidth;
	} else if (horizontalAlign == 4) {
		x += width - textWidth - 1;
	}
	if (verticalAlign == 1) {
		y += (height - textHeight + 1) / 2;
	} else if (verticalAlign == 2) {
		y -= (textHeight + 1) / 2;
	} else if (verticalAlign == 3) {
		y += -1 - textHeight;
	}
	LTRBStruct const bounds{rect->X, rect->Y, rect->X + width, rect->Y + height};
	font->SetField41(true);                                 // 0x433C90
	font->SetBounds(&bounds);                               // 0x433CA0
	font->SetColor(static_cast<unsigned short>(pixel));     // 0x433C70
	int const end = BitText::Instance.Print(font, surface, text, x, y, length, animPos); // 0x434B90; 0x89C4B8
	return end - x;
}

// gamemd 0x6208F0 OwnerDraw::DrawBeveledBorder(Surface*, RectangleStruct*, int, int)
void OwnerDraw::DrawBeveledBorder(Surface * surface, RectangleStruct * rect, int thickness, int color)
{
	unsigned pixel = static_cast<unsigned>(color);
	if (color == -1 && DefaultBorderColor != 0xFFFFFFFFu) {
		pixel = PixelOf(DefaultBorderColor);
	}
	unsigned const lightRef = BevelLightColor;
	unsigned const shadowRef = BevelShadowColor;
	// The light and shadow pixels side by side: the outer ring reads them
	// in this order for its top and left, the inner one in the other.
	unsigned const ring[2] = {
		lightRef == 0xFFFFFFFFu ? lightRef : PixelOf(lightRef),
		shadowRef == 0xFFFFFFFFu ? shadowRef : PixelOf(shadowRef),
	};
	int const x = rect->X - thickness;
	int const y = rect->Y - thickness;
	int right = x + rect->Width + thickness * 2 - 1;
	int bottom = y + rect->Height + thickness * 2 - 1;
	// (The executable returns with EAX holding x here and 0 after the
	// loop; its caller, 0x610950, does not read it.)
	for (int i = 0; i < thickness; ++i) {
		int const left = x + i;
		int const top = y + i;
		if (thickness == 2) {
			pixel = ring[i];
		}
		Point2D const topStart{left, top};
		Point2D const topEnd{right - 1, top};
		surface->DrawLine(&topStart, &topEnd, pixel); // slot 12
		Point2D const leftStart{left, top + 1};
		Point2D const leftEnd{left, bottom};
		surface->DrawLine(&leftStart, &leftEnd, pixel);
		if (thickness == 2) {
			pixel = ring[1 - i];
		}
		Point2D const bottomStart{left, bottom};
		Point2D const bottomEnd{right, bottom};
		surface->DrawLine(&bottomStart, &bottomEnd, pixel);
		Point2D const rightStart{right, top};
		Point2D const rightEnd{right, bottom - 1};
		surface->DrawLine(&rightStart, &rightEnd, pixel);
		if (thickness == 2) {
			// The two corners where light meets shadow: the COLORREFs'
			// average channel by channel (each sum halved toward zero),
			// as a pixel. (The average has no top byte, so it is never
			// the -1 the body tests it against.)
			unsigned const green = (((shadowRef & 0xFF00) + (lightRef & 0xFF00)) / 2) & 0xFF00;
			unsigned const blue = (((shadowRef & 0xFF0000) + (lightRef & 0xFF0000)) / 2) & 0xFF0000;
			unsigned const red = (((shadowRef & 0xFF) + (lightRef & 0xFF)) / 2) & 0xFF;
			pixel = PixelOf(green + blue + red);
			Point2D const topRight{right, top};
			surface->SetPixel(&topRight, pixel); // slot 9
			Point2D const bottomLeft{left, bottom};
			surface->SetPixel(&bottomLeft, pixel);
		}
		--right;
		--bottom;
	}
}

// gamemd 0x623340 OwnerDrawDialogElement::OwnerDrawDialogElement()
OwnerDrawDialogElement::OwnerDrawDialogElement()
{
	// The 0x200 bytes are zeroed (rep stosd; the member initializers).
	ControlType = 0xB;
	Font = BitFont::Instance;                                 // 0x89C4D0
	NewEditText = new (std::nothrow) WideWstring();           // 0x7C8E17, 0x7B66C0
	NewEditCaretIndex = 0;
	StaticLoopMovie = 0;
	StaticSoundIndex = -1;
}

// gamemd 0x6233A0 OwnerDrawDialogElement::~OwnerDrawDialogElement()
OwnerDrawDialogElement::~OwnerDrawDialogElement()
{
	if (TextBuffer != nullptr) {
		::operator delete(TextBuffer); // 0x7C8B3D
		TextBuffer = nullptr;
	}
	// Each pass looks the head up in the list from the head (it is always
	// found first) and unlinks and frees it.
	while (List != nullptr) {
		ListNode * const node = List;
		List = node->Next;
		::operator delete(node);
	}
	delete NewEditText; // 0x7B6760, 0x7C8B3D
}

namespace {

// wcslen (0x7CA405) and wcscpy (0x7CA489) on the game's 16-bit characters.
std::size_t ElementTextLength(WideChar const * text)
{
	return std::char_traits<WideChar>::length(text);
}

// A copy of `text` in a block of its own (operator new, length * 2 + 2
// bytes).
WideChar * ElementTextCopy(WideChar const * text)
{
	std::size_t const length = ElementTextLength(text);
	WideChar * const copy = static_cast<WideChar *>(::operator new(length * 2 + 2)); // 0x7C8E17
	std::char_traits<WideChar>::copy(copy, text, length + 1);
	return copy;
}

} // namespace

// gamemd 0x623460 OwnerDrawDialogElement::RemoveListNode(ListNode *) (?)
void OwnerDrawDialogElement::RemoveListNode(ListNode * node)
{
	ListNode * previous = nullptr;
	for (ListNode * at = List; at != nullptr; at = at->Next) { // +0x34
		if (at == node) {
			if (previous != nullptr) {
				previous->Next = at->Next;
			} else {
				List = at->Next;
			}
			::operator delete(at); // 0x7C8B3D
			return;
		}
		previous = at;
	}
}

// gamemd 0x623560 OwnerDrawDialogElement::SetTextBuffer(WideChar const *) (?)
void OwnerDrawDialogElement::SetTextBuffer(WideChar const * text)
{
	if (TextBuffer != nullptr) { // +0x28
		::operator delete(TextBuffer);
		TextBuffer = nullptr;
	}
	if (text != nullptr && *text != 0) {
		TextBuffer = ElementTextCopy(text);
	}
}

// gamemd 0x6234B0 OwnerDrawDialogElement::CopyList(ListNode const *) (?)
void OwnerDrawDialogElement::CopyList(ListNode const * from)
{
	// RemoveListNode inlined on the head until the list is empty.
	while (List != nullptr) {
		RemoveListNode(List);
	}
	for (; from != nullptr; from = from->Next) {
		std::size_t const length = ElementTextLength(from->Text);
		// One block: the header (0x10 bytes in the executable, its
		// native size here), then the characters (length * 2 + 0x12
		// bytes there). The original writes through a failed allocation;
		// operator new throws here.
		auto * const block = static_cast<unsigned char *>(::operator new(sizeof(ListNode) + length * 2 + 2)); // 0x7C8E17
		ListNode * const node = reinterpret_cast<ListNode *>(block);
		node->Text = reinterpret_cast<WideChar *>(block + sizeof(ListNode));
		node->Next = List;
		node->Value = 0;
		List = node;
		node->Data = from->Data;   // +0x0C
		node->Value = from->Value; // +0x04
		std::char_traits<WideChar>::copy(node->Text, from->Text, length + 1); // 0x7CA489
	}
}

// gamemd 0x623610 OwnerDrawDialogElement::operator=(OwnerDrawDialogElement const &) (?)
OwnerDrawDialogElement & OwnerDrawDialogElement::operator=(OwnerDrawDialogElement const & other)
{
	if (this == &other) {
		return *this;
	}
	WideChar * const text = TextBuffer;      // +0x28
	ListNode * const list = List;            // +0x34
	WideWstring * const editText = NewEditText; // +0x3C
	// The element's 0x200 bytes (rep movsd, 0x80 words): the whole object
	// here, its pointers at their native width.
	std::memcpy(static_cast<void *>(this), static_cast<void const *>(&other), sizeof(OwnerDrawDialogElement));
	TextBuffer = text;
	NewEditText = editText;
	List = list;
	SetTextBuffer(other.TextBuffer); // inlined
	CopyList(other.List);            // inlined
	return *this;
}

namespace {

// One pixel of DrawBlendedLine at `at`: the colour's low byte on a surface
// of one byte a pixel, else the colour blended in (the weights stored).
void LinePixel(unsigned char * at, int bytes, unsigned color, int alpha)
{
	if (bytes == 1) {
		*at = static_cast<unsigned char>(color);
		return;
	}
	unsigned const weight = static_cast<unsigned>(alpha) & 0xFF;
	unsigned const inverse = 0xFF - weight;
	OwnerDraw::BlendAlpha = static_cast<int>(weight);
	OwnerDraw::BlendInverse = static_cast<int>(inverse);
	Write16(at, Blend(static_cast<unsigned short>(color), Read16(at), weight, inverse));
}

} // namespace

// gamemd 0x620050 OwnerDraw::DrawBlendedLine(Surface *, Point2D const *, Point2D const *, unsigned, int) (?)
bool OwnerDraw::DrawBlendedLine(Surface * surface, Point2D const * start, Point2D const * end, unsigned color, int alpha)
{
	// From the left end; `start` when both are in one column.
	Point2D left = *start;
	Point2D right = *end;
	if (left.X > right.X) {
		left = *end;
		right = *start;
	}
	int const bytes = surface->GetBytesPerPixel(); // slot 28
	unsigned char * at = static_cast<unsigned char *>(surface->Lock(left.X, left.Y)); // slot 23
	if (at == nullptr) {
		return false;
	}
	if (left.Y == right.Y) {
		// Level: both ends; a byte surface is filled with the low byte.
		int const count = right.X - left.X + 1;
		if (bytes == 1) {
			std::memset(at, static_cast<unsigned char>(color), static_cast<std::size_t>(count));
		} else {
			for (int i = 0; i < count; ++i) {
				LinePixel(at + i * 2, bytes, color, alpha);
			}
		}
	} else if (left.X == right.X) {
		// Upright: both ends, a row at a time up or down.
		int const pitch = surface->GetPitch(); // slot 29
		int const step = left.Y > right.Y ? -pitch : pitch;
		int const rise = right.Y - left.Y;
		int const length = rise < 0 ? -rise : rise;
		for (int i = 0; i <= length; ++i) {
			LinePixel(at, bytes, color, alpha);
			at += step;
		}
	} else {
		int const run = right.X - left.X;
		int const rise = right.Y - left.Y;
		int step = surface->GetPitch();
		if (rise < 0) {
			step = -step;
		}
		int const height = rise < 0 ? -rise : rise;
		int const width = bytes == 1 ? 1 : 2;
		if (run > height) {
			// Along x: a pixel a column, a row on when the error is
			// positive; the right end is not reached.
			int error = height * 2 - run;
			for (int i = 0; i < run; ++i) {
				LinePixel(at + i * width, bytes, color, alpha);
				if (error > 0) {
					at += step;
					error -= run * 2;
				}
				error += height * 2;
			}
		} else {
			// Along y: a pixel a row, a column on when the error is
			// positive; the last row is not reached.
			int error = run * 2 - height;
			int column = 0;
			for (int i = 0; i < height; ++i) {
				LinePixel(at + column * width, bytes, color, alpha);
				if (error > 0) {
					++column;
					error -= height * 2;
				}
				error += run * 2;
				at += step;
			}
		}
	}
	surface->Unlock(); // slot 24
	return true;
}

// gamemd 0x6205D0 OwnerDraw::DrawBlendedBevel(Surface *, RectangleStruct const *, bool, int, int, int, int, int) (?)
void OwnerDraw::DrawBlendedBevel(Surface * surface, RectangleStruct const * rect, bool raised, int thickness,
	int leftAlpha, int topAlpha, int rightAlpha, int bottomAlpha)
{
	// The light and dark colours (the original keeps the dark one in two
	// registers, alike at every line).
	unsigned const light = raised ? 0xFFFFu : 0u;
	unsigned const dark = raised ? 0u : 0xFFFFu;
	for (int i = 0; i < thickness; ++i) {
		int const left = rect->X + i;
		int const top = rect->Y + i;
		int const right = rect->X + rect->Width - 1 - i;
		int const bottom = rect->Y + rect->Height - 1 - i;
		Point2D start{left, top};
		Point2D end{right - 1, top};
		DrawBlendedLine(surface, &start, &end, light, topAlpha); // 0x620050
		start = Point2D{left, bottom};
		end = Point2D{right, bottom};
		DrawBlendedLine(surface, &start, &end, dark, bottomAlpha);
		start = Point2D{left, top + 1};
		end = Point2D{left, bottom};
		DrawBlendedLine(surface, &start, &end, light, leftAlpha);
		start = Point2D{right, top};
		end = Point2D{right, bottom - 1};
		DrawBlendedLine(surface, &start, &end, dark, rightAlpha);
	}
}
