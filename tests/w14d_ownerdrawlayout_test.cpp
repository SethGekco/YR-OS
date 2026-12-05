// The owner-drawn dialogs' layout flags, input method helpers, window
// list, tooltip and wide text (wave 14a, dialog pass).
// VERIFIES 0x60C540 (OwnerDraw::TrySetDialogLayoutBand1)
// VERIFIES 0x60C7D0 (OwnerDraw::TrySetDialogLayoutBand2)
// VERIFIES 0x60C930 (OwnerDraw::UpdateButtonAnimationFlag)
// VERIFIES 0x60CAF0 (OwnerDraw::UpdateTopPanelAnimationFlag)
// VERIFIES 0x60CCC0 (OwnerDraw::UpdateMainScreenAnimationFlag)
// VERIFIES 0x60CDB0 (OwnerDraw::UpdateFlagD8FromDialogID)
// VERIFIES 0x60D2C0 (OwnerDraw::SetDialogID)
// VERIFIES 0x777E00 (OwnerDraw::CancelIMEComposition)
// VERIFIES 0x777EA0 (OwnerDraw::UpdateIMECompositionString)
// VERIFIES 0x7781B0 (OwnerDraw::ConvertIMECharToWide)
// VERIFIES 0x774070 (OwnerDraw::IsWebBrowserVisible)
// VERIFIES 0x622470 (OwnerDraw::CollectChildHwndProc)
// VERIFIES 0x610950 (OwnerDraw::DrawTooltip)
// VERIFIES 0x621040 (OwnerDraw::DrawWideText)
//
// Expected values by hand from the pseudocode and the disassembly (the
// dialog id sets are the executable's switch cases). The text height
// DrawWideText centres by is asked of the verified
// BitFont::GetTextDimension.
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "graphics/surface.h"
#include "platform/ime.h"
#include "ui/ownerdraw.h"
#include "ui/webbrowser.h"
#include "w15a_ownedfont.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

bool Same(RectangleStruct const & a, int x, int y, int w, int h)
{
	return a.X == x && a.Y == y && a.Width == w && a.Height == h;
}

// --- the layout flags ---------------------------------------------------------

using DialogDict = Dictionary<void *, OwnerDrawDialogElement>;
DialogDict::Node DialogNodes[2];
DialogDict::Node * DialogBuckets[2];

unsigned HashWindow(void * const & window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window) >> 4);
}

void * const WindowA = reinterpret_cast<void *>(0x100);
void * const WindowB = reinterpret_cast<void *>(0x110);
void * const Stranger = reinterpret_cast<void *>(0x120);

