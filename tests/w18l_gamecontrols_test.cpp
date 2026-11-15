// The in-game "Game Controls" dialog read back into the options (wave 18,
// lower range): GameControlsDialog::Apply. The dialog's controls are the
// stand-ins of platform/window.h (GetDlgItem and SendMessageA answered by
// handlers here). The map's lighting made again (DisplayClass::
// ResetAllLighting, converted and verified in w17l_lighting_test) is seen
// as the stand-in cell's light forgotten and one more sidebar redraw on the
// map object; the speed event is read back from EventClass::OutList.
// Expected values by hand from the disassembly.
// VERIFIES 0x4E1DE0
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "display/displayclass.h"
#include "event/eventclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "lighting/lightconvertclass.h"
#include "platform/window.h"
#include "session/sessionclass.h"
#include "techno/technoclass.h"
#include "ui/gamecontrolsdialog.h"
#include "ui/tooltipmanager.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>

using namespace W10a;

namespace {

class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// The dialog's controls: a control is its id (as a pointer); a slider
// answers TBM_GETPOS with its position, a check box BM_GETCHECK with its
// state. Ids not in the map are missing (GetDlgItem null).
void * const DialogWindow = reinterpret_cast<void *>(0xD1A1);
std::map<int, std::intptr_t> Controls;
int Asked = 0;

void * Item(void * dialog, int id)
{
	++Asked;
	if (dialog != DialogWindow || Controls.count(id) == 0) {
		return nullptr;
	}
	return reinterpret_cast<void *>(static_cast<std::intptr_t>(id));
}

std::intptr_t Message(void * window, unsigned message, std::uintptr_t, std::intptr_t)
{
	int const id = static_cast<int>(reinterpret_cast<std::intptr_t>(window));
	bool const slider = id == 0x529 || id == 0x52A || id == 0x52B || id == 0x50F;
	if ((slider && message == 0x400) || (!slider && message == 0xF0)) {
		return Controls[id];
	}
	return -99;
}

// A light the stand-in cell holds before (only compared).
LightConvertClass * const Marker = reinterpret_cast<LightConvertClass *>(0x5E17);

// Whether the lighting was made again since Arm.
void Arm()
{
	MapClass::InvalidCell.LightConvert = Marker;
	DisplayClass::Instance.Redraws = 0;
}

bool LightingReset()
{
	return MapClass::InvalidCell.LightConvert == nullptr && DisplayClass::Instance.Redraws == 1;
}

// The options to a known state.
void Options()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.GameSpeed = 1;
	options.ScrollRate = 1;
	options.DetailLevel = 1;
	options.UnitActionLines = false;
	options.ShowHidden = true;
	options.Tooltips = false;
	options.Difficulty = 1;
	Campaign::Difficulty = 1;
	TechnoClass::Flag_843108 = false;
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;
	Arm();
}

void TestNoControls(GameControlsDialog & dialog)
{
	Options();
	Controls.clear();
	Asked = 0;
	dialog.Apply();
	GameOptionsClass const & options = GameOptionsClass::Instance;
	Check("none: every control asked, outside a game the difficulty too", Asked == 7);
	Check("none: nothing changed", options.GameSpeed == 1 && options.ScrollRate == 1 && options.DetailLevel == 1
		&& !options.UnitActionLines && options.ShowHidden && !options.Tooltips && Campaign::Difficulty == 1);
	Check("none: lighting left", !LightingReset());
}

