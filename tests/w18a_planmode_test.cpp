// The planning mode's start and end (wave 18a, foundation pass):
// Planning::Start_Mode and End_Mode with a notice sink at 0xAC4B80 that
// records what it is told (the map object's part in the game), and the
// command helpers Game::EnterPlanningMode and LeavePlanningMode with their
// tips (Planning::ShowIntro: the message lines as in w17u_planning_test, a
// font whose every character is glyph 1 and no string table, so a tip
// reads "MISSING:'<label>'"). The sounds go through VocClass::PlayGlobal
// with the voices off and are not seen. Expected values by hand from the
// disassembly.
// VERIFIES 0x6379C0
// VERIFIES 0x637A10
// VERIFIES 0x731A50
// VERIFIES 0x731A70
#include "audio/vocclass.h"
#include "bitfont/bitfont.h"
#include "event/eventclass.h"
#include "game/globals.h"
#include "game/uicommands.h"
#include "house/houseclass.h"
#include "messagelist/messagelistclass.h"
#include "planning/planningtokenclass.h"
#include "rules/rulesclass.h"
#include "runtime/noticesink.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

#include <cstdio>
#include <utility>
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

bool SameText(WideChar const * left, char const * right)
{
	if (left == nullptr) {
		return false;
	}
	while (*left != 0 && *left == static_cast<WideChar>(*right)) {
		++left;
		++right;
	}
	return *left == static_cast<WideChar>(*right);
}

// The message lines (as in tests/w17u_planning_test.cpp).
struct Lines
{
	Lines()
	{
		static std::vector<unsigned short> symbols(0x10000, 1);
		static unsigned char bitmaps[32] = {4};
		static BitFont::InternalData data{};
		data.SymbolDataSize = 1;
		data.SymbolTable = symbols.data();
		data.Bitmaps = bitmaps;
		W15aFont::Own(font, data, sizeof bitmaps);
		font.DefaultGlyph = nullptr;
		font.LineHeight = 10;
		font.TabWidth = 8;
		font.CharSpacing = 1;
		savedFont = BitFont::Instance;
		BitFont::Instance = &font;
		savedLabels = StringTable::Labels;
		savedCount = StringTable::LabelCount;
		StringTable::Labels = &noLabel;
		StringTable::LabelCount = 0;
		Clear();
	}
	~Lines()
	{
		Clear();
		BitFont::Instance = savedFont;
		StringTable::Labels = savedLabels;
		StringTable::LabelCount = savedCount;
	}
	static void Clear() { MessageListClass::Instance.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400); }
	static TextLabelClass * Line(int index)
	{
		TextLabelClass * label = MessageListClass::Instance.MessageList;
		while (label != nullptr && index-- > 0) {
			label = static_cast<TextLabelClass *>(label->GetNext());
		}
		return label;
	}
	static int Count()
	{
		int count = 0;
		while (Line(count) != nullptr) {
			++count;
		}
		return count;
	}
	static bool Newest(char const * text)
	{
		int const count = Count();
		return count != 0 && SameText(Line(count - 1)->Text, text);
	}

	BitFont font;
	BitFont * savedFont = nullptr;
	CSFLabel noLabel{};
	CSFLabel * savedLabels = nullptr;
	int savedCount = 0;
};

// The notice sink: records each notice, takes it.
struct Sink : INoticeSink
{
	bool INoticeSink_Unknown(int notice, int param) override
	{
		Told.emplace_back(notice, param);
		return true;
	}
	std::vector<std::pair<int, int>> Told;
};

using Told = std::vector<std::pair<int, int>>;

void ClearOutList()
{
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
}

void ClearHints()
{
	for (int & shown : Planning::HintCounts) {
		shown = 0;
	}
}

} // namespace