void TestLayoutFlags()
{
	DialogDict & dict = OwnerDraw::Dialogs;
	Check("empty: band 1", !OwnerDraw::TrySetDialogLayoutBand1(WindowA));
	Check("empty: flags", !OwnerDraw::UpdateButtonAnimationFlag(WindowA) && !OwnerDraw::UpdateFlagD8FromDialogID(WindowA));
	OwnerDraw::SetDialogID(WindowA, 5);

	dict.Table = DialogBuckets;
	dict.TableSize = 2;
	dict.TableBits = 1;
	dict.HashFunction = &HashWindow;
	DialogNodes[0].Key = WindowA;
	DialogNodes[1].Key = WindowB;
	DialogBuckets[0] = &DialogNodes[0]; // 0x100 >> 4 = 0x10: bucket 0
	DialogBuckets[1] = &DialogNodes[1]; // 0x11: bucket 1
	dict.Count = 2;
	OwnerDrawDialogElement & a = DialogNodes[0].Value;
	OwnerDrawDialogElement & b = DialogNodes[1].Value;

	OwnerDraw::SetDialogID(WindowA, 0xBC6);
	OwnerDraw::SetDialogID(WindowB, 0x10D);
	OwnerDraw::SetDialogID(Stranger, 0x94);
	Check("set dialog id", a.DialogID == 0xBC6 && b.DialogID == 0x10D);

	// Band 1: 0xBC6 is one of its dialogs, 0x10D is not.
	Check("band 1: yes", OwnerDraw::TrySetDialogLayoutBand1(WindowA) && a.LayoutBand() == 1 && a.HasOpenAnimation());
	Check("band 1: no", !OwnerDraw::TrySetDialogLayoutBand1(WindowB) && b.LayoutBand() == 0 && !b.HasOpenAnimation());
	Check("band 1: unknown window", !OwnerDraw::TrySetDialogLayoutBand1(Stranger));
	Check("band 2: yes", OwnerDraw::TrySetDialogLayoutBand2(WindowB) && b.LayoutBand() == 2 && !b.HasOpenAnimation());
	Check("band 2: no, kept", !OwnerDraw::TrySetDialogLayoutBand2(WindowA) && a.LayoutBand() == 1);
	// The bytes sit at their offsets within Unknown_094 (+0x94).
	unsigned char const * const bytes = a.Unknown_094 - 0x94;
	Check("band at +0xB0, open animation at +0xBD", bytes[0xB0] == 1 && bytes[0xBD] == 1);

	// The animation flags of 0xBC6: buttons, top panel and D8, not the
	// main screen.
	Check("buttons", OwnerDraw::UpdateButtonAnimationFlag(WindowA) && a.HasButtonAnimation());
	Check("top panel", OwnerDraw::UpdateTopPanelAnimationFlag(WindowA) && a.HasTopPanelAnimation());
	Check("main screen", !OwnerDraw::UpdateMainScreenAnimationFlag(WindowA) && !a.HasMainScreenAnimation());
	Check("d8", OwnerDraw::UpdateFlagD8FromDialogID(WindowA) && a.FlagD8());
	Check("flag bytes", bytes[0xD5] == 1 && bytes[0xD6] == 1 && bytes[0xD7] == 0 && bytes[0xD8] == 1);
	// Another id clears them again.
	OwnerDraw::SetDialogID(WindowA, 0x103);
	Check("0x103: no buttons", !OwnerDraw::UpdateButtonAnimationFlag(WindowA) && !a.HasButtonAnimation());
	Check("0x103: no top panel", !OwnerDraw::UpdateTopPanelAnimationFlag(WindowA) && !a.HasTopPanelAnimation());
	Check("0x103: main screen", OwnerDraw::UpdateMainScreenAnimationFlag(WindowA) && a.HasMainScreenAnimation());
	Check("0x103: no d8", !OwnerDraw::UpdateFlagD8FromDialogID(WindowA) && !a.FlagD8());
	// The top panel's own ids beyond the buttons'.
	OwnerDraw::SetDialogID(WindowA, 0x6B);
	Check("0x6B: top panel only", OwnerDraw::UpdateTopPanelAnimationFlag(WindowA)
		&& !OwnerDraw::UpdateButtonAnimationFlag(WindowA));
	OwnerDraw::SetDialogID(WindowA, 0x2BC);
	Check("700 is band 1", OwnerDraw::TrySetDialogLayoutBand1(WindowA));
	OwnerDraw::SetDialogID(WindowA, 0x130);
	Check("0x130 is band 2 only", OwnerDraw::TrySetDialogLayoutBand2(WindowA) && !OwnerDraw::TrySetDialogLayoutBand1(WindowA));
	Check("unknown window: flags", !OwnerDraw::UpdateTopPanelAnimationFlag(Stranger)
		&& !OwnerDraw::UpdateMainScreenAnimationFlag(Stranger));

	dict.Table = nullptr;
	dict.TableSize = 0;
	dict.Count = 0;
	dict.HashFunction = nullptr;
}

// --- the input method -------------------------------------------------------------

struct Notice
{
	void * Context;
	unsigned Action, Index, Value;
};
std::vector<Notice> notices;
char const * composition = "";
long cursorAnswer = 0;
long compositionAnswer = -2; // -2: the length of `composition`

int NotifyHandler(void * context, unsigned action, unsigned index, unsigned value)
{
	notices.push_back(Notice{context, action, index, value});
	return 1;
}

long CompositionHandler(void *, unsigned index, void * buffer, unsigned length)
{
	if (index == 0x80) {
		return cursorAnswer;
	}
	if (index != 8) {
		return -1;
	}
	long const size = static_cast<long>(std::strlen(composition));
	if (buffer != nullptr) {
		std::memcpy(buffer, composition, static_cast<size_t>(size) < length ? size : length);
	}
	return compositionAnswer == -2 ? size : compositionAnswer;
}

bool IsText(WideChar const * text, char const * expected)
{
	size_t i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (text[i] != static_cast<WideChar>(static_cast<unsigned char>(expected[i]))) {
			return false;
		}
	}
	return text[i] == 0;
}

