// The World Domination Tour selection screen's turns and territories
// (wave 27, batch b22; wol/wdtselection.cpp) on a test-made screen (the
// stage of w24w_wdtselection_test): Show_State (0x76D4D0), Show_Territory
// (0x76DAD0), Show_Turn (0x76E2F0), Play_Turns (0x76E4F0), Review_History
// (0x76E750), Replay (0x76E8B0) and Select (0x76CDA0). Expected values by
// hand from the disassembly. The string table holds one unrelated label,
// so every text is "MISSING:'<label>'" and names the label the code asked
// for; the announcer's lists hold one number each, so each announcement
// queues a known sound (side 3: "WWD-SovietNN"). Shapes are test-written
// files of empty frames (40 for the target, so the frame setters keep
// what they are given). A tour state's row value 0 is owner 1 (in
// dispute), 1 owner 2 (Allied), 2 owner 3 (Soviet); Current_Turn is the
// number of turns less one.
// VERIFIES 0x76D4D0
// VERIFIES 0x76DAD0
// VERIFIES 0x76E2F0
// VERIFIES 0x76E4F0
// VERIFIES 0x76E750
// VERIFIES 0x76E8B0
// VERIFIES 0x76CDA0
#include "bitfont/bitfont.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "runtime/fixes.h"
#include "shell/mapselect.h"
#include "shell/msanim.h"
#include "shell/msengine.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"
#include "wol/wdt.h"
#include "wol/wdtvoices.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using WorldDominationTour::Campaign;
using WorldDominationTour::CampaignProperties;
using WorldDominationTour::Conflict;
using WorldDominationTour::History;
using WorldDominationTour::Selection;
using WorldDominationTour::SelectionLayout;
using WorldDominationTour::State;
using WorldDominationTour::Territory;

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

// A shape file of `frames` empty frames (an 8-byte header, 24 bytes a frame).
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

MSOverlayAnim * NoFramesOverlay()
{
	Write_Shape("none.shp", 0);
	MSOverlayAnim * const anim = new MSOverlayAnim(Wstring("none.shp"), 0, 0, nullptr, 0, nullptr, true, 0, false);
	std::remove("none.shp");
	return anim;
}

struct Recorder : Surface
{
	Recorder(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	bool CopyFromPart(RectangleStruct const *, Surface *, RectangleStruct const *, bool, bool) override
	{
		return true;
	}
};

// A click picture: the pixel at (x, y) is x + 10 * y.
struct ClickSurface : Surface
{
	ClickSurface(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	unsigned GetPixel(Point2D const * point) override { return static_cast<unsigned>(point->X + 10 * point->Y); }
};

// A mouse that walks a script: each GetY (asked first each loop) moves to
// the next step and puts its key, if any, into the input queue.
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
	state->Grid = static_cast<unsigned char **>(::operator new(turns * sizeof(unsigned char *)));
	for (int row = 0; row < turns; ++row) {
		state->Grid[row] = static_cast<unsigned char *>(::operator new(cells));
		std::memcpy(state->Grid[row], rows + row * cells, cells);
	}
	return state;
}

std::string Narrow(WideWstring const & text)
{
	std::string out;
	if (WideChar const * p = text.PeekBuffer()) {
		for (; *p != 0; ++p) {
			out += static_cast<char>(*p);
		}
	}
	return out;
}

std::string Narrow(Wstring const & text)
{
	return text.PeekBuffer() != nullptr ? std::string(text.PeekBuffer()) : std::string();
}

std::string Missing(char const * label)
{
	return std::string("MISSING:'") + label + "'";
}

std::string Hint(Selection const & screen)
{
	return screen.HintText != nullptr ? Narrow(screen.HintText->Text) : std::string("<none>");
}

std::string Name(Selection const & screen)
{
	return screen.NameText != nullptr ? Narrow(screen.NameText->Text) : std::string("<none>");
}

// The sounds queued, in order.
std::vector<std::string> Queued(Selection const & screen)
{
	std::vector<std::string> out;
	auto const & queue = screen.Announcer.Queue;
	for (int i = 0; i < queue.Count; ++i) {
		out.push_back(Narrow(queue.Items[i]));
	}
	return out;
}

void Forget_Voices(Selection & screen)
{
	screen.Announcer.Queue.Clear();
	screen.Announcer.Pending = 0;
	screen.Announcer.Idle = true;
}

std::string Soviet(int number)
{
	char text[32];
	std::snprintf(text, sizeof text, "WWD-Soviet%02d", number);
	return text;
}

// The announcer of side 3 with one number in every list: kind k's voice of
// outcome o is 10 * k + 2 * o + 1, its emphasis 10 * k + 2 * o + 2; the
// Startup list 7, TerritorySelect 8.
void Fill_Voices(Selection & screen)
{
	auto & voices = screen.Announcer;
	voices.Side = 3;
	for (int kind = 0; kind < 6; ++kind) {
		for (int list = 0; list < 6; ++list) {
			char number[8];
			std::snprintf(number, sizeof number, "%d", 10 * kind + list + 1);
			WorldDominationTour::Voices::Read_Numbers(Wstring(number), voices.Kinds[kind].Lists[list]);
		}
	}
	WorldDominationTour::Voices::Read_Numbers(Wstring("7"), voices.Startup);
	WorldDominationTour::Voices::Read_Numbers(Wstring("8"), voices.TerritorySelect);
}

int Voice(int kind, int outcome) { return 10 * kind + 2 * outcome + 1; }
int Emphasis(int kind, int outcome) { return 10 * kind + 2 * outcome + 2; }

// A string table with one label of its own: every label asked for is
// missing.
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

struct Stage
{
	Recorder Hidden{640, 480};
	Recorder Alternate{640, 480};
	Recorder Primary{640, 480};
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
	ClickSurface Click{40, 10};
	SelectionLayout Layout;

