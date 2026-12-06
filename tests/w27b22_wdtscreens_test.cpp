// The World Domination Tour selection screen made from the tour's files
// (wave 27, batch b22; wol/wdtselection.cpp): the constructor (0x76C290),
// Review (0x76ECD0) and Choose (0x76ED10), with a test-written
// WDTMAPMD.INI in the test's own directory. Expected values by hand from
// the disassembly:
// - the constructor: CampaignRef the campaign, the announcer of its side,
//   Skip clear, LastMouse (-1, -1), Turn the current turn, HoverState -1,
//   the map SelectionLayout::Make(Is_Europe, entry, side) loaded from the
//   INI (Load with Is_Out_Of_Date(entry)), Hovered -1, nothing shown,
//   TargetDividingFrame 0x20 before the layout's, a font, an empty shown
//   state, the font's colour set to OwnerDraw::PrimaryTextColor packed
//   (byte 0 by the red shifts, byte 1 the green, byte 2 the blue) and the
//   old one kept (low 16 bits), the announcer's animation added, the INI's
//   VoiceOvers and SOUNDS read, the layout section [LAYOUTS] of key
//   Is_Available (1) read, the title GUI:PlayWDT in the map's TitleBox and
//   TXT_BACK in its BackTextBox (both kept) added, then Show.
// - Review: the input's DoSomething, a screen of (campaign, entry) on the
//   stack, its Review_History(entry), its destructor.
// - Choose: false for an empty campaign (nothing made); else a screen, the
//   campaign's description named, the TerritorySelectToolTip hint,
//   Show_Turn(entry), Select; nothing picked answers false and leaves the
//   session's options alone.
// The string table holds one unrelated label, so each text asked for is a
// new "MISSING:'<label>'" block on StringTable::LastLoadedString's chain:
// the chain records the labels asked for, in order.
// VERIFIES 0x76C290
// VERIFIES 0x76ECD0
// VERIFIES 0x76ED10
#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "session/sessionclass.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "shell/msfont.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"
#include "wol/wdtvoices.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::History;
using WorldDominationTour::Selection;
using WorldDominationTour::SelectionLayout;
using WorldDominationTour::State;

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

void Write_Shape(char const * name, int frames)
{
	std::vector<unsigned char> bytes(8 + 24 * static_cast<std::size_t>(frames), 0);
	bytes[6] = static_cast<unsigned char>(frames & 0xFF);
	bytes[7] = static_cast<unsigned char>(frames >> 8);
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fwrite(bytes.data(), 1, bytes.size(), file);
		std::fclose(file);
	}
}

void Write(char const * name, char const * text)
{
	if (std::FILE * const file = std::fopen(name, "wb")) {
		std::fputs(text, file);
		std::fclose(file);
	}
}

struct Step
{
	int X;
	int Y;
	unsigned short Key;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override { --Count; }
	void ShowCursor() override { ++Count; }
	int GetRefCount() const override { return Count; }
	int GetX() const override { return Script.empty() ? 0 : Script[Current].X; }
	int GetY() const override
	{
		if (Next < Script.size()) {
			Current = Next++;
			if (Script[Current].Key != 0) {
				InputManagerClass::Instance->Put(Script[Current].Key);
			}
		}
		++Asked;
		return Script.empty() ? 0 : Script[Current].Y;
	}
	int Count = 0;
	std::vector<Step> Script;
	mutable std::size_t Next = 0;
	mutable std::size_t Current = 0;
	mutable int Asked = 0;
};

WDTState * Make_State(int cells, int turns, unsigned char const * rows)
{
	auto * const state = new WDTState;
	state->unknown_20 = cells;
	state->unknown_24 = turns;
	state->Europe = 2;
	state->Grid = static_cast<unsigned char **>(::operator new(turns * sizeof(unsigned char *)));
	for (int row = 0; row < turns; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(cells));
		std::memcpy(state->Grid[row], rows + row * cells, cells);
	}
	return state;
}

std::string Narrow(WideChar const * p)
{
	std::string out;
	for (; p != nullptr && *p != 0; ++p) {
		out += static_cast<char>(*p);
	}
	return out;
}

std::string Narrow(WideWstring const & text)
{
	return Narrow(text.PeekBuffer());
}

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string();
}