// A code page with one double-byte character: 0x82 0x41 is U+3042.
int DoubleByteHandler(char const * text, int length, WideChar * out, int capacity)
{
	if (length == 2 && static_cast<unsigned char>(text[0]) == 0x82 && text[1] == 0x41) {
		if (capacity >= 1) {
			out[0] = 0x3042;
		}
		return 1;
	}
	return 0;
}

void TestIME()
{
	int context = 0;
	Platform::ImeNotifyHandler = NotifyHandler;
	Platform::ImeCompositionHandler = CompositionHandler;

	// Cancel.
	OwnerDraw::IMECompositionString[0] = u'x';
	OwnerDraw::IMECompositionStringLength = 4;
	OwnerDraw::IMECompositionCursorPos = 2;
	OwnerDraw::IMEComposing = 1;
	OwnerDraw::IMEResultString[0] = u'y';
	OwnerDraw::CancelIMEComposition();
	Check("cancel: cleared", OwnerDraw::IMECompositionString[0] == 0 && OwnerDraw::IMECompositionStringLength == 0
		&& OwnerDraw::IMECompositionCursorPos == 0 && OwnerDraw::IMEComposing == 0 && OwnerDraw::IMEResultString[0] == 0);
	Check("cancel: no context, no notice", notices.empty());
	Unsorted::hIMC = &context;
	OwnerDraw::CancelIMEComposition();
	Check("cancel: the input method told", notices.size() == 1 && notices[0].Context == &context
		&& notices[0].Action == 0x15 && notices[0].Index == 4 && notices[0].Value == 0);

	// The composition string.
	composition = "kana";
	cursorAnswer = 0x10002; // the low word: 2
	OwnerDraw::UpdateIMECompositionString();
	Check("composition: widened", IsText(OwnerDraw::IMECompositionString, "kana")
		&& OwnerDraw::IMECompositionStringLength == 4 && OwnerDraw::IMECompositionCursorPos == 2);
	cursorAnswer = 9;
	OwnerDraw::UpdateIMECompositionString();
	CheckIs("composition: the cursor cut to the length", OwnerDraw::IMECompositionCursorPos, 4);
	compositionAnswer = 0;
	OwnerDraw::UpdateIMECompositionString();
	Check("composition: none", OwnerDraw::IMECompositionString[0] == 0 && OwnerDraw::IMECompositionStringLength == 0
		&& OwnerDraw::IMECompositionCursorPos == 0);
	compositionAnswer = -2;
	Unsorted::hIMC = nullptr;
	OwnerDraw::IMECompositionStringLength = 3;
	OwnerDraw::UpdateIMECompositionString();
	CheckIs("composition: no context", OwnerDraw::IMECompositionStringLength, 0);

	// One character.
	CheckIs("char: A", OwnerDraw::ConvertIMECharToWide(0x41, 0), u'A');
	CheckIs("char: high bits above the lead byte are not read", OwnerDraw::ConvertIMECharToWide(0xFF0041, 0), u'A');
	CheckIs("char: two bytes, single-byte code page", OwnerDraw::ConvertIMECharToWide(0x8241, 0), 0);
	CheckIs("char: 0", OwnerDraw::ConvertIMECharToWide(0, 0), 0);
	Platform::MultiByteToWideHandler = DoubleByteHandler;
	CheckIs("char: a double-byte character", OwnerDraw::ConvertIMECharToWide(0x8241, 0), 0x3042);
	Platform::MultiByteToWideHandler = nullptr;

	Platform::ImeNotifyHandler = nullptr;
	Platform::ImeCompositionHandler = nullptr;
}

// --- the web browser and the window list ----------------------------------------------

