// ProgressScreenClass, the loading screen (wave 13b, upper range).
// Expected values by hand from the pseudocode and the disassembly: the
// constructor's writes (0x6429E0), the destructor's and FreeShape's
// owned-shape rule (0x642A30, 0x642AE0), the global instance (0x642980),
// the one virtual (0x643E80), Start (0x642A60: the signed player count, the
// hidden surface filled with 0 when there is no window), Stop (0x642AD0),
// the three colour-scheme questions (0x642B30, 0x642B60, 0x642BB0),
// 0x642DF0, the window pair (0x643E60, 0x643E70) and the two shares
// (0x643E90, 0x6433D0; the values used divide exactly, so chopping and
// rounding agree).
// VERIFIES 0x6429E0
// VERIFIES 0x642A30
// VERIFIES 0x642980
// VERIFIES 0x643E80
// VERIFIES 0x642A60
// VERIFIES 0x642AD0
// VERIFIES 0x642AE0
// VERIFIES 0x642B30
// VERIFIES 0x642B60
// VERIFIES 0x642BB0
// VERIFIES 0x642DF0
// VERIFIES 0x643E60
// VERIFIES 0x643E70
// VERIFIES 0x643E90
// VERIFIES 0x6433D0
#include "ui/progressscreenclass.h"

#include "convert/colorscheme.h"
#include "graphics/surface.h"
#include "library/alpha1.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "ui/loadprogressmanager.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

struct FillRecorder : Surface
{
	int fills = 0;
	unsigned color = 0xFFFFFFFFu;
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool Fill(unsigned value) override
	{
		++fills;
		color = value;
		return true;
	}
};

// A screen built on storage full of 0xAB, so that what the constructor
// leaves alone shows.
alignas(ProgressScreenClass) unsigned char storage[sizeof(ProgressScreenClass)];

ProgressScreenClass * Fresh()
{
	std::memset(storage, 0xAB, sizeof storage);
	return new (storage) ProgressScreenClass;
}

void TestConstruction()
{
	Check("instance: side -1", ProgressScreenClass::Instance.PlayerSide == -1);
	Check("instance: field_78 -1", ProgressScreenClass::Instance.field_78 == -1);
	Check("instance: no shape, no window", ProgressScreenClass::Instance.someSHP == nullptr
		&& ProgressScreenClass::Instance.hWnd == nullptr);

	ProgressScreenClass * const screen = Fresh();
	bool progresses = true;
	for (double progress : screen->PlayerProgresses) {
		progresses = progresses && progress == 0.0;
	}
	Check("ctor: progresses zeroed", progresses);
	Check("ctor: whole and spot", screen->MainProgress == 0.0 && screen->PlayerStartSpot == nullptr);
	Check("ctor: shape", screen->someSHP == nullptr && !screen->field_58);
	Check("ctor: words", screen->field_5C == 0 && screen->field_68 == 0 && screen->field_6C == 0
		&& screen->field_7C == 0 && screen->hWnd == nullptr);
	Check("ctor: bytes", !screen->field_60 && screen->TotalPlayers == 0 && screen->field_62 == 0
		&& screen->field_70 == 0);
	Check("ctor: the two -1s", screen->field_78 == -1 && screen->PlayerSide == -1);

	// The one virtual, through the class's own pointer.
	ProgressScreenClass * const base = screen;
	LoadProgressManager * const manager = reinterpret_cast<LoadProgressManager *>(&storage[1]);
	base->Attach_Sink(manager);
	Check("slot 0: the load manager", screen->LoadManager == manager);

	// An owned shape is freed (the flag cleared); one not owned is only
	// forgotten.
	screen->someSHP = static_cast<SHPStruct *>(::operator new(32));
	screen->field_58 = true;
	screen->FreeShape();
	Check("free shape: owned", screen->someSHP == nullptr && !screen->field_58);
	static int notOwned = 0;
	screen->someSHP = reinterpret_cast<SHPStruct *>(&notOwned);
	screen->FreeShape();
	Check("free shape: not owned", screen->someSHP == nullptr && !screen->field_58);
	// The destructor does the same.
	screen->someSHP = static_cast<SHPStruct *>(::operator new(32));
	screen->field_58 = true;
	screen->~ProgressScreenClass();
	Check("dtor: owned shape freed", screen->someSHP == nullptr && !screen->field_58);
}