int main()
{
	static Lines lines;
	RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	VocClass::VoicesEnabled = false;
	HouseClass * const player = new HouseClass; // kept, as the executable's houses
	player->ArrayIndex = 3;
	HouseClass::CurrentPlayer = player;
	Unsorted::CurrentFrame = 77;
	Sink sink;
	Planning::SetUnknown_AC4B80(&sink);
	PlanningNodeClass * const marks = reinterpret_cast<PlanningNodeClass *>(0x40); // never followed

	// Start: on, the sink told; again: nothing.
	PlanningNodeClass::PlanningModeActive = false;
	Planning::Start_Mode();
	Check("start: on, told 0x11C7", PlanningNodeClass::PlanningModeActive && sink.Told == Told{{0x11C7, 0}});
	Planning::Start_Mode();
	Check("start, on already: nothing", sink.Told.size() == 1);

	// End: the commit queued for the player's house with the frame, the
	// three nodes forgotten, off, the sink told; again: nothing.
	ClearOutList();
	PlanningNodeClass::unknown_AC4CCC = marks;
	PlanningNodeClass::unknown_AC4C38 = marks;
	PlanningNodeClass::unknown_AC4BF0 = marks;
	Planning::End_Mode();
	Check("end: the commit queued", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::PlanCommit && EventClass::OutList[0].HouseIndex == 3
		&& EventClass::OutList[0].Frame == 77u);
	Check("end: the nodes forgotten, off", PlanningNodeClass::unknown_AC4CCC == nullptr
		&& PlanningNodeClass::unknown_AC4C38 == nullptr && PlanningNodeClass::unknown_AC4BF0 == nullptr
		&& !PlanningNodeClass::PlanningModeActive);
	Check("end: told 0x11C8", sink.Told == Told{{0x11C7, 0}, {0x11C8, 0}});
	PlanningNodeClass::unknown_AC4BF0 = marks;
	Planning::End_Mode();
	Check("end, off already: nothing", EventClass::OutList.Count == 1 && sink.Told.size() == 2
		&& PlanningNodeClass::unknown_AC4BF0 == marks);
	PlanningNodeClass::unknown_AC4BF0 = nullptr;

	// Without a sink: the mode still turns.
	Planning::SetUnknown_AC4B80(nullptr);
	Planning::Start_Mode();
	Check("no sink: on", PlanningNodeClass::PlanningModeActive);
	ClearOutList();
	Planning::End_Mode();
	Check("no sink: off, committed", !PlanningNodeClass::PlanningModeActive && EventClass::OutList.Count == 1);
	Planning::SetUnknown_AC4B80(&sink);
	sink.Told.clear();

	// Entering by the button: on, the button tip (always shown).
	ClearHints();
	Lines::Clear();
	SessionClass::Instance.MultiplayerObserver = 0;
	Game::EnterPlanningMode(true);
	Check("enter, button: on, told", PlanningNodeClass::PlanningModeActive && sink.Told == Told{{0x11C7, 0}});
	Check("enter, button: the button tip", Lines::Count() == 1
		&& Lines::Newest("MISSING:'MSG:PlanningModeIntro1Button'") && Planning::HintCounts[0] == 1);
	// By key, on already: the key tip once (the mode not started again).
	Game::EnterPlanningMode(false);
	Check("enter, key: the key tip", Lines::Count() == 2 && Lines::Newest("MISSING:'MSG:PlanningModeIntro1Key'")
		&& Planning::HintCounts[1] == 1 && sink.Told.size() == 1);
	Game::EnterPlanningMode(false);
	Check("enter, key again: no tip", Lines::Count() == 2 && Planning::HintCounts[1] == 1);

	// Leaving by key: off, committed, the third tip once. (The list shows
	// three lines at most: emptied first.)
	Lines::Clear();
	ClearOutList();
	Game::LeavePlanningMode(false);
	Check("leave, key: off, committed, told", !PlanningNodeClass::PlanningModeActive && EventClass::OutList.Count == 1
		&& sink.Told == Told{{0x11C7, 0}, {0x11C8, 0}});
	Check("leave, key: the third tip", Lines::Count() == 1 && Lines::Newest("MISSING:'MSG:PlanningModeIntro3'")
		&& Planning::HintCounts[2] == 1);
	Game::LeavePlanningMode(false);
	Check("leave, key, off already: no commit, no tip", EventClass::OutList.Count == 1 && Lines::Count() == 1
		&& sink.Told.size() == 2);
	// By the button: the tip every time (the count one up).
	Game::LeavePlanningMode(true);
	Check("leave, button: the tip again", Lines::Count() == 2 && Planning::HintCounts[2] == 2);

	// An observer: entering does nothing; leaving ends the mode, no tip.
	SessionClass::Instance.MultiplayerObserver = 1;
	Lines::Clear();
	Game::EnterPlanningMode(true);
	Check("observer, enter: nothing", !PlanningNodeClass::PlanningModeActive && Lines::Count() == 0
		&& sink.Told.size() == 2);
	PlanningNodeClass::PlanningModeActive = true;
	ClearOutList();
	Game::LeavePlanningMode(true);
	Check("observer, leave: ended, no tip", !PlanningNodeClass::PlanningModeActive
		&& EventClass::OutList.Count == 1 && Lines::Count() == 0 && sink.Told.size() == 3);
	SessionClass::Instance.MultiplayerObserver = 0;

	ClearOutList();
	ClearHints();
	Planning::SetUnknown_AC4B80(nullptr);
	HouseClass::CurrentPlayer = nullptr;
	RulesClass::Instance = savedRules;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