void TestBrowserAndList()
{
	Check("no browser", !OwnerDraw::IsWebBrowserVisible());
	WebBrowser browser;
	WebBrowser::Instance = &browser;
	browser.IsShown = true;
	Check("no browser object", !OwnerDraw::IsWebBrowserVisible());
	int object = 0;
	browser.Browser = &object;
	Check("shown", OwnerDraw::IsWebBrowserVisible());
	browser.IsShown = false;
	Check("hidden", !OwnerDraw::IsWebBrowserVisible());
	WebBrowser::Instance = nullptr;
	browser.Browser = nullptr; // the destructor (0x773540) releases a component

	CheckIs("no list", OwnerDraw::CollectChildHwndProc(WindowA, nullptr), 1);
	OwnerDraw::ChildWindowList list{0, 0, nullptr};
	CheckIs("first window", OwnerDraw::CollectChildHwndProc(WindowA, &list), 1);
	Check("ten places", list.Count == 1 && list.Capacity == 10 && list.Items != nullptr && list.Items[0] == WindowA);
	for (int i = 1; i < 10; ++i) {
		OwnerDraw::CollectChildHwndProc(reinterpret_cast<void *>(static_cast<std::uintptr_t>(i)), &list);
	}
	Check("full", list.Count == 10 && list.Capacity == 10);
	OwnerDraw::CollectChildHwndProc(WindowB, &list);
	Check("grown to twice", list.Count == 11 && list.Capacity == 20 && list.Items[0] == WindowA
		&& list.Items[9] == reinterpret_cast<void *>(9) && list.Items[10] == WindowB && list.Items[11] == nullptr);
	::operator delete(list.Items);
}

// --- the tooltip and the wide text -----------------------------------------------------

// The primary surface: 64 by 48 words (the font draws into them), and the
// calls recorded.
class Canvas : public Surface
{
public:
	static constexpr int W = 64;
	static constexpr int H = 48;
	Canvas() : Surface(W, H) { Clear(); }
	void Clear()
	{
		std::memset(Pixels, 0, sizeof(Pixels));
		Fills.clear();
		Lines.clear();
		Locks = 0;
		Unlocks = 0;
		Copies = 0;
	}
	void * Lock(int x, int y) override
	{
		++Locks;
		return LockFails ? nullptr : &Pixels[y * W + x];
	}
	bool Unlock() override
	{
		++Unlocks;
		return true;
	}
	int GetPitch() const override { return W * 2; }
	int GetBytesPerPixel() const override { return 2; }
	int GetWidth() const override { return W; }
	int GetHeight() const override { return H; }
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back({rect, color});
		return true;
	}
	bool DrawLine(Point2D const * start, Point2D const * end, unsigned color) override
	{
		Lines.push_back({{start->X, start->Y, end->X, end->Y}, color});
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool a,
		bool b) override
	{
		++Copies;
		CopyTo = *toRect;
		CopyFrom = *fromRect;
		CopySource = source;
		CopyFlags = (a ? 1 : 0) | (b ? 2 : 0);
		return true;
	}
	struct Call
	{
		RectangleStruct Where;
		unsigned Color;
	};
	unsigned short Pixels[W * H];
	std::vector<Call> Fills;
	std::vector<Call> Lines;
	int Locks = 0;
	int Unlocks = 0;
	int Copies = 0;
	bool LockFails = false;
	RectangleStruct CopyTo{};
	RectangleStruct CopyFrom{};
	Surface * CopySource = nullptr;
	int CopyFlags = 0;
	unsigned short At(int x, int y) const { return Pixels[y * W + x]; }
	int Count() const
	{
		int n = 0;
		for (unsigned short pixel : Pixels) {
			n += pixel != 0;
		}
		return n;
	}
};

// A source of copies that records being copied into.
struct Backing : Surface
{
	Backing() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
};

std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[4] = {5, 0xA8, 0x50, 0xF8}; // 'A' 5 wide
BitFont::InternalData fontData{};