void Install_String_Table()
{
	auto * const labels = new CSFLabel[1];
	std::memset(labels, 0, sizeof(CSFLabel));
	std::strcpy(labels[0].Name, "~W27B22");
	labels[0].NumValues = 1;
	auto ** const values = new WideChar *[1];
	values[0] = new WideChar[2]{u'x', 0};
	auto ** const extras = new char *[1];
	extras[0] = nullptr;
	StringTable::Labels = labels;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::LabelCount = 1;
	StringTable::ValueCount = 1;
	StringTable::MaxLabelLen = 7;
	StringTable::IsLoaded = true;
}

// The labels asked for since `mark` (a chain head), oldest first.
std::vector<std::string> Asked_Since(CSFString const * mark)
{
	std::vector<std::string> out;
	for (CSFString const * entry = StringTable::LastLoadedString; entry != nullptr && entry != mark;
		 entry = entry->PreviousEntry) {
		std::string text = Narrow(entry->Text);
		if (text.size() > 10 && text.compare(0, 9, "MISSING:'") == 0) {
			text = text.substr(9, text.size() - 10);
		}
		out.push_back(text);
	}
	std::reverse(out.begin(), out.end());
	return out;
}

char const Map_INI[] =
	"[VoiceOvers]\r\nSOVStartup=7\r\nWinningThreshold=3\r\nMegaWinningThreshold=4\r\nLosingThreshold=1\r\n"
	"MegaLosingThreshold=-2\r\n"
	"[LAYOUTS]\r\n0=LayZ\r\n1=LayA\r\n"
	"[LayA]\r\nSOVTarget=target.shp\r\nSOVTargetDividingFrame=12\r\n"
	"[LayZ]\r\nSOVTarget=other.shp\r\nSOVTargetDividingFrame=99\r\n"
	"[MAPS]\r\n2=MapA\r\n"
	"[MapA]\r\nSOV=SideA\r\n"
	"[SideA]\r\nArt_640=ArtA\r\n"
	"[ArtA]\r\nSize=400,300\r\nSideBarSize=0,0\r\nHelpBarSize=0,0\r\nTextRect=10,20,30,40\r\n"
	"TooltipRect=1,2,3,4\r\nTitleRect=50,60,70,80\r\nBackTextRect=5,6,7,8\r\nBackButtonRectangle=10,10,20,20\r\n"
	"BackButton=button.shp\r\nBackButtonNormalFrame=3\r\nBackButtonDepressedFrame=4\r\n";

struct Stage
{
	// Surfaces with memory: the back button's overlay is drawn on them.
	BSurface Hidden{640, 480};
	BSurface Alternate{640, 480};
	BSurface Primary{640, 480};
	struct Unset
	{
		~Unset()
		{
			DSurface::Hidden = nullptr;
			DSurface::Alternate = nullptr;
			DSurface::Primary = nullptr;
		}
	} Surfaces;
	Mouse Pointer;
	BitFont Font;
	InputManagerClass Input;
	int Width = Drawing::RenderWidth;

	Stage()
	{
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = &Pointer;
		BitFont::Instance = &Font;
		InputManagerClass::Instance = &Input;
		Drawing::RenderWidth = 640;
	}

	~Stage()
	{
		Drawing::RenderWidth = Width;
		WWMouseClass::Instance = nullptr;
		BitFont::Instance = nullptr;
		InputManagerClass::Instance = nullptr;
	}
};

struct Tour
{
	rc_ptr<WDTState> Holder;
	rc_ptr<CampaignProperties> Properties;
	Campaign * Owner = nullptr;
	rc_ptr<Campaign> Hold;

	Tour(int cells, int turns, unsigned char const * rows)
	{
		Holder.Assign(Make_State(cells, turns, rows));
		CampaignProperties::Make(&Properties, Holder);
		Owner = new Campaign;
		Hold.Assign(Owner);
		Owner->Properties.Assign(Properties.Pointer);
		History::Make(&Owner->Past, Holder);
		Owner->unknown_44 = 3;
		Owner->Section = Wstring("W27B22");
	}
};

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

MSBitPrintAnim * Text_Anim(Selection const & screen, std::string const & text)
{
	for (int i = 0; i < screen.Anims.Count; ++i) {
		auto * const anim = dynamic_cast<MSBitPrintAnim *>(screen.Anims.Items[i]);
		if (anim != nullptr && Narrow(anim->Text) == text) {
			return anim;
		}
	}
	return nullptr;
}