	Stage()
	{
		DSurface::Hidden = &Hidden;
		DSurface::Alternate = &Alternate;
		DSurface::Primary = &Primary;
		DSurface::IsFocused = true;
		WWMouseClass::Instance = &Pointer;
		BitFont::Instance = &Font;
		InputManagerClass::Instance = &Input;
		Layout.RefCount = 1;
		Layout.BackButton = NoFramesOverlay();
		Layout.NormalFrame = 3;
		Layout.DepressedFrame = 4;
		Layout.Origin = Point2D{100, 50};
		Layout.ClickMap = &Click;
		Layout.BackButtonRect = RectangleStruct(300, 300, 20, 20);
	}

	~Stage()
	{
		Layout.Territories.Clear();
		MSOverlayAnim * const button = Layout.BackButton;
		Layout.BackButton = nullptr;
		delete button;
		Layout.ClickMap = nullptr;
		WWMouseClass::Instance = nullptr;
		BitFont::Instance = nullptr;
		InputManagerClass::Instance = nullptr;
	}

	// Territories 0 .. count - 1, named "T0" .., targets at (10 * i, 5 * i).
	std::vector<Territory *> Territories(int count)
	{
		Layout.Territories.Clear();
		Layout.Territories.SetCapacity(count, nullptr);
		std::vector<Territory *> made;
		for (int i = 0; i < count; ++i) {
			auto * const territory = new Territory;
			territory->Index = i;
			char16_t const name[3] = {u'T', static_cast<char16_t>(u'0' + i), 0};
			territory->unknown_0C = WideWstring(name);
			territory->Target = Point2D{10 * i, 5 * i};
			Layout.Territories.Items[i].Assign(territory);
			made.push_back(territory);
		}
		Layout.Territories.Count = count;
		return made;
	}
};

// A tour of `turns` rows of `cells` for side 3.
struct Tour
{
	rc_ptr<WDTState> Holder;
	rc_ptr<CampaignProperties> Properties;
	Campaign * Owner = nullptr;
	rc_ptr<Campaign> Hold; // the tour's own reference: screens come and go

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

