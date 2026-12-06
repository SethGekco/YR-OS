// Game::Main_Game (0x48CCC0; wave 27, batch b12) where Init_Game (0x52BA60)
// fails. Expected values by hand from the disassembly: Init_Game's answer
// 0 goes to the loop, above 0 returns at once; below 0 the two texts
// TXT_INITGAME_FAILED and TXT_SHORT_TITLE (LoadString 0x734E60) are
// narrowed (WideCharToMultiByte 0x7E124C: code page 0, no flags, length
// -1, into 0x1400 and 0x800 bytes) and shown with MessageBoxIndirectA
// (0x7E1480): size 0x28, the owner Game::hWnd (0xB73550), the instance
// (0xB732F0), the text, the caption, style 0x50010, no icon, help id or
// callback, language 0x400; then it returns (the loop not entered:
// ScenarioInit, which the loop clears first, is kept).
//
// Init_Game fails here on its first steps: the scenario (0x3740 bytes)
// or the rules (0x18C0 bytes) not allocated (operator new is replaced to
// refuse a block of the one size asked). The answer above 0 (the CD given
// up) and the loop need Init_Game run through the archives and the disc
// (tests/w23a_initgame_test.cpp's stage; the loop needs the game's MIX
// files): not run here.
#include "w20w_strings.h"

#include "game/globals.h"
#include "game/winmain.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <vector>

namespace {

std::size_t refusedSize = 0; // 0: none refused
int refusals = 0;

} // namespace

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	if (refusedSize != 0 && size == refusedSize) {
		++refusals;
		return nullptr;
	}
	return std::malloc(size != 0 ? size : 1);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct Box
{
	unsigned Size;
	void * Owner;
	void * Instance;
	std::string Text;
	std::string Caption;
	unsigned Style;
	bool Plain;
	unsigned LanguageId;
};

std::vector<Box> Boxes;

int OnBox(Platform::MessageBoxParams const * params)
{
	Boxes.push_back(Box{params->Size, params->Owner, params->Instance, params->Text, params->Caption, params->Style,
		params->Icon == nullptr && params->ContextHelpId == 0 && params->Callback == nullptr, params->LanguageId});
	return 1;
}

char window = 0;
char module = 0;

void Run(std::size_t refuse)
{
	Boxes.clear();
	refusedSize = refuse;
	refusals = 0;
	Unsorted::ScenarioInit = 7;
	Game::Main_Game(3, nullptr);
	refusedSize = 0;
}

bool Is(Box const & box, char const * text, char const * caption)
{
	return box.Size == 0x28 && box.Owner == &window && box.Instance == &module && box.Text == text
		&& box.Caption == caption && box.Style == 0x50010 && box.Plain && box.LanguageId == 0x400;
}

// VERIFIES 0x48CCC0
void TestInitFails()
{
	W20wStrings::Scope strings({{"TXT_INITGAME_FAILED", u"Init failed"}, {"TXT_SHORT_TITLE", u"YR"}});
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	RulesClass * const savedRules = RulesClass::Instance;

	// No scenario: -1 at once.
	Run(sizeof(ScenarioClass));
	Check("no scenario: refused once", refusals == 1 && ScenarioClass::Instance == nullptr);
	Check("no scenario: one box", Boxes.size() == 1 && Is(Boxes[0], "Init failed", "YR"));
	Check("no scenario: the loop not entered", Unsorted::ScenarioInit == 7);

	// No rules: -1 after the scenario.
	Run(sizeof(RulesClass));
	Check("no rules: refused once, the scenario made", refusals == 1 && RulesClass::Instance == nullptr
		&& ScenarioClass::Instance != nullptr);
	Check("no rules: one box", Boxes.size() == 1 && Is(Boxes[0], "Init failed", "YR"));
	Check("no rules: the loop not entered", Unsorted::ScenarioInit == 7);

	ScenarioClass::Instance = savedScenario; // the made one is kept (never deleted)
	RulesClass::Instance = savedRules;
}

// FIX MainGameBoxTerminated: a text that fills its buffer is ended at the
// last byte. (The executable hands the box the unterminated buffer and it
// reads on: not run in the default build.)
void TestLongTexts()
{
	if constexpr (Fixes::Enabled) {
		std::u16string const longText(0x1500, u'a');
		std::u16string const longCaption(0x900, u'b');
		W20wStrings::Scope strings({{"TXT_INITGAME_FAILED", longText.c_str()}, {"TXT_SHORT_TITLE", longCaption.c_str()}});
		ScenarioClass * const savedScenario = ScenarioClass::Instance;
		Run(sizeof(ScenarioClass));
		Check("FIX: the text cut to 0x13FF bytes", Boxes.size() == 1 && Boxes[0].Text == std::string(0x13FF, 'a'));
		Check("FIX: the caption cut to 0x7FF bytes", Boxes.size() == 1 && Boxes[0].Caption == std::string(0x7FF, 'b'));
		ScenarioClass::Instance = savedScenario;
	}
}

} // namespace

int main()
{
	void * const savedWindow = Game::hWnd;
	void * const savedModule = Game::hInstance;
	Game::hWnd = &window;
	Game::hInstance = &module;
	Platform::MessageBoxIndirectHandler = OnBox;
	TestInitFails();
	TestLongTexts();
	Platform::MessageBoxIndirectHandler = nullptr;
	Game::hWnd = savedWindow;
	Game::hInstance = savedModule;
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