void TestConstructor(Stage & stage)
{
	unsigned char const rows[4] = {1, 2, 2, 2};
	Tour tour(2, 2, rows);
	// The colour: 0x00FF8040 packed 5-6-5 is 0x441F (red 0x40 >> 3 << 11,
	// green 0x80 >> 2 << 5, blue 0xFF >> 3).
	unsigned const color = OwnerDraw::PrimaryTextColor;
	int const shifts[6] = {Drawing::RedShiftLeft, Drawing::RedShiftRight, Drawing::GreenShiftLeft,
		Drawing::GreenShiftRight, Drawing::BlueShiftLeft, Drawing::BlueShiftRight};
	OwnerDraw::PrimaryTextColor = 0x00FF8040u;
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	stage.Font.SetColor(0x1234);
	Unsorted::UserInputLocked = true;
	int const held = tour.Owner->RefCount;
	CSFString const * const mark = StringTable::LastLoadedString;
	{
		Selection screen(tour.Hold, 1); // 0x76C290
		Check("made: the campaign held", screen.CampaignRef.Pointer == tour.Owner && tour.Owner->RefCount == held + 1);
		Check("made: the side's announcer, its startup voices", screen.Announcer.Side == 3
			&& screen.Announcer.Startup.Count == 1 && screen.Announcer.Startup.Items[0] == 7);
		Check("made: the thresholds", screen.WinningThreshold == 3 && screen.MegaWinningThreshold == 4
			&& screen.LosingThreshold == 1 && screen.MegaLosingThreshold == -2);
		Check("made: the defaults", !screen.Skip && screen.LastMouse.X == -1 && screen.LastMouse.Y == -1
			&& screen.HoverState == -1 && screen.Hovered == -1 && screen.Shown.Pointer == nullptr
			&& screen.Chosen.Pointer == nullptr);
		Check("made: the current turn", screen.Turn == 1);
		auto const * const map = screen.Layout();
		Check("made: the map of key Is_Europe, the entry and the side", map != nullptr && map->unknown_08 == 2
			&& map->unknown_0C == 1 && map->Side == 3);
		Check("made: the map loaded (origin 120, 90)", map != nullptr && map->Origin.X == 120 && map->Origin.Y == 90
			&& Same(map->BackButtonRect, 130, 100, 20, 20));
		Check("made: the layout of key 1", Narrow(screen.Target->Name) == "target.shp" && screen.TargetDividingFrame == 12
			&& screen.ZoomingTarget == nullptr);
		Check("made: a font and an empty shown state", screen.Font != nullptr && screen.ShownState.Pointer != nullptr
			&& static_cast<State *>(screen.ShownState.Pointer)->Row == nullptr);
		Check("made: the old colour kept", screen.OldColor == 0x1234);
		Check("made: the colour packed", stage.Font.SetColor(0x441F) == 0x441F);
		MSBitPrintAnim * const title = Text_Anim(screen, "MISSING:'GUI:PlayWDT'");
		MSBitPrintAnim * const back = Text_Anim(screen, "MISSING:'TXT_BACK'");
		Check("made: the title in the title box, kept", title != nullptr && title->Keep
			&& Same(title->Box, 170, 150, 70, 80));
		Check("made: the back text in its box, kept", back != nullptr && back->Keep && Same(back->Box, 125, 96, 7, 8));
		Check("made: the two texts asked for", Asked_Since(mark) == std::vector<std::string>{"GUI:PlayWDT", "TXT_BACK"});
		Check("made: shown (input unlocked)", !Unsorted::UserInputLocked);
	}
	Check("gone: the campaign released", tour.Owner->RefCount == held);
	Check("gone: the old colour back", stage.Font.SetColor(0) == 0x1234);
	OwnerDraw::PrimaryTextColor = color;
	Drawing::RedShiftLeft = shifts[0];
	Drawing::RedShiftRight = shifts[1];
	Drawing::GreenShiftLeft = shifts[2];
	Drawing::GreenShiftRight = shifts[3];
	Drawing::BlueShiftLeft = shifts[4];
	Drawing::BlueShiftRight = shifts[5];
}

