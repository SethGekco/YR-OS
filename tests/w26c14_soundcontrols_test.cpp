// The in-game sound controls' procedure SoundControlsDialog::Procedure
// (w26c14, ui/specialdialog), called directly on the stage of
// tests/w23d_stage.h (GetDlgItem answers 0x10000 + id; SendMessageA and
// EnableWindow logged). The music player is ThemeClass::Instance with a
// test list of themes, the music files present and a stand-in sound
// device where Stop and Queue must act (no stream: they only move the
// theme indices). Expected values by hand from the disassembly: slider
// positions volume x 10 + 0.5 truncated (exact sums here), volumes
// position x 0.1 chopped to a float (FPU::Chop_*).
// VERIFIES 0x6B6300
#include "w23d_stage.h"

#include "audio/audiocontroller.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "theme/themeclass.h"
#include "ui/specialdialog.h"

#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace {

int Failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++Failures;
	}
}

using W23dStage::Item;

void * Dialog()
{
	return &W23dStage::Windows[0];
}

// The answers: a slider's position (TBM_GETPOS) and a box's check
// (BM_GETCHECK) by control, the list's choice and its lines' data.
std::map<void *, std::intptr_t> Positions;
std::map<void *, std::intptr_t> Checks;
std::intptr_t Chosen = -1;
std::map<std::uintptr_t, std::intptr_t> Data;
// The lines the list was given (0x4CD), in order; a line containing
// Refused is refused (-1). Prepared as it was at each line.
std::vector<std::u16string> Lines;
std::vector<bool> PreparedAt;
std::u16string Refused = u"Long";
int Added = 0;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	switch (message) {
	case 0x400:
		return Positions.count(window) != 0 ? Positions[window] : 0;
	case 0xF0:
		return Checks.count(window) != 0 ? Checks[window] : 0;
	case 0x188:
		return Chosen;
	case 0x199:
		return Data.count(wParam) != 0 ? Data[wParam] : 0;
	case 0x4CD: {
		std::u16string const text(reinterpret_cast<char16_t const *>(lParam));
		Lines.push_back(text);
		PreparedAt.push_back(SoundControlsDialog::Prepared);
		if (text.find(Refused) != std::u16string::npos) {
			return -1;
		}
		return Added++;
	}
	default:
		return 0;
	}
}

// A fresh stage: the dialog's value the answer, the answers cleared.
int TheAnswer = 0;

void Fresh()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	TheAnswer = 0;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&TheAnswer);
	Positions.clear();
	Checks.clear();
	Chosen = -1;
	Data.clear();
	Lines.clear();
	PreparedAt.clear();
	Added = 0;
}

std::intptr_t Send(unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return SoundControlsDialog::Procedure(Dialog(), message, wParam, lParam);
}

// WM_COMMAND from control `id` with notification `code`.
std::intptr_t Command(int id, int code = 0)
{
	return Send(0x111, static_cast<std::uintptr_t>(id) | (static_cast<std::uintptr_t>(code) << 16),
		reinterpret_cast<std::intptr_t>(Item(id)));
}

// One logged call: its kind, window, message, wParam and lParam (lParam
// not compared when Any).
struct Want
{
	char Kind;
	void * Window;
	unsigned Message;
	std::uintptr_t WParam;
	std::intptr_t LParam;
	bool Any = false;
};

bool Logged(std::vector<Want> const & wanted)
{
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	if (log.size() != wanted.size()) {
		std::printf("  logged %zu calls, wanted %zu\n", log.size(), wanted.size());
		for (W23dStage::Call const & call : log) {
			std::printf("    %c %p %x %lx %lx\n", call.Kind, call.Window, call.Message,
				static_cast<unsigned long>(call.WParam), static_cast<unsigned long>(call.LParam));
		}
		return false;
	}
	for (std::size_t i = 0; i < log.size(); ++i) {
		W23dStage::Call const & call = log[i];
		Want const & want = wanted[i];
		if (call.Kind != want.Kind || call.Window != want.Window || call.Message != want.Message
			|| call.WParam != want.WParam || (!want.Any && call.LParam != want.LParam)) {
			std::printf("  call %zu: %c %p %x %lx %lx\n", i, call.Kind, call.Window, call.Message,
				static_cast<unsigned long>(call.WParam), static_cast<unsigned long>(call.LParam));
			return false;
		}
	}
	return true;
}

