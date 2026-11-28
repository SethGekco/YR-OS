// VERIFIES 0x76EA20
// VERIFIES 0x76EAF0
// The World Domination Tour selection screen's two text setters (wave
// 22u): a text shows a kept MSBitPrintAnim copy of itself in its box (the
// name's centred, the hint's not) on the screen's engine; the next call
// takes the old one out (deleted), restores its box on DSurface::Hidden
// from DSurface::Alternate and marks it dirty; an empty text only clears.
// Expected values by hand from the disassembly.
#include "bitfont/bitfont.h"
#include "graphics/surface.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"

#include <cstdio>
#include <string>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

// A surface that records the copies made onto it (no pixels).
struct Recorder : Surface
{
	Recorder() : Surface(0, 0) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	struct Copy
	{
		RectangleStruct To;
		Surface * Source;
		RectangleStruct From;
		bool Unknown1;
		bool Unknown2;
	};
	std::vector<Copy> Copies;
};

// The mouse the screen's destructor hides and shows (since wave 24w).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override {}
	int GetRefCount() const override { return 0; }
};

} // namespace

int main()
{
	Recorder hidden;
	Recorder alternate;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedAlternate = DSurface::Alternate;
	DSurface::Hidden = &hidden;
	DSurface::Alternate = &alternate;
	// The map's destructor copies Hidden onto Primary without a test (FIX
	// WDTMapSurfacesNull): a stand-in (Surface's copy stub).
	Recorder primary;
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;

	// The screen's destructor (wave 24w) hides the mouse and gives the
	// font its colour back.
	Mouse mouse;
	BitFont font;
	WWMouseClass::Instance = &mouse;
	BitFont::Instance = &font;

	// The map goes before the stand-in surfaces are put back (its
	// destructor draws on them).
	{
		WorldDominationTour::SelectionLayout layout;
		layout.RefCount = 1; // the test's: the screen's reference never deletes it
		layout.NameBox = RectangleStruct(10, 20, 100, 16);
		layout.HintBox = RectangleStruct(30, 300, 200, 40);
		{
			WorldDominationTour::Selection screen;
			screen.MapPointer.Assign(&layout);

			// The first name: nothing to clear, the text shown.
			screen.Set_Name(WideWstring(u"Paris"), 0);
			MSBitPrintAnim * const paris = screen.NameText;
			Check("name: shown", paris != nullptr && screen.Anims.Count == 1 && screen.Anims.Items[0] == paris);
			Check("name: a copy, in its box, centred and kept", paris != nullptr
				&& std::u16string(paris->Text.Buffer) == u"Paris" && Same(paris->Box, layout.NameBox) && paris->Centred
				&& paris->Keep);
			Check("name: nothing restored yet", hidden.Copies.empty() && screen.DirtyCount == 0);

			// The next: the old one taken out, its box restored and dirty.
			screen.Set_Name(WideWstring(u"Berlin"), 0);
			Check("name: replaced", screen.NameText != nullptr && std::u16string(screen.NameText->Text.Buffer) == u"Berlin"
				&& screen.Anims.Count == 1
				&& screen.Anims.Items[0] == screen.NameText);
			Check("name: the box restored from Alternate", hidden.Copies.size() == 1
				&& Same(hidden.Copies[0].To, layout.NameBox) && hidden.Copies[0].Source == &alternate
				&& Same(hidden.Copies[0].From, layout.NameBox) && !hidden.Copies[0].Unknown1 && hidden.Copies[0].Unknown2);
			Check("name: the box dirty", screen.DirtyCount == 1 && Same(screen.DirtyRects.Items[0], layout.NameBox));

			// An empty text: cleared, nothing new.
			screen.Set_Name(WideWstring(u""), 0);
			Check("name: empty clears", screen.NameText == nullptr && screen.Anims.Count == 0 && hidden.Copies.size() == 2);
			// Null text: nothing at all (nothing shown to clear).
			screen.Set_Name(WideWstring(), 0);
			Check("name: null, nothing", screen.NameText == nullptr && hidden.Copies.size() == 2);

			// The hint: its box (read before), not centred.
			screen.Set_Hint(WideWstring(u"Select a territory"));
			MSBitPrintAnim * const hint = screen.HintText;
			Check("hint: shown, not centred, kept", hint != nullptr && Same(hint->Box, layout.HintBox) && !hint->Centred
				&& hint->Keep && screen.Anims.Count == 1);
			screen.Set_Hint(WideWstring(u""));
			Check("hint: cleared and restored", screen.HintText == nullptr && screen.Anims.Count == 0
				&& hidden.Copies.size() == 3 && Same(hidden.Copies[2].To, layout.HintBox));
			Check("hint: dirty beside the name box", screen.DirtyCount == 2
				&& Same(screen.DirtyRects.Items[1], layout.HintBox));
			Check("nothing copied onto Alternate", alternate.Copies.empty());
		}
	}

	DSurface::Hidden = savedHidden;
	DSurface::Alternate = savedAlternate;
	DSurface::Primary = savedPrimary;
	WWMouseClass::Instance = nullptr;
	BitFont::Instance = nullptr;
	if (failures == 0) {
		std::printf("w22u_wdtselection: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