void TestOutsideGame(GameControlsDialog & dialog)
{
	Options();
	Controls = {{0x529, 2}, {0x52A, 1}, {0x52B, 2}, {0x601, 1}, {0x604, 2}, {0x602, 1}, {0x50F, 2}};
	Game::IsActive = false;
	ToolTipManager tips{};
	tips.IsActive = false;
	ToolTipManager::GameInstance = &tips;
	dialog.Apply();
	GameOptionsClass const & options = GameOptionsClass::Instance;
	CheckIs("outside: speed 6 - 2", options.GameSpeed, 4);
	CheckIs("outside: scroll rate 6 - 1", options.ScrollRate, 5);
	CheckIs("outside: detail 2", options.DetailLevel, 2);
	Check("outside: the detail changed, lighting made again", LightingReset());
	Check("outside: action lines checked, the techno flag too", options.UnitActionLines && TechnoClass::Flag_843108);
	Check("outside: show hidden answered 2, not checked", !options.ShowHidden);
	Check("outside: tooltips checked", options.Tooltips);
	Check("outside: the manager not told outside a game", !tips.IsActive);
	Check("outside: difficulty 2, both names", options.Difficulty == 2 && Campaign::Difficulty == 2);
	CheckIs("outside: no event", EventClass::OutList.Count, 0);

	// The same detail again: the lighting is left; unchecked boxes.
	Arm();
	Controls[0x601] = 0;
	Controls[0x602] = 0;
	dialog.Apply();
	Check("outside: same detail, lighting left", !LightingReset());
	Check("outside: action lines unchecked, the flag too", !options.UnitActionLines && !TechnoClass::Flag_843108);
	Check("outside: tooltips unchecked", !options.Tooltips);
	ToolTipManager::GameInstance = nullptr;
}

void TestInGame(GameControlsDialog & dialog)
{
	HouseClass * const player = new HouseClass; // kept: the executable's houses live on
	player->ArrayIndex = 3;
	HouseClass::CurrentPlayer = player;
	SessionClass & session = SessionClass::Instance;
	ToolTipManager tips{};
	tips.IsActive = false;
	ToolTipManager::GameInstance = &tips;
	GameOptionsClass const & options = GameOptionsClass::Instance;

	// A network game: the speed goes out as an event, left unchanged here.
	Options();
	Controls = {{0x529, 2}, {0x52A, 1}, {0x52B, 1}, {0x602, 1}, {0x50F, 0}};
	Game::IsActive = true;
	session.GameMode = 3;
	dialog.Apply();
	Check("network: the speed left", options.GameSpeed == 1);
	CheckIs("network: one event", EventClass::OutList.Count, 1);
	if (EventClass::OutList.Count == 1) {
		EventClass const & event = EventClass::OutList[0];
		int value = 0;
		std::memcpy(&value, reinterpret_cast<unsigned char const *>(&event) + 7, 4);
		Check("network: a GameSpeed event (0xD) of house 3 for speed 4", event.Type == EventType::GameSpeed
			&& event.HouseIndex == 3 && value == 4);
	}
	Check("network: same detail, lighting left", !LightingReset());
	Check("network: the manager switched on", tips.IsActive);
	Check("network: the difficulty not read in a game", Campaign::Difficulty == 1 && options.Difficulty == 1);

	// The same speed: no event.
	Options();
	Controls[0x529] = 5;
	dialog.Apply();
	Check("network: same speed, no event", EventClass::OutList.Count == 0 && options.GameSpeed == 1);

	// The queue full: the event dropped, the speed still left.
	Options();
	Controls[0x529] = 0;
	EventClass::OutList.Count = 128;
	dialog.Apply();
	Check("network: queue full, dropped, the speed left", EventClass::OutList.Count == 128 && options.GameSpeed == 1);
	EventClass::OutList.Count = 0;

	// Skirmish (GameMode 0) and the campaign-like mode 5: set at once.
	for (int mode : {0, 5}) {
		Options();
		session.GameMode = mode;
		dialog.Apply();
		Check("single player: the speed set at once", options.GameSpeed == 6 && EventClass::OutList.Count == 0);
	}
	session.GameMode = 0;
	Game::IsActive = false;
	ToolTipManager::GameInstance = nullptr;
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World world;
	FakeSurface surface;
	ScreenSurface::Primary = &surface;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	LightConvertClass::Array.Clear();
	Platform::DialogItemHandler = Item;
	Platform::SendMessageHandler = Message;
	GameControlsDialog dialog;
	dialog.Window = DialogWindow;

	TestNoControls(dialog);
	TestOutsideGame(dialog);
	TestInGame(dialog);

	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	// The lights the resets made, taken off the cells.
	MapClass::Instance.CellIteratorReset();
	while (CellClass * const each = MapClass::Instance.CellIteratorNext()) {
		each->LightConvert = nullptr;
	}
	MapClass::InvalidCell.LightConvert = nullptr;
	ScreenSurface::Primary = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_gamecontrols: all passed\n");
	return 0;
}