void TestReview(Stage &)
{
	// Three turns: entry 1 last saw day 0 (all three played), entry 0 day 2.
	unsigned char const rows[6] = {1, 1, 2, 1, 2, 2};
	Tour tour(2, 3, rows);
	tour.Owner->LastDay[0] = 2;
	tour.Owner->LastDay[1] = 0;
	int const held = tour.Owner->RefCount;
	CSFString const * mark = StringTable::LastLoadedString;
	Selection::Review(tour.Hold, 1); // 0x76ECD0
	Check("review 1: made, then three turns played", Asked_Since(mark) == std::vector<std::string>{"GUI:PlayWDT",
		"TXT_BACK", "WDT:ReviewingHistory", "WDT:ReviewingHistoryDay", "WDT:ReviewingHistory",
		"WDT:ReviewingHistoryDay", "WDT:ReviewingHistory", "WDT:ReviewingHistoryDay"});
	Check("review 1: the screen gone", tour.Owner->RefCount == held);
	mark = StringTable::LastLoadedString;
	Selection::Review(tour.Hold, 0);
	Check("review 0: one turn", Asked_Since(mark) == std::vector<std::string>{"GUI:PlayWDT", "TXT_BACK",
		"WDT:ReviewingHistory", "WDT:ReviewingHistoryDay"});
	Check("review: not marked read", tour.Owner->LastDay[0] == 2 && tour.Owner->LastDay[1] == 0);
}

void TestChoose(Stage & stage)
{
	int const option = SessionClass::Instance.unknown_08;
	SessionClass::Instance.unknown_08 = 77;
	CSFString const * mark = StringTable::LastLoadedString;
	rc_ptr<Campaign> const none;
	Check("choose nothing: false", !Selection::Choose(none, 0)); // 0x76ED10
	Check("choose nothing: no screen made", Asked_Since(mark).empty());

	unsigned char const rows[4] = {1, 2, 2, 2};
	Tour tour(2, 2, rows);
	tour.Owner->LastDay[1] = 1; // today: nothing replayed
	std::remove("WDTHist.ini");
	// Over the back button (130 .. 149, 100 .. 119), then let go there.
	stage.Pointer.Script = {{135, 105, 0}, {135, 105, 0x801}};
	stage.Pointer.Next = 0;
	stage.Pointer.Asked = 0;
	mark = StringTable::LastLoadedString;
	Check("choose back: false", !Selection::Choose(tour.Hold, 1));
	Check("choose back: made, prompted, selected, the back hint", Asked_Since(mark) == std::vector<std::string>{
		"GUI:PlayWDT", "TXT_BACK", "WDT:TerritorySelectToolTip", "WDT:TerritorySelectToolTip",
		"WOL:WDTTerritoryBack"});
	Check("choose back: two loops", stage.Pointer.Asked == 2);
	Check("choose back: the turn shown and marked read", tour.Owner->LastDay[1] == 1 && ::access("WDTHist.ini", F_OK) == 0);
	Check("choose back: the session's options left", SessionClass::Instance.unknown_08 == 77);
	std::remove("WDTHist.ini");
	stage.Pointer.Script.clear();
	SessionClass::Instance.unknown_08 = option;
}

} // namespace

int main()
{
	::mkdir("w27b22_wdtscreens.d", 0755);
	if (::chdir("w27b22_wdtscreens.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	Write("WDTMAPMD.INI", Map_INI);
	Write_Shape("target.shp", 40);
	Write_Shape("button.shp", 6); // the screens write its frame unchecked; empty frames
	{
		// The button's palette (the default name): it is drawn through it.
		std::vector<unsigned char> const palette(768, 0);
		if (std::FILE * const file = std::fopen("sdbtnanm.pal", "wb")) {
			std::fwrite(palette.data(), 1, palette.size(), file);
			std::fclose(file);
		}
	}
	Install_String_Table();
	{
		Stage stage;
		TestConstructor(stage);
		TestReview(stage);
		TestChoose(stage);
	}
	std::remove("WDTMAPMD.INI");
	std::remove("target.shp");
	std::remove("button.shp");
	std::remove("sdbtnanm.pal");
	::chdir("..");
	if (failures == 0) {
		std::printf("w27b22_wdtscreens: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