	rc_ptr<State> At(unsigned turn) const
	{
		rc_ptr<State> state;
		static_cast<History *>(Owner->Past.Pointer)->Get_State(&state, turn);
		return state;
	}
};

void Attach(Selection & screen, Stage & stage, Tour & tour)
{
	screen.MapPointer.Assign(&stage.Layout);
	screen.CampaignRef.Assign(tour.Owner);
	State::Make(&screen.ShownState); // the constructor's empty state
	Fill_Voices(screen);
}

// Target art from the layout reader: "<prefix>Target" names a shape of 40
// frames, the zooming target `zoom` (absent when null), dividing frame 12.
void Set_Targets(Selection & screen, char const * zoom)
{
	INIClass ini;
	ini.WriteString("L", "SOVTarget", "target.shp");
	if (zoom != nullptr) {
		ini.WriteString("L", "SOVZoomingTarget", zoom);
	}
	ini.WriteString("L", "SOVTargetDividingFrame", "12");
	Wstring section("L");
	screen.Load_Layout(ini, section);
}

bool Frames(MSShapeAnim const * label, unsigned frame, unsigned first, unsigned last)
{
	return label != nullptr && label->Frame == frame && label->FirstFrame == first && label->LastFrame == last;
}

MSShapeAnim * New_Label()
{
	return new MSShapeAnim(Wstring("target.shp"), 0, 0, nullptr, 5, true, 0x200);
}

bool Holds(MSEngine const & engine, MSAnim const * anim)
{
	for (int i = 0; i < engine.Anims.Count; ++i) {
		if (engine.Anims.Items[i] == anim) {
			return true;
		}
	}
	return false;
}

void TestShowTerritory(Stage & stage)
{
	// Owners at the shown state: T0 1 (in dispute), T1 2, T2 3, T3 0.
	unsigned char const rows[4] = {0, 1, 2, 9};
	Tour tour(4, 1, rows);
	Selection screen;
	Attach(screen, stage, tour);
	std::vector<Territory *> const t = stage.Territories(4);
	screen.ShownState.Assign(tour.At(0).Pointer);
	screen.TargetDividingFrame = 12;
	screen.Turn = 5; // not the current turn (0): no conflict looked for

	rc_ptr<Territory> one;
	one.Assign(t[1]);
	Check("territory: none shown before, false", !screen.Show_Territory(one)); // 0x76DAD0
	Check("territory T1: shown", screen.Shown.Pointer == t[1]);
	Check("territory T1: the Allied hint", Hint(screen) == Missing("WDT:AlliedHeldTooltip"));
	Check("territory T1: prefix, name, suffix", Name(screen) == Missing("WDT:TerritoryPrefix") + "T1"
		+ Missing("WDT:TerritorySuffix"));
	Check("territory T1: kind 3, another side's (1)", Queued(screen) == std::vector<std::string>{Soviet(Voice(3, 1))});
	Check("territory T1: the same again answers Chosen (none)", !screen.Show_Territory(one)
		&& screen.Shown.Pointer == t[1]);

	struct Case
	{
		int Index;
		char const * Hint;
		int Outcome;
	};
	Case const cases[] = {
		{0, "WDT:TerritorySelDispToolTip", 2},
		{2, "WDT:SovietHeldTooltip", 0},
		{3, "WDT:TerritorySelectToolTip", 2},
	};
	for (Case const & c : cases) {
		Forget_Voices(screen);
		rc_ptr<Territory> next;
		next.Assign(t[c.Index]);
		screen.Show_Territory(next);
		char what[96];
		std::snprintf(what, sizeof what, "territory T%d: hint %s, outcome %d", c.Index, c.Hint, c.Outcome);
		Check(what, Hint(screen) == Missing(c.Hint) && Queued(screen) == std::vector<std::string>{Soviet(Voice(3, c.Outcome))});
	}

	// The current turn with a conflict over T1: chosen, its options added to
	// the name, the label lit (last frame -1, kept at 39 by 40 frames;
	// first and frame the dividing one).
	Write_Shape("target.shp", 40);
	screen.Turn = 0;
	rc_ptr<WDTTerritory> target;
	WDTTerritory::Make(&target);
	static_cast<WDTTerritory *>(target.Pointer)->Key = 1;
	rc_ptr<Conflict> other;
	rc_ptr<Conflict> conflict;
	{
		rc_ptr<WDTTerritory> elsewhere;
		WDTTerritory::Make(&elsewhere);
		static_cast<WDTTerritory *>(elsewhere.Pointer)->Key = 3;
		Conflict::Make(&other, elsewhere);
	}
	Conflict::Make(&conflict, target);
	tour.Owner->Conflicts.SetCapacity(2, nullptr);
	tour.Owner->Conflicts.Items[0].Assign(other.Pointer);
	tour.Owner->Conflicts.Items[1].Assign(conflict.Pointer);
	tour.Owner->Conflicts.Count = 2;
	MSShapeAnim * const label = New_Label();
	t[1]->Label = label;
	label->SetFrame(5);
	Check("chosen: true", screen.Show_Territory(one));
	Check("chosen: the conflict over T1", screen.Chosen.Pointer == conflict.Pointer);
	WideWstring const options = static_cast<Conflict *>(conflict.Pointer)->Options_Text();
	Check("chosen: the options after the suffix", Name(screen) == Missing("WDT:TerritoryPrefix") + "T1"
		+ Missing("WDT:TerritorySuffix") + Narrow(options));
	Check("chosen: the label lit", Frames(label, 12, 12, 39));

	// Away to nothing: Chosen dropped, the label back to its first part,
	// the prompt again, the TerritorySelect voice; the answer is whether
	// something was chosen on entry.
	Forget_Voices(screen);
	rc_ptr<Territory> const none;
	Check("none: true (chosen on entry)", screen.Show_Territory(none));
	Check("none: nothing shown or chosen", screen.Shown.Pointer == nullptr && screen.Chosen.Pointer == nullptr);
	Check("none: the label dark", Frames(label, 0, 0, 11));
	Check("none: the prompt", Hint(screen) == Missing("WDT:TerritorySelectToolTip"));
	Check("none: the TerritorySelect voice", Queued(screen) == std::vector<std::string>{Soviet(8)});
	Check("none: again, false", !screen.Show_Territory(none));

	t[1]->Label = nullptr;
	delete label;
	tour.Owner->Conflicts.Clear();
	std::remove("target.shp");
}

void TestShowState(Stage & stage)
{
	// Turn 0: T0 2, T1 2, T2 3; turn 1: T0 1, T1 3, T2 3.
	unsigned char const rows[6] = {1, 1, 2, 0, 2, 2};
	Tour tour(3, 2, rows);
	Selection screen;
	Attach(screen, stage, tour);
	std::vector<Territory *> const t = stage.Territories(3);
	Write_Shape("target.shp", 40);
	Set_Targets(screen, "zoom.shp"); // no zoom file
	screen.ShownState.Assign(tour.At(0).Pointer);
	for (Territory * territory : t) {
		territory->Overlay = NoFramesOverlay();
		territory->Overlay->Frame = 9;
	}
	// T2 holds a label already: taken and removed first.
	MSShapeAnim * const old = New_Label();
	screen.Add(old);
	t[2]->Label = old;
	int const before = screen.Anims.Count;
	stage.Input.Put(0x41);
	rc_ptr<State> const next = tour.At(1);
	screen.Show_State(next, true, false); // 0x76D4D0
	// (Removing deletes it; the new label may take its address.)
	Check("state: the old label taken", t[2]->Label == nullptr && (old == t[0]->Label || !Holds(screen, old)));
	Check("state: the changed owners shown (1: frame 3, 3: frame 1)", t[0]->Overlay->Frame == 3
		&& t[1]->Overlay->Frame == 1 && t[2]->Overlay->Frame == 9);
	Check("state: the input polled", stage.Input.Check() == 0 && !screen.Skip);
	MSShapeAnim * const label = t[0]->Label;
	Check("state: a label for the one in dispute", label != nullptr && t[1]->Label == nullptr);
	Check("state: at the origin plus its target", label != nullptr && label->X == 100 && label->Y == 50);
	Check("state: its first part", Frames(label, 0, 0, 11));
	Check("state: added (one out, one in)", Holds(screen, label) && screen.Anims.Count == before);
	Check("state: shown", screen.ShownState.Pointer == next.Pointer);

	// Without targets: owners only; nothing changed, nothing polled.
	stage.Input.Put(0x41);
	screen.Show_State(next, false, false);
	Check("state again: the label taken, none made", t[0]->Label == nullptr && !Holds(screen, label));
	Check("state again: nothing changed, the input left", stage.Input.Check() != 0);
	stage.Input.Get();

	// Turn 0 to 1 again with Skip set and a zoom file: the zoom made and
	// deleted, not added; the label still added.
	Write_Shape("zoom.shp", 2);
	screen.Skip = true;
	screen.ShownState.Assign(tour.At(0).Pointer);
	int const count = screen.Anims.Count;
	screen.Show_State(next, true, false);
	MSShapeAnim * const again = t[0]->Label;
	Check("skip: the owners shown", t[0]->Overlay->Frame == 3 && t[1]->Overlay->Frame == 1);
	Check("skip: the label added, the zoom not", again != nullptr && Holds(screen, again)
		&& screen.Anims.Count == count + 1);
	screen.Remove_Labels();

	for (Territory * territory : t) {
		delete territory->Overlay;
		territory->Overlay = nullptr;
	}
	std::remove("target.shp");
	std::remove("zoom.shp");
}

void TestReplay(Stage & stage)
{
	// Six territories over five turns; side 3 counts the 2s:
	// turn 0: 3, turn 1: 0, turn 2: 6, turn 3: 4, turn 4: 2.
	unsigned char const rows[30] = {
		2, 2, 2, 1, 1, 1,
		1, 1, 1, 1, 1, 1,
		2, 2, 2, 2, 2, 2,
		2, 2, 2, 2, 1, 1,
		2, 2, 1, 1, 1, 1,
	};
	Tour tour(6, 5, rows);
	Selection screen;
	Attach(screen, stage, tour);
	stage.Territories(0);
	screen.Skip = true; // Play_Turns ends at once: true, so Replay answers false
	screen.MegaWinningThreshold = 6;
	screen.MegaLosingThreshold = 0;
	screen.WinningThreshold = 5;
	screen.LosingThreshold = 1;
	struct Case
	{
		int From;
		int To;
		int Outcome;
		bool Emphasis;
	};
	Case const cases[] = {
		{2, 1, 1, true},  // -6: a loss, below -3
		{2, 4, 1, true},  // -4: a loss, below -3
		{3, 4, 1, false}, // -2: a loss, not below -3, 2 above the mega loss
		{1, 2, 0, true},  // +6: a win, above 3
		{1, 3, 0, true},  // +4: a win, above 3
		{4, 3, 0, false}, // +2: a win, 4 under the mega win
		{0, 2, 0, true},  // +3: a win, 6 at the mega win
		{0, 3, 2, false}, // +1: neither; turn 3 (4 held) neither
		{4, 0, 2, false}, // +1: neither; turn 0 (3 held) neither
		{3, 3, 2, false}, // 0: neither
	};
	for (Case const & c : cases) {
		Forget_Voices(screen);
		bool const answer = screen.Replay(c.From, c.To); // 0x76E8B0
		std::vector<std::string> expected{Soviet(Voice(1, c.Outcome))};
		if (c.Emphasis) {
			expected.push_back(Soviet(Emphasis(1, c.Outcome)));
		}
		char what[64];
		std::snprintf(what, sizeof what, "replay %d to %d", c.From, c.To);
		Check(what, !answer && Queued(screen) == expected);
	}
	// 0 to 1 is -3, not below -3: the emphasis only at the mega loss.
	{
		Forget_Voices(screen);
		screen.MegaLosingThreshold = -1;
		screen.Replay(0, 1);
		Check("replay -3 above the mega loss: no emphasis", Queued(screen) == std::vector<std::string>{Soviet(Voice(1, 1))});
		Forget_Voices(screen);
		screen.MegaLosingThreshold = 0;
		screen.Replay(0, 1);
		Check("replay -3 at the mega loss: emphasis", Queued(screen)
			== std::vector<std::string>{Soviet(Voice(1, 1)), Soviet(Emphasis(1, 1))});
		// Neither way with a mega loss at the end: Outcome's emphasis.
		Forget_Voices(screen);
		screen.LosingThreshold = 4;
		screen.MegaLosingThreshold = 4;
		screen.Replay(0, 3); // +1, turn 3 holds 4: a mega loss
		Check("replay neither, a mega loss: emphasis", Queued(screen)
			== std::vector<std::string>{Soviet(Voice(1, 2)), Soviet(Emphasis(1, 2))});
	}
}

void TestPlayTurns(Stage & stage)
{
	unsigned char const rows[6] = {1, 1, 0, 2, 2, 2};
	Tour tour(3, 2, rows);
	Selection screen;
	Attach(screen, stage, tour);
	std::vector<Territory *> const t = stage.Territories(3);
	Check("turns: from after to, true", screen.Play_Turns(2, 1) && screen.NameText == nullptr); // 0x76E4F0

	stage.Input.Put(0x1B);
	Check("turns: escape first, true", screen.Play_Turns(0, 1) && screen.Skip && screen.NameText == nullptr);
	screen.Skip = false;

	screen.ShownState.Assign(tour.At(0).Pointer);
	Check("turns: played through, false", !screen.Play_Turns(0, 1));
	Check("turns: the last day named", Name(screen) == Missing("WDT:ReviewingHistory") + "\n"
		+ Missing("WDT:ReviewingHistoryDay") + " 02");
	Check("turns: the last state shown", screen.ShownState.Pointer != nullptr
		&& static_cast<State *>(screen.ShownState.Pointer)->Owner(2) == 3);
	Check("turns: no labels without targets", t[0]->Label == nullptr && t[2]->Label == nullptr);
}

void TestReviewHistory(Stage & stage)
{
	struct Case
	{
		int Held;
		int MegaWin;
		int MegaLose;
		int Outcome;
		bool Emphasis;
	};
	// Day 0 of 31 territories holds `Held` 2s.
	Case const cases[] = {
		{30, 30, 0, 0, true},   // a mega win of 30 or more
		{29, 29, 0, 0, false},  // a mega win under 30
		{5, 29, 4, 2, true},    // above the mega loss: neither, emphasised
		{4, 29, 4, 1, false},   // at the mega loss, above 0
		{0, 29, 4, 1, true},    // none held
	};
	for (Case const & c : cases) {
		std::vector<unsigned char> rows(31 * 3, 1);
		for (int i = 0; i < c.Held; ++i) {
			rows[i] = 2;
		}
		Tour tour(31, 3, rows.data());
		Selection screen;
		Attach(screen, stage, tour);
		stage.Territories(0);
		screen.MegaWinningThreshold = c.MegaWin;
		screen.MegaLosingThreshold = c.MegaLose;
		tour.Owner->LastDay[1] = 0;
		stage.Input.Put(0x1B); // Play_Turns stops at once
		screen.Review_History(1); // 0x76E750
		std::vector<std::string> expected{Soviet(Voice(0, c.Outcome))};
		if (c.Emphasis) {
			expected.push_back(Soviet(Emphasis(0, c.Outcome)));
		}
		char what[64];
		std::snprintf(what, sizeof what, "review: %d held", c.Held);
		Check(what, Queued(screen) == expected && screen.Skip && screen.NameText == nullptr);
	}

	// At most eight days back: from day 2 of 11 turns (turn 10), not day 0.
	std::vector<unsigned char> rows(31 * 11, 1);
	for (int i = 0; i < 31; ++i) {
		rows[2 * 31 + i] = 2; // day 2: all 31 held
	}
	Tour tour(31, 11, rows.data());
	Selection screen;
	Attach(screen, stage, tour);
	stage.Territories(0);
	screen.MegaWinningThreshold = 31;
	tour.Owner->LastDay[0] = 0;
	stage.Input.Put(0x1B);
	screen.Review_History(0);
	Check("review: eight days back", Queued(screen)
		== std::vector<std::string>{Soviet(Voice(0, 0)), Soviet(Emphasis(0, 0))});
}

void TestShowTurn(Stage & stage)
{
	// Three turns of four; side 3 holds 1, 2, 4 of them.
	unsigned char const rows[12] = {2, 1, 1, 1, 2, 2, 0, 1, 2, 2, 2, 2};
	std::remove("WDTHist.ini");
	{
		Tour tour(4, 3, rows);
		Selection screen;
		Attach(screen, stage, tour);
		std::vector<Territory *> const t = stage.Territories(4);
		Write_Shape("target.shp", 40);
		Set_Targets(screen, nullptr);
		screen.WinningThreshold = 4;
		screen.MegaWinningThreshold = 4;
		tour.Owner->LastDay[2] = 2;
		tour.Owner->CampaignID = 0;
		screen.Show_Turn(2); // 0x76E2F0
		Check("turn: today's outcome, a mega win (kind 2)", Queued(screen)
			== std::vector<std::string>{Soviet(Voice(2, 0)), Soviet(Emphasis(2, 0))});
		Check("turn: no name", screen.NameText == nullptr);
		Check("turn: today's state shown", screen.ShownState.Pointer != nullptr
			&& static_cast<State *>(screen.ShownState.Pointer)->Owner(3) == 3);
		Check("turn: marked read", tour.Owner->LastDay[2] == 2 && ::access("WDTHist.ini", F_OK) == 0);
		Check("turn: no labels (none in dispute)", t[0]->Label == nullptr);
	}
	std::remove("WDTHist.ini");
	{
		// Day 0 to 2: replayed (+3: a win, kind 1); escape ends the turns
		// at once, so nothing was played and the labels show anyway.
		unsigned char const rows2[12] = {2, 1, 1, 1, 0, 2, 2, 1, 0, 2, 2, 2};
		Tour tour(4, 3, rows2);
		Selection screen;
		Attach(screen, stage, tour);
		std::vector<Territory *> const t = stage.Territories(4);
		Write_Shape("target.shp", 40);
		Set_Targets(screen, nullptr);
		screen.MegaWinningThreshold = 9;
		tour.Owner->LastDay[1] = 0;
		stage.Input.Put(0x1B);
		screen.Show_Turn(1);
		Check("turn replayed: kind 1, a win", Queued(screen) == std::vector<std::string>{Soviet(Voice(1, 0))});
		Check("turn replayed: the one in dispute labelled", t[0]->Label != nullptr && t[1]->Label == nullptr);
		Check("turn replayed: marked read", tour.Owner->LastDay[1] == 2);
		screen.Remove_Labels();
	}
	std::remove("WDTHist.ini");
	std::remove("target.shp");
}

void TestSelect(Stage & stage)
{
	// T0 Allied, T1 in dispute, T2 Soviet.
	unsigned char const rows[3] = {1, 0, 2};
	Tour tour(3, 1, rows);
	WideChar const description[] = {u'D', u'e', u's', u'c', 0};
	static_cast<CampaignProperties *>(tour.Properties.Pointer)->LongDescription = WideWstring(description);
	{
		Selection screen;
		Attach(screen, stage, tour);
		stage.Territories(3);
		screen.ShownState.Assign(tour.At(0).Pointer);
		screen.Turn = 7; // nothing can be chosen
		stage.Layout.Hover = false;
		stage.Layout.Pressed = true;
		// Over T2, over the back button, then the button let go there.
		stage.Pointer.Script = {{102, 50, 0}, {305, 305, 0}, {306, 306, 0x801}};
		stage.Pointer.Next = 0;
		rc_ptr<Territory> const picked = screen.Select(); // 0x76CDA0
		Check("select back: nothing picked", picked.Pointer == nullptr);
		Check("select back: three loops", stage.Pointer.Asked == 3);
		Check("select back: the button let go, hovered", !stage.Layout.Pressed && stage.Layout.Hover);
		Check("select back: the map left", screen.Hovered == -1 && screen.Shown.Pointer == nullptr
			&& screen.HoverState == 2);
		Check("select back: the last move kept, not the key's", screen.LastMouse.X == 305 && screen.LastMouse.Y == 305);
		Check("select back: the back hint", Hint(screen) == Missing("WOL:WDTTerritoryBack"));
		Check("select back: the description named", Name(screen) == "Desc");
		Check("select back: the TerritorySelect voice last", Queued(screen).back() == Soviet(8));
	}
	stage.Layout.Hover = false;
	{
		// Over T1, then a click on T1 with its conflict: picked.
		Selection screen;
		Attach(screen, stage, tour);
		std::vector<Territory *> const t = stage.Territories(3);
		screen.ShownState.Assign(tour.At(0).Pointer);
		screen.Turn = 0;
		rc_ptr<WDTTerritory> target;
		WDTTerritory::Make(&target);
		static_cast<WDTTerritory *>(target.Pointer)->Key = 1;
		rc_ptr<Conflict> conflict;
		Conflict::Make(&conflict, target);
		tour.Owner->Conflicts.SetCapacity(1, nullptr);
		tour.Owner->Conflicts.Items[0].Assign(conflict.Pointer);
		tour.Owner->Conflicts.Count = 1;
		stage.Pointer.Script = {{101, 50, 0}, {101, 50, 0}, {101, 50, 1}};
		stage.Pointer.Next = 0;
		stage.Pointer.Asked = 0;
		rc_ptr<Territory> const picked = screen.Select();
		Check("select pick: T1", picked.Pointer == t[1] && stage.Pointer.Asked == 3);
		Check("select pick: chosen, hovered", screen.Chosen.Pointer == conflict.Pointer && screen.Hovered == 1
			&& screen.HoverState == 1);
		tour.Owner->Conflicts.Clear();
	}
	stage.Pointer.Script.clear();
}

} // namespace

int main()
{
	::mkdir("w27b22_wdtselection.d", 0755);
	if (::chdir("w27b22_wdtselection.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	Install_String_Table();
	{
		Stage stage;
		TestShowTerritory(stage);
		TestShowState(stage);
		TestReplay(stage);
		TestPlayTurns(stage);
		TestReviewHistory(stage);
		TestShowTurn(stage);
		TestSelect(stage);
	}
	::chdir("..");
	if (failures == 0) {
		std::printf("w27b22_wdtselection: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