// A slider prepared: 0x4AE, the range 0..10, the position, enabled.
void Slider(std::vector<Want> & wanted, int id, std::intptr_t position, int enable)
{
	wanted.push_back({'S', Item(id), 0x4AE, 0, 0});
	wanted.push_back({'S', Item(id), 0x406, 1, 0xA0000});
	wanted.push_back({'S', Item(id), 0x405, 1, position});
	wanted.push_back({'E', Item(id), 0, static_cast<std::uintptr_t>(enable), 0});
}

// The themes: 0 "Hell March" 185.9 s; 1 missing; 2 "Grinder" 59 s; 3 not
// Normal; 4 "Long Song" 3,725 s (refused by the list); 5 "Quiet" 0 s;
// 6 "Backward" -61 s.
ThemeControl Themes[7] = {};
ThemeControl * ThemeItems[7];

void Theme(int index, char16_t const * name, float length, bool exists = true, bool normal = true)
{
	ThemeControl & theme = Themes[index];
	theme = ThemeControl{};
	std::u16string const text(name);
	for (std::size_t i = 0; i < text.size(); ++i) {
		theme.UIName[i] = text[i];
	}
	theme.Length = length;
	theme.Exists = exists;
	theme.Normal = normal;
	theme.Side = -1;
	ThemeItems[index] = &theme;
}

void TestPrepare()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	ThemeClass & player = ThemeClass::Instance;
	options.MovieVolume = 0.7f;   // 7 + 0.5 - 0.0000001
	options.SoundVolume = 0.25f;  // 2.5 + 0.5: 3
	options.VoiceVolume = -0.26f; // -2.6 + 0.5: -2 (toward zero)
	options.IsScoreShuffle = true;
	options.IsScoreRepeat = false;

	// Outside a game, no sound device: the sliders only, disabled.
	Fresh();
	Game::IsActive = false;
	Audio::Device = nullptr;
	SoundControlsDialog::Prepared = true;
	Check("prepare: answers 0", Send(0x497, 0, 0) == 0);
	std::vector<Want> wanted{{'S', Dialog(), 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog()), 1}};
	Slider(wanted, 0x52F, 7, 0);
	Slider(wanted, 0x532, 3, 0);
	Slider(wanted, 0x536, -2, 0);
	Check("prepare: the standard procedure's message, then the three sliders, disabled", Logged(wanted));
	Check("prepare: Prepared set", SoundControlsDialog::Prepared);
	W23dStage::Remove();

	// In a game with a device: the boxes and the themes too, enabled.
	Fresh();
	Game::IsActive = true;
	static int device = 0;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	player.LastTheme = -1;
	player.QueuedTheme = 5;
	Check("prepare in a game: answers 0", Send(0x497, 0, 0) == 0);
	wanted = {{'S', Dialog(), 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog()), 1}};
	Slider(wanted, 0x52F, 7, 1);
	Slider(wanted, 0x532, 3, 1);
	Slider(wanted, 0x536, -2, 1);
	void * const list = Item(0x530);
	wanted.insert(wanted.end(), {
		{'S', Item(0x533), 0xF1, 1, 0},
		{'E', Item(0x533), 0, 1, 0},
		{'S', Item(0x534), 0xF1, 0, 0},
		{'E', Item(0x534), 0, 1, 0},
		{'S', list, 0x184, 0, 0},
		{'S', list, 0x4CD, 0, 0, true},
		{'S', list, 0x19A, 0, 0},
		{'S', list, 0x4CD, 0, 0, true},
		{'S', list, 0x19A, 1, 2},
		{'S', list, 0x4CD, 0, 0, true}, // refused: no data
		{'S', list, 0x4CD, 0, 0, true},
		{'S', list, 0x19A, 2, 5},
		{'S', list, 0x4CD, 0, 0, true},
		{'S', list, 0x19A, 3, 6},
		{'S', list, 0x186, 2, 0},
		{'S', list, 0x197, 2, 0},
		{'E', list, 0, 1, 0},
	});
	Check("prepare in a game: sliders, boxes, the available themes, the queued one selected", Logged(wanted));
	std::vector<std::u16string> const lines{u"01 - Hell March [3:05]", u"02 - Grinder [0:59]",
		u"03 - Long Song [62:05]", u"04 - Quiet [0:00]", u"05 - Backward [-1:-1]"};
	Check("prepare in a game: the lines numbered among the available, a refused one counted", Lines == lines);
	Check("prepare in a game: Prepared clear while the list fills", PreparedAt == std::vector<bool>(5, false));
	Check("prepare in a game: Prepared set after", SoundControlsDialog::Prepared);
	W23dStage::Remove();

	// LastTheme wins over QueuedTheme; the refused theme is never selected.
	Fresh();
	player.LastTheme = 4;
	player.QueuedTheme = 2;
	Send(0x497, 0, 0);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("prepare: LastTheme refused, line 0 selected", sent.size() >= 3 && sent[sent.size() - 2].Message == 0x186
		&& sent[sent.size() - 2].WParam == 0 && sent.back().Message == 0x197 && sent.back().WParam == 0);
	W23dStage::Remove();
	Fresh();
	player.LastTheme = 2;
	player.QueuedTheme = 5;
	Send(0x497, 0, 0);
	std::vector<W23dStage::Call> const sentLast = W23dStage::Calls('S');
	Check("prepare: LastTheme 2, line 1 selected", sentLast.size() >= 2
		&& sentLast[sentLast.size() - 2].Message == 0x186 && sentLast[sentLast.size() - 2].WParam == 1);
	W23dStage::Remove();

	// No themes: line 0 selected.
	Fresh();
	int const count = player.Themes.Count;
	player.Themes.Count = 0;
	Send(0x497, 0, 0);
	std::vector<W23dStage::Call> const empty = W23dStage::Calls('S');
	Check("prepare: no themes, reset and line 0", Lines.empty() && empty.size() >= 3
		&& empty[empty.size() - 3].Message == 0x184 && empty[empty.size() - 2].Message == 0x186
		&& empty[empty.size() - 2].WParam == 0);
	player.Themes.Count = count;
	W23dStage::Remove();

	// No controls at all: the standard procedure's message only, Prepared
	// set.
	Fresh();
	Platform::DialogItemHandler = [](void *, int) -> void * { return nullptr; };
	SoundControlsDialog::Prepared = false;
	Send(0x497, 0, 0);
	Check("prepare: no controls, nothing", Logged({{'S', Dialog(), 0x4A9, reinterpret_cast<std::uintptr_t>(Dialog()), 1}})
		&& SoundControlsDialog::Prepared);
	W23dStage::Remove();
	Game::IsActive = false;
}

