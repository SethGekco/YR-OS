// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b: the mission failure
// box's Load Game button (src/library/delta3ui.cpp). The box and the load
// dialog are swapped for recorders: in the series the box gets a third
// button, the game's GUI:LoadGame text (the test has no string table, so
// it reads MISSING:'GUI:LoadGame'); that answer opens the load dialog, a
// game loaded answers No and is told once by Retry_Loaded, backing out
// asks again. Delta 2 asks gamemd's Yes and No. Do_Lose's own campaign
// way is not run here (its dialog frame draws on real surfaces,
// w23a_p_scenarioend_test). Expected values by hand.

#include "library/delta3.h"
#include "library/library.h"
#include "text/stringtable.h"
#include "ui/wwmessagebox.h"

#include <cstdio>
#include <string>
#include <vector>

namespace Library {
namespace Delta3 {
extern int (*Retry_Box)(WWMessageBox &, WideChar const *, WideChar const *, WideChar const *, WideChar const *);
extern bool (*Retry_Load)();
} // namespace Delta3
} // namespace Library

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void CheckIs(char const * what, int got, int want)
{
	if (got != want) {
		std::printf("FAIL %s: %d, not %d\n", what, got, want);
		++failures;
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

void Series(Library::Id id)
{
	Library::Clear();
	Library::Select(id);
}

WideChar const Ask[] = u"Replay?";
WideChar const Yes[] = u"Yes";
WideChar const No[] = u"No";

// What the box is to answer, in turn, and what it was shown.
std::vector<int> answers;
std::vector<std::string> shown;
std::vector<bool> loads;
int loadsAsked = 0;

int Box(WWMessageBox &, WideChar const * ask, WideChar const * yes, WideChar const * no, WideChar const * third)
{
	shown.push_back(Narrow(ask) + "|" + Narrow(yes) + "|" + Narrow(no) + "|"
		+ (third != nullptr ? Narrow(third) : std::string("(none)")));
	int const answer = answers.empty() ? 1 : answers.front();
	if (!answers.empty()) {
		answers.erase(answers.begin());
	}
	return answer;
}

bool Load()
{
	++loadsAsked;
	bool const loaded = !loads.empty() && loads.front();
	if (!loads.empty()) {
		loads.erase(loads.begin());
	}
	return loaded;
}

void Script(std::vector<int> const & boxAnswers, std::vector<bool> const & loadAnswers)
{
	answers = boxAnswers;
	loads = loadAnswers;
	shown.clear();
	loadsAsked = 0;
}

void TestRetry()
{
	WWMessageBox box(u" ");
	Library::Delta3::Retry_Box = &Box;
	Library::Delta3::Retry_Load = &Load;

	// Delta 2: gamemd's Yes and No, nothing else.
	Series(Library::Id::Delta2);
	Script({0}, {});
	CheckIs("delta2: Yes", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 0);
	Check("delta2: two buttons", shown == std::vector<std::string>{"Replay?|Yes|No|(none)"});
	Script({1}, {});
	CheckIs("delta2: No", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 1);
	Check("delta2: nothing loaded", !Library::Delta3::Retry_Loaded() && loadsAsked == 0);

	// Delta 3: Load Game third.
	Series(Library::Id::Delta3);
	Script({0}, {});
	CheckIs("delta3: Yes still replays", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 0);
	// The string table's GUI:LoadGame (none is loaded here: its stand-in).
	std::string const third = Narrow(StringTable::LoadString("GUI:LoadGame", nullptr, __FILE__, __LINE__));
	Check("delta3: the third button", !third.empty() && shown == std::vector<std::string>{"Replay?|Yes|No|" + third});
	Script({1}, {});
	CheckIs("delta3: No still quits", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 1);
	Check("delta3: No loads nothing", !Library::Delta3::Retry_Loaded() && loadsAsked == 0);

	// Load Game, backed out of: asked again, then Yes.
	Script({2, 0}, {false});
	CheckIs("delta3: backed out, then Yes", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 0);
	Check("delta3: asked twice, one load dialog", shown.size() == 2 && loadsAsked == 1);
	Check("delta3: nothing loaded then", !Library::Delta3::Retry_Loaded());

	// Load Game, a game loaded: No for the box, Retry_Loaded once.
	Script({2}, {true});
	CheckIs("delta3: loaded answers No", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 1);
	Check("delta3: asked once", shown.size() == 1 && loadsAsked == 1);
	Check("delta3: the load told", Library::Delta3::Retry_Loaded());
	Check("delta3: told once", !Library::Delta3::Retry_Loaded());

	// Backed out twice, then a load.
	Script({2, 2, 2}, {false, false, true});
	CheckIs("delta3: the third try loads", Library::Delta3::Retry_Answer(box, Ask, Yes, No), 1);
	Check("delta3: three boxes, three dialogs", shown.size() == 3 && loadsAsked == 3);
	Check("delta3: loaded", Library::Delta3::Retry_Loaded());
	Library::Clear();
}

} // namespace

int main()
{
	TestRetry();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