void TestStart()
{
	ProgressScreenClass * const screen = Fresh();
	for (double & progress : screen->PlayerProgresses) {
		progress = 7.0;
	}
	screen->PlayerStartSpot = &storage[0];
	int window = 0;
	screen->Start(100.0, 3, &window);
	Check("start: the whole", screen->MainProgress == 100.0);
	Check("start: three players zeroed, the rest kept", screen->TotalPlayers == 3
		&& screen->PlayerProgresses[0] == 0.0 && screen->PlayerProgresses[2] == 0.0
		&& screen->PlayerProgresses[3] == 7.0 && screen->PlayerProgresses[7] == 7.0);
	Check("start: active", screen->field_60);
	Check("start: the window", screen->hWnd == &window);
	Check("start: spot and field_7C", screen->PlayerStartSpot == nullptr && screen->field_7C == -1);
	screen->Stop();
	Check("stop: inactive", !screen->field_60);

	// No window: the hidden surface is filled with 0 and hWnd kept.
	FillRecorder hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	screen->PlayerProgresses[0] = 5.0;
	screen->Start(50.0, -1, nullptr);
	Check("start, no window: the hidden surface filled", hidden.fills == 1 && hidden.color == 0);
	Check("start, no window: hWnd kept", screen->hWnd == &window);
	Check("start, a negative count: nothing zeroed", screen->PlayerProgresses[0] == 5.0
		&& screen->TotalPlayers == -1);
	DSurface::Hidden = savedHidden;

	Check("has window", screen->HasWindow());
	screen->ClearWindow();
	Check("clear window", screen->hWnd == nullptr && !screen->HasWindow());
	screen->SetField78(42);
	Check("field_78", screen->field_78 == 42);
	screen->~ProgressScreenClass();
}

void TestShares()
{
	ProgressScreenClass * const screen = Fresh();
	screen->Start(100.0, 4, &storage[0]);
	screen->PlayerProgresses[0] = 50.0;
	screen->PlayerProgresses[1] = 25.0;
	screen->PlayerProgresses[2] = 100.0;
	screen->PlayerProgresses[3] = 25.0;
	screen->PlayerProgresses[4] = 1000.0; // past the count: not summed
	Check("share: player 0", screen->GetPlayerShare(0) == 0.5);
	Check("share: player 3", screen->GetPlayerShare(3) == 0.25);
	// Player 4 is not below the count: the whole itself.
	Check("share: past the count is the whole", screen->GetPlayerShare(4) == 100.0);
	// (50 + 25 + 100 + 25) / 4 / 100 = 0.5.
	Check("mean share", screen->GetMeanShare() == 0.5);
	screen->TotalPlayers = 1;
	Check("mean share: one player", screen->GetMeanShare() == 0.5);
	screen->TotalPlayers = 0;
	Check("mean share: none is 0 / 0", std::isnan(screen->GetMeanShare()));
	Check("share: none, the whole", screen->GetPlayerShare(0) == 100.0);
	screen->~ProgressScreenClass();
}