void TestScroll()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	auto const chopped = [](int position) {
		return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(position), 0.1));
	};

	// Not prepared: nothing.
	Fresh();
	SoundControlsDialog::Prepared = false;
	options.MovieVolume = 0.5f;
	Positions[Item(0x52F)] = 7;
	Check("scroll: not prepared, 0", Send(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x52F))) == 0);
	Check("scroll: not prepared, nothing", W23dStage::Log.empty() && options.MovieVolume == 0.5f);
	W23dStage::Remove();

	Fresh();
	SoundControlsDialog::Prepared = true;
	Positions[Item(0x52F)] = 7;
	Positions[Item(0x532)] = 3;
	Positions[Item(0x536)] = 10;
	Check("scroll: music", Send(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x52F))) == 0
		&& options.MovieVolume == chopped(7));
	Send(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x532)));
	Check("scroll: sound", options.SoundVolume == chopped(3));
	Send(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x536)));
	Check("scroll: voice", options.VoiceVolume == 1.0f);
	Check("scroll: each slider asked its position", Logged({{'S', Item(0x52F), 0x400, 0, 0},
		{'S', Item(0x532), 0x400, 0, 0}, {'S', Item(0x536), 0x400, 0, 0}}));
	W23dStage::Log.clear();
	Send(0x114, 0, reinterpret_cast<std::intptr_t>(Item(0x600)));
	Check("scroll: another control, nothing", W23dStage::Log.empty());
	W23dStage::Remove();

	// The music slider missing: a scroll message without a control counts
	// as its.
	Fresh();
	SoundControlsDialog::Prepared = true;
	Platform::DialogItemHandler = [](void *, int id) -> void * { return id == 0x52F ? nullptr : Item(id); };
	Positions[nullptr] = 4;
	Send(0x114, 0, 0);
	Check("scroll: no music slider, lParam null taken for it", options.MovieVolume == chopped(4)
		&& Logged({{'S', nullptr, 0x400, 0, 0}}));
	W23dStage::Remove();
}