void MakeFont(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	symbols[u'A'] = 1;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

void TestTooltip(Canvas & primary)
{
	OwnerDraw::TooltipBlitStateStruct & state = OwnerDraw::TooltipBlitState;
	state = OwnerDraw::TooltipBlitStateStruct{};
	Check("no tooltip", !OwnerDraw::DrawTooltip(true) && primary.Fills.empty() && primary.Copies == 0);

	state.Active = 1;
	state.Rect = RectangleStruct{4, 6, 30, 12};
	state.BackgroundRestored = 1;
	state.Text[0] = u'A';
	state.Text[1] = 0;
	Backing * const old = new Backing;
	state.BackingSurface = old;
	OwnerDraw::TooltipBackgroundColor = 0xFFFFFFFFu;
	primary.LockFails = true; // DimBands then leaves the pixels alone
	Check("tooltip drawn", OwnerDraw::DrawTooltip(true));
	Check("background captured into a new surface", state.BackingSurface != nullptr && state.BackingSurface != old
		&& state.BackingSurface->GetWidth() == 30 && state.BackingSurface->GetHeight() == 12);
	Check("not restored", state.BackgroundRestored == 0);
	Check("filled with -1 as it is", primary.Fills.size() == 1 && Same(primary.Fills[0].Where, 4, 6, 30, 12)
		&& primary.Fills[0].Color == 0xFFFFFFFFu);
	Check("locked around the fill and by the dimming", primary.Locks >= 1 && primary.Unlocks >= 1);
	// The border: DrawBeveledBorder around the rectangle made one smaller
	// on every side ({5, 7, 28, 10}), so its one ring lies on the
	// tooltip's own edge, in DefaultBorderColor (0x123 made a pixel with
	// all shifts 0: 0x23 | 0x01).
	auto line = [&](size_t i, int x0, int y0, int x1, int y1) {
		return i < primary.Lines.size() && Same(primary.Lines[i].Where, x0, y0, x1, y1)
			&& primary.Lines[i].Color == 0x23;
	};
	Check("border lines", primary.Lines.size() == 4 && line(0, 4, 6, 32, 6) && line(1, 4, 7, 4, 17)
		&& line(2, 4, 17, 33, 17) && line(3, 33, 6, 33, 16));

	// Captured again from a primary that can be locked: the new surface
	// holds the primary's pixels under the rectangle.
	primary.Clear();
	primary.LockFails = false;
	for (int i = 0; i < Canvas::W * Canvas::H; ++i) {
		primary.Pixels[i] = static_cast<unsigned short>(i + 1);
	}
	unsigned short const corner = primary.At(4, 6);
	unsigned short const far = primary.At(33, 17);
	OwnerDraw::DrawTooltip(true);
	Surface * const copy = state.BackingSurface;
	bool copied = false;
	if (copy != nullptr) {
		auto * const pixels = static_cast<unsigned short *>(copy->Lock(0, 0));
		copied = pixels != nullptr && pixels[0] == corner && pixels[11 * 30 + 29] == far;
		copy->Unlock();
	}
	Check("recaptured: the pixels under the tooltip", copied);
	primary.LockFails = true;
	primary.Clear();
	Surface * const kept = state.BackingSurface;
	OwnerDraw::TooltipBackgroundColor = 0x000000FF; // red 0xFF, all shifts 0
	OwnerDraw::DrawTooltip(false);
	Check("no capture keeps the surface", state.BackingSurface == kept);
	Check("the colour as a pixel", primary.Fills.size() == 1 && primary.Fills[0].Color == 0xFF);
	delete state.BackingSurface;
	state = OwnerDraw::TooltipBlitStateStruct{};
	primary.LockFails = false;
}

void TestWideText(Canvas & primary)
{
	BitFont font;
	MakeFont(font);
	primary.Clear();
	LTRBStruct box{2, 3, 40, 20};
	CheckIs("wide text answers 0", OwnerDraw::DrawWideText(&primary, u"A", &box, &font, 0x0000FF, 0, 7, 8, 0, 0), 0);
	Check("drawn at the box's corner in the colour", primary.At(2, 3) == 0xFF && primary.At(4, 3) == 0xFF
		&& primary.At(3, 3) == 0 && primary.Count() == 10);
	Check("font set", font.field_41 && font.Bounds.Left == 2 && font.Bounds.Top == 3 && font.Bounds.Right == 40
		&& font.Bounds.Bottom == 20 && font.Color == 0xFF);
	int width = 0;
	int height = 0;
	font.GetTextDimension(u"A", &width, &height, 38);
	int const top = 3 + (17 - height) / 2;
	primary.Clear();
	OwnerDraw::DrawWideText(&primary, u"A", &box, &font, 0x0000FF, 4, 0, 0, 0, 0);
	Check("style 4: centred down", primary.At(2, top) == 0xFF && primary.At(2, 3) == (top == 3 ? 0xFF : 0)
		&& primary.Count() == 10);
}

} // namespace

int main()
{
	TestLayoutFlags();
	TestIME();
	TestBrowserAndList();

	Canvas primary;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = false; // the tooltip's text is not printed
	unsigned const savedBorder = OwnerDraw::DefaultBorderColor;
	OwnerDraw::DefaultBorderColor = 0x123;
	TestTooltip(primary);
	TestWideText(primary);
	OwnerDraw::DefaultBorderColor = savedBorder;
	OwnerDraw::TooltipBackgroundColor = 0;
	DSurface::IsFocused = savedFocus;
	DSurface::Primary = savedPrimary;

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w14d_ownerdrawlayout_test: all passed\n");
	return 0;
}