void TestSchemes()
{
	// The schemes are made and kept (never destroyed).
	auto Make = [](char const * name, int shades) {
		ColorScheme * const scheme = new ColorScheme;
		scheme->ID = static_cast<char *>(std::malloc(std::strlen(name) + 1));
		std::strcpy(scheme->ID, name);
		scheme->ShadeCount = shades;
		return scheme;
	};
	ColorScheme * const alliedWide = Make("AlliedLoad", 3); // another shade count: not found
	ColorScheme * const allied = Make("AlliedLoad", 1);
	ColorScheme * const soviet = Make("SovietLoad", 1);
	ColorScheme * const grey = Make("LightGrey", 1);
	(void)alliedWide;

	ProgressScreenClass * const screen = Fresh();
	screen->SetSide(0);
	Check("side scheme: allied", screen->GetSideScheme() == allied);
	screen->SetSide(1);
	Check("side scheme: soviet", screen->GetSideScheme() == soviet);
	screen->SetSide(-1);
	Check("side scheme: -1 is soviet", screen->GetSideScheme() == soviet);
	// Library Alpha 1 (RockPatch 1.04): side 2 takes the ThirdLoad scheme
	// ([Colors] ThirdLoad=) when there is one; SovietLoad without it, or
	// without the library.
	screen->SetSide(2);
	Check("side scheme: 2 is soviet", screen->GetSideScheme() == soviet);
	Library::Select(Library::Id::Alpha1);
	Check("alpha1, no ThirdLoad: soviet", screen->GetSideScheme() == soviet);
	ColorScheme * const third = Make("ThirdLoad", 1);
	Check("alpha1: side 2 is ThirdLoad", screen->GetSideScheme() == third);
	screen->SetSide(1);
	Check("alpha1: side 1 still soviet", screen->GetSideScheme() == soviet);
	Library::Clear();
	screen->SetSide(2);
	Check("no library, ThirdLoad there: soviet", screen->GetSideScheme() == soviet);
	// Library Alpha 2 (RockPatch 1.05): side 3 takes the FourthLoad scheme
	// when there is one; side 2 keeps ThirdLoad.
	screen->SetSide(3);
	Library::Select(Library::Id::Alpha2);
	Check("alpha2, no FourthLoad: soviet", screen->GetSideScheme() == soviet);
	ColorScheme * const fourth = Make("FourthLoad", 1);
	Check("alpha2: side 3 is FourthLoad", screen->GetSideScheme() == fourth);
	screen->SetSide(2);
	Check("alpha2: side 2 is ThirdLoad", screen->GetSideScheme() == third);
	Library::Select(Library::Id::Alpha1);
	screen->SetSide(3);
	Check("alpha1: side 3 is soviet", screen->GetSideScheme() == soviet);
	Library::Clear();
	screen->SetSide(2);

	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	NodeNameType nodes[3] = {};
	for (NodeNameType & node : nodes) {
		node.InitialColor = -1;
		NodeNameType::Array.AddItem(&node);
	}
	nodes[0].SpectatorFlag = 0xFFFFFFFFu;
	nodes[1].Color = 2;
	nodes[2].Color = 7;
	nodes[2].InitialColor = NodeNameType::Random;

	screen->SetSide(0);
	session.GameMode = 3;
	Check("local scheme: LAN, an observer first", screen->GetLocalScheme() == grey);
	session.GameMode = 4;
	Check("local scheme: Internet, an observer first", screen->GetLocalScheme() == grey);
	session.GameMode = 1;
	Check("local scheme: skirmish, the side's", screen->GetLocalScheme() == allied);
	session.GameMode = 3;
	nodes[0].SpectatorFlag = 0;
	Check("local scheme: LAN, a player first", screen->GetLocalScheme() == allied);

	// The player schemes index ColorScheme::Array: a stand-in list of 32
	// distinct pointers.
	ColorScheme ** const savedItems = ColorScheme::Array.Items;
	int const savedCount = ColorScheme::Array.Count;
	static unsigned char marks[32];
	ColorScheme * list[32];
	for (int i = 0; i < 32; ++i) {
		list[i] = reinterpret_cast<ColorScheme *>(&marks[i]);
	}
	ColorScheme::Array.Items = list;
	ColorScheme::Array.Count = 32;
	// Colour 2 is scheme 21 (the table at 0x83ED14); a random colour (-2)
	// scheme 5.
	session.GameMode = 1;
	Check("player scheme: colour 2", screen->GetPlayerScheme(1) == list[21]);
	Check("player scheme: random colour", screen->GetPlayerScheme(2) == list[5]);
	Check("player scheme: outside 0 to 7", screen->GetPlayerScheme(8) == nullptr && screen->GetPlayerScheme(-1) == nullptr);
	session.GameMode = 3;
	nodes[1].SpectatorFlag = 0xFFFFFFFFu;
	Check("player scheme: an observer in a LAN game, colour -2", screen->GetPlayerScheme(1) == list[5]);
	nodes[1].SpectatorFlag = 0;
	Check("player scheme: a player in a LAN game", screen->GetPlayerScheme(1) == list[21]);
	ColorScheme::Array.Items = savedItems;
	ColorScheme::Array.Count = savedCount;

	session.GameMode = savedMode;
	NodeNameType::Array.Clear();
	screen->~ProgressScreenClass();
}

} // namespace

int main()
{
	TestConstruction();
	TestStart();
	TestShares();
	TestSchemes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