void TestBoxes()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	ThemeClass & player = ThemeClass::Instance;

	// Shuffle checked: repeat cleared, box and option.
	Fresh();
	options.IsScoreShuffle = false;
	options.IsScoreRepeat = true;
	player.IsScoreRepeat = true;
	Checks[Item(0x533)] = 1;
	Check("shuffle: answers 0", Command(0x533) == 0);
	Check("shuffle: on, repeat off", options.IsScoreShuffle && player.IsScoreShuffle && !options.IsScoreRepeat
		&& !player.IsScoreRepeat);
	Check("shuffle: asked twice, the repeat box cleared", Logged({{'S', Item(0x533), 0xF0, 0, 0},
		{'S', Item(0x533), 0xF0, 0, 0}, {'S', Item(0x534), 0xF1, 0, 0}}));
	// Unchecked (or 2, not 1): off, repeat left alone; any notification.
	W23dStage::Log.clear();
	options.IsScoreRepeat = true;
	Checks[Item(0x533)] = 2;
	Command(0x533, 5);
	Check("shuffle: 2 is not checked, repeat kept, the notification not read", !options.IsScoreShuffle
		&& options.IsScoreRepeat && Logged({{'S', Item(0x533), 0xF0, 0, 0}, {'S', Item(0x533), 0xF0, 0, 0}}));
	W23dStage::Remove();

	// Repeat the other way round.
	Fresh();
	options.IsScoreShuffle = true;
	options.IsScoreRepeat = false;
	Checks[Item(0x534)] = 1;
	Check("repeat: answers 0", Command(0x534) == 0);
	Check("repeat: on, shuffle off", options.IsScoreRepeat && player.IsScoreRepeat && !options.IsScoreShuffle
		&& !player.IsScoreShuffle);
	Check("repeat: the shuffle box cleared", Logged({{'S', Item(0x534), 0xF0, 0, 0},
		{'S', Item(0x534), 0xF0, 0, 0}, {'S', Item(0x533), 0xF1, 0, 0}}));
	W23dStage::Log.clear();
	options.IsScoreShuffle = true;
	Checks[Item(0x534)] = 0;
	Command(0x534);
	Check("repeat: unchecked, shuffle kept", !options.IsScoreRepeat && options.IsScoreShuffle
		&& W23dStage::Log.size() == 2);
	W23dStage::Remove();
}

void TestPlayStop()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	ThemeClass & player = ThemeClass::Instance;
	void * const list = Item(0x530);

	// Play the chosen theme: stopped (with no stream: the indices
	// forgotten), then queued.
	Fresh();
	options.InGameMusic = false;
	player.CurrentTheme = 3;
	player.LastTheme = 3;
	player.QueuedTheme = 0;
	Chosen = 1;
	Data[1] = 5;
	Check("play: answers 0", Command(0x531) == 0);
	Check("play: InGameMusic, stopped, theme 5 queued", options.InGameMusic && player.CurrentTheme == -1
		&& player.LastTheme == -1 && player.QueuedTheme == 5);
	Check("play: the choice and its data asked", Logged({{'S', list, 0x188, 0, 0}, {'S', list, 0x199, 1, 0}}));
	// The theme the player stands at: InGameMusic only.
	options.InGameMusic = false;
	player.CurrentTheme = 5;
	player.LastTheme = 5;
	player.QueuedTheme = 1;
	Command(0x531);
	Check("play: LastTheme already, InGameMusic only", options.InGameMusic && player.CurrentTheme == 5
		&& player.QueuedTheme == 1);
	player.LastTheme = -1;
	player.QueuedTheme = 5;
	Command(0x531);
	Check("play: QueuedTheme already (LastTheme -1), nothing", player.CurrentTheme == 5 && player.QueuedTheme == 5);
	// No choice; a notification; no list.
	options.InGameMusic = false;
	Chosen = -1;
	W23dStage::Log.clear();
	Command(0x531);
	Check("play: no choice, nothing", !options.InGameMusic && Logged({{'S', list, 0x188, 0, 0}}));
	Chosen = 1;
	W23dStage::Log.clear();
	Command(0x531, 1);
	Check("play: a notification, nothing", !options.InGameMusic && W23dStage::Log.empty());
	Platform::DialogItemHandler = [](void *, int) -> void * { return nullptr; };
	Command(0x531);
	Check("play: no list, nothing", !options.InGameMusic && W23dStage::Log.empty());
	W23dStage::Remove();

	// Stop: stopped, -3 queued, InGameMusic cleared.
	Fresh();
	options.InGameMusic = true;
	player.CurrentTheme = 3;
	player.LastTheme = 3;
	player.QueuedTheme = 3;
	Command(0x535, 1);
	Check("stop: a notification, nothing", options.InGameMusic && player.CurrentTheme == 3);
	Check("stop: answers 0", Command(0x535) == 0);
	Check("stop: stopped, -3 queued, InGameMusic off", !options.InGameMusic && player.CurrentTheme == -1
		&& player.LastTheme == -1 && player.QueuedTheme == -3 && W23dStage::Log.empty());
	W23dStage::Remove();
}

void TestDone()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	ThemeClass & player = ThemeClass::Instance;
	auto const chopped = [](int position) {
		return FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(position), 0.1));
	};

	// The volumes taken over; a music volume above 0 leaves the player.
	Fresh();
	player.CurrentTheme = 4;
	player.LastTheme = 4;
	player.QueuedTheme = 2;
	Positions[Item(0x52F)] = 5;
	Positions[Item(0x532)] = 3;
	Positions[Item(0x536)] = 10;
	Check("done: answers 0", Command(0x686) == 0);
	Check("done: the volumes", options.MovieVolume == chopped(5) && options.SoundVolume == chopped(3)
		&& options.VoiceVolume == 1.0f);
	Check("done: the answer 1", TheAnswer == 1);
	Check("done: music above 0, the player left", player.CurrentTheme == 4 && player.QueuedTheme == 2);
	Check("done: three positions asked", Logged({{'S', Item(0x52F), 0x400, 0, 0}, {'S', Item(0x532), 0x400, 0, 0},
		{'S', Item(0x536), 0x400, 0, 0}}));
	W23dStage::Remove();

	// Music 0: the theme the player stands at queued (LastTheme), then
	// stopped at once (nothing plays here: the queue stays).
	Fresh();
	player.CurrentTheme = -1;
	player.LastTheme = 6;
	player.QueuedTheme = 2;
	Positions[Item(0x52F)] = 0;
	Command(0x686);
	Check("done: music 0 queues LastTheme", options.MovieVolume == 0.0f && player.QueuedTheme == 6);
	// Playing: queued (QueuedTheme, LastTheme being -1), then stopped,
	// which forgets the queue: the stop comes second.
	player.CurrentTheme = 4;
	player.LastTheme = -1;
	player.QueuedTheme = 4;
	Command(0x686);
	Check("done: queued, then stopped", player.CurrentTheme == -1 && player.LastTheme == -1
		&& player.QueuedTheme == -1);
	W23dStage::Remove();

	// No sliders: the answer only; a notification: nothing.
	Fresh();
	Platform::DialogItemHandler = [](void *, int) -> void * { return nullptr; };
	Command(0x686, 1);
	Check("done: a notification, nothing", TheAnswer == 0);
	Command(0x686);
	Check("done: no sliders, the answer 1", TheAnswer == 1 && W23dStage::Log.empty());
	// No value: the default build stores through null (FIX
	// SoundControlsAnswerNull).
	if constexpr (Fixes::Enabled) {
		W23dStage::Values[0] = 0;
		Check("done: no value, nothing", Command(0x686) == 0);
	}
	W23dStage::Remove();
}

void TestOthers()
{
	Fresh();
	Check("other: the standard procedure first (WM_ERASEBKGND)", Send(0x14, 0, 0) == 1);
	Check("other: another command, 0", Command(0x532) == 0 && Command(0x600) == 0);
	Check("other: another message, 0", Send(0x113, 0, 0) == 0);
	Check("other: nothing done", W23dStage::Log.empty() && TheAnswer == 0);
	W23dStage::Remove();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass; // the beep's index (GenericBeep -1: nothing plays)
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 5; // not the campaign: no scenario asked
	Theme(0, u"Hell March", 185.9f);
	Theme(1, u"Gone", 30.0f, false);
	Theme(2, u"Grinder", 59.0f);
	Theme(3, u"Score", 30.0f, true, false);
	Theme(4, u"Long Song", 3725.0f);
	Theme(5, u"Quiet", 0.0f);
	Theme(6, u"Backward", -61.0f);
	ThemeClass & player = ThemeClass::Instance;
	ThemeControl ** const savedItems = player.Themes.Items;
	int const savedCount = player.Themes.Count;
	player.Themes.Items = ThemeItems;
	player.Themes.Count = 7;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	static int device = 0;

	TestPrepare();
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&device);
	TestScroll();
	TestBoxes();
	TestPlayStop();
	TestDone();
	TestOthers();

	Audio::Device = nullptr;
	ThemeClass::ScoresPresent = false;
	player.Themes.Items = savedItems;
	player.Themes.Count = savedCount;
	SessionClass::Instance.GameMode = 0;
	return Failures == 0 ? 0 : 1;
}
