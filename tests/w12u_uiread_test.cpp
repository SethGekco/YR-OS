// The sidebar's scrolling and shape buttons, the session's resume, the
// map header's start points, the rules' colours and the superweapon type's
// INI constructor (wave 12b, upper range).
// VERIFIES 0x6A6A00
// VERIFIES 0x69DEB0
// VERIFIES 0x6D09C0
// VERIFIES 0x69BAB0
// VERIFIES 0x689D30
// VERIFIES 0x66D3A0
// VERIFIES 0x6CE5B0
//
// Expected values by hand from the disassembly. The scroll rows are the
// sidebar height less StripTop, less 0x1A (0x12 for side 1) and 7, plus
// the sidebar's Y, over 50: 382 - 33 = 349 gives 6 rows, 382 - 25 = 357
// gives 7. The shape buttons' frames and flags follow the branch order of
// 0x69DEB0; what CC_Draw_Shape drew is read back through
// tests/w12u_shapespy.h (a button draws uncentred: the run starts at the
// button's corner plus DrawPosition, the frames sitting at 0,0).
#include "w10a_world.h"
#include "w15a_peek.h"
#include "w12u_shapespy.h"

#include "audio/volumestruct.h"
#include "convert/colorscheme.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "ini/cciniclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/superweapontypeclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/shapebuttonclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

World * theWorld = nullptr;

// --- SidebarClass::Scroll ---

void TestScroll()
{
	static SidebarClass bar;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedTop = SidebarClass::StripTop;
	int const savedObserverRows = SidebarClass::ObserverRowCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	int const savedSide = scenario.PlayerSideIndex;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 382};
	SidebarClass::StripTop = 0;
	scenario.PlayerSideIndex = 0;
	HouseClass * const someone = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000));
	HouseClass::CurrentPlayer = someone;
	HouseClass::Observer = nullptr;
	bar.ActiveTabIndex = 2;
	StripClass & strip = bar.Tabs[2];

	// A dialog open: nothing.
	Unsorted::WSDialogCount = 1;
	strip.TopRowIndex = 3;
	strip.unknown_48 = 5;
	Check("dialog: false", !bar.Scroll(true, 2));
	Check("dialog: untouched", strip.unknown_48 == 5);
	Unsorted::WSDialogCount = 0;

	// Up: the count goes down and a redraw is asked for (the tactical
	// view's Redrawing flag, RedrawSidebar(0)).
	TacticalClass::Instance->Redrawing = false;
	Check("up: true", bar.Scroll(true, -1));
	Check("up: the showing tab's count down, a redraw", strip.unknown_48 == 4 && TacticalClass::Instance->Redrawing);
	strip.TopRowIndex = 0;
	TacticalClass::Instance->Redrawing = false;
	Check("up at the top: false", !bar.Scroll(true, 2));
	Check("up at the top: untouched", strip.unknown_48 == 4 && !TacticalClass::Instance->Redrawing);
	// Another tab named: its strip.
	bar.Tabs[1].TopRowIndex = 1;
	bar.Tabs[1].unknown_48 = 0;
	Check("up, tab 1: true", bar.Scroll(true, 1) && bar.Tabs[1].unknown_48 == 0xFFFFFFFFu && strip.unknown_48 == 4);

	// Down, 6 rows (side 0): (1 + 6) * 2 = 14 must be below CameoCount.
	strip.TopRowIndex = 1;
	strip.unknown_48 = 0;
	strip.CameoCount = 15;
	Check("down, 15 cameos: true", bar.Scroll(false, 2) && strip.unknown_48 == 1);
	strip.CameoCount = 14;
	Check("down, 14 cameos: false", !bar.Scroll(false, 2) && strip.unknown_48 == 1);
	// Side 1: 7 rows, (1 + 7) * 2 = 16.
	scenario.PlayerSideIndex = 1;
	strip.CameoCount = 16;
	Check("down, side 1, 16 cameos: false", !bar.Scroll(false, 2));
	strip.CameoCount = 17;
	Check("down, side 1, 17 cameos: true", bar.Scroll(false, 2) && strip.unknown_48 == 2);

	// The observer: 6 rows / 2 + 2 = 5 must be below ObserverRowCount.
	scenario.PlayerSideIndex = 0;
	HouseClass::Observer = someone;
	strip.TopRowIndex = 2;
	strip.CameoCount = 0;
	SidebarClass::ObserverRowCount = 6;
	Check("down, observer, 6 rows of cameos: true", bar.Scroll(false, 2) && strip.unknown_48 == 3);
	SidebarClass::ObserverRowCount = 5;
	Check("down, observer, 5: false", !bar.Scroll(false, 2) && strip.unknown_48 == 3);

	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
	SidebarClass::ObserverRowCount = savedObserverRows;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	scenario.PlayerSideIndex = savedSide;
}

// --- ShapeButtonClass::Draw ---

void TestButtonDraw()
{
	ShapeSpy::Spy spy;
	ShapeSpy::Palette palette;
	ShapeSpy::Sprite sprite(4, 4, 5);
	spy.Watch(sprite);
	ShapeButtonClass button(7, sprite.Get(), 100, 50, 0, 0, false);
	button.Drawer = palette.Get();
	button.DrawPosition = Point2D{3, 4};

	auto drawnFrame = [&](bool forced) {
		spy.Clear();
		button.IsDrawn = false;
		bool const drew = button.Draw(forced);
		std::vector<ShapeSpy::Drawn> const draws = spy.Draws();
		if (!drew || draws.size() != 1 || draws[0].Shape != sprite.Get() || !button.IsDrawn) {
			return drew ? -2 : -1;
		}
		return draws[0].Frame;
	};

	Check("plain: frame 0", drawnFrame(true) == 0);
	std::vector<ShapeSpy::Drawn> draws = spy.Draws();
	Check("plain: at the corner plus DrawPosition, on DSurface::Temp", draws.size() == 1
		&& draws[0].Pixel.X == 103 && draws[0].Pixel.Y == 54 && draws[0].Target == &spy.Screen);
	Check("plain: through Drawer, no flags, full brightness, no depth",
		draws.size() == 1 && draws[0].Convert == palette.Get() && draws[0].Entry == palette.EntryFor(0)
			&& draws[0].Brightness == 1000 && draws[0].Remap == nullptr);
	button.IsPressed = true;
	Check("pressed: frame 1", drawnFrame(true) == 1);
	button.Disabled = true;
	Check("disabled: frame 2", drawnFrame(true) == 2);
	button.Disabled = false;
	button.UseFlash = true;
	button.IsOn = false;
	Check("flashing, not shown, off: frame 0 (IsPressed not read)", drawnFrame(true) == 0);
	button.IsOn = true;
	Check("flashing, not shown, on: frame 1", drawnFrame(true) == 1);
	button.IsToFlash = true;
	Check("flashing, shown, on: frame 4", drawnFrame(true) == 4);
	button.IsOn = false;
	Check("flashing, shown, off: frame 3", drawnFrame(true) == 3);
	button.UseFlash = false;
	button.IsToFlash = false;
	button.IsPressed = false;

	// Translucent.
	button.IsAlpha = true;
	spy.Clear();
	button.Draw(true);
	draws = spy.Draws();
	Check("alpha: flag 0x800", draws.size() == 1 && draws[0].Entry == palette.EntryFor(0x800));
	button.IsAlpha = false;

	// Not due: ControlClass's (GadgetClass's) answer stops it.
	button.NeedsRedraw = false;
	Check("not forced, not due: false, nothing drawn", drawnFrame(false) == -1 && spy.Count() == 0);
	button.NeedsRedraw = true;
	Check("not forced, due: drawn", drawnFrame(false) == 0);

	// No shape.
	button.ShapeData = nullptr;
	Check("no shape: false, nothing drawn", drawnFrame(true) == -1 && spy.Count() == 0 && !button.IsDrawn);
	button.ShapeData = sprite.Get();

	// The sidebar surface.
	BSurface other(8, 8);
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &spy.Screen;
	DSurface::Temp = &other;
	button.UseSidebarSurface = true;
	spy.Clear();
	button.Draw(true);
	draws = spy.Draws();
	Check("sidebar surface: drawn there", draws.size() == 1 && draws[0].Target == &spy.Screen
		&& draws[0].Pixel.X == 103 && draws[0].Pixel.Y == 54);
	DSurface::Temp = &spy.Screen;
	DSurface::Sidebar = savedSidebar;
}

// --- ShapeButtonClass::SetToolTip ---

class Tips : public ToolTipManager
{
public:
	explicit Tips(void * window) : ToolTipManager(window) {}
	WideChar const * GetToolTipText(unsigned id) override
	{
		(void)id;
		return u"Tip";
	}
};

void TestSetToolTip()
{
	Tips tips(reinterpret_cast<void *>(0x1234));
	ToolTipManager * const saved = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	ShapeButtonClass button(9, nullptr, 10, 20, 30, 40, false);
	ToolTip old;
	old.GadgetID = 9;
	old.Bounds = RectangleStruct{1, 2, 3, 4};
	old.Text = "OLD";
	tips.Add(old);
	ShapeButtonClass::SetToolTip(&button, "TXT_NEW");
	ToolTip got;
	Check("tool tip: registered under the id", tips.Find(9, &got));
	Check("tool tip: replaced with the button's rectangle and the text", got.GadgetID == 9 && got.Bounds.X == 10
		&& got.Bounds.Y == 20 && got.Bounds.Width == 30 && got.Bounds.Height == 40 && std::strcmp(got.Text, "TXT_NEW") == 0
		&& !got.Unknown_18);
	// A null button: nothing, the manager not touched.
	ToolTipManager::GameInstance = nullptr;
	ShapeButtonClass::SetToolTip(nullptr, "TXT_NONE");
	ToolTipManager::GameInstance = &tips;
	tips.Remove(9);
	Check("tool tip: removed", !tips.Find(9, nullptr));
	ToolTipManager::GameInstance = saved;
}

// --- SessionClass::Resume ---

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

void TestResume()
{
	SessionClass & session = SessionClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	Mouse mouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	int const savedMode = session.GameMode;
	int const savedSpeed = GameOptionsClass::Instance.GameSpeed;
	bool const savedActive = Game::IsActive;
	int const savedFrame = Unsorted::CurrentFrame;

	// A frame running already, or no game: nothing.
	session.InGameFrameActive = true;
	Game::IsActive = true;
	SessionClass::SavedGameSpeed = -1;
	GameOptionsClass::Instance.GameSpeed = 4;
	session.Resume();
	Check("resume, running: nothing", SessionClass::SavedGameSpeed == -1 && levels.Volume.Target == 0);
	session.InGameFrameActive = false;
	Game::IsActive = false;
	session.Resume();
	Check("resume, no game: nothing", !session.InGameFrameActive && SessionClass::SavedGameSpeed == -1);

	// A skirmish with the input locked already and the mouse captured.
	Game::IsActive = true;
	session.GameMode = static_cast<int>(GameMode::Skirmish);
	scenario.UserInputLocked = true;
	ScenarioClass::InputUnlockFrame = 0;
	mouse.Captured = true;
	session.Resume();
	Check("resume: running", session.InGameFrameActive);
	Check("resume: the speed saved, kept outside a campaign", SessionClass::SavedGameSpeed == 4
		&& GameOptionsClass::Instance.GameSpeed == 4);
	Check("resume: input locked already: no unlock frame", ScenarioClass::InputUnlockFrame == 0);
	Check("resume: the level set to full at once",
		levels.Volume.Target == 0x4000 << 16 && (levels.Volume.Flags & VolumeStruct::Immediate) != 0);

	// A campaign: speed 2, the saved speed not overwritten; the input
	// locked for three frames; the mouse captured.
	session.InGameFrameActive = false;
	session.GameMode = static_cast<int>(GameMode::Campaign);
	GameOptionsClass::Instance.GameSpeed = 6;
	scenario.UserInputLocked = false;
	Unsorted::CurrentFrame = 120;
	mouse.Captured = false;
	mouse.RefCount = 0;
	// The message pump (0x5D4D50, converted in wave 14b) runs only with a
	// window; each run peeks once (0x53E770, converted in wave 15a: its
	// PeekMessageA through tests/w15a_peek.h, answered: no message), which
	// `told` counts (a removing read would count 100).
	int told = 0;
	void * const pumpWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	W15aPeek::Queue input([&told](Platform::Message *, void *, unsigned, unsigned, unsigned remove) {
		told += remove == 0 ? 1 : 100;
		return 0;
	});
	static InputManagerClass inputManager;
	InputManagerClass * const savedManager = InputManagerClass::Instance;
	InputManagerClass::Instance = &inputManager;
	session.Resume();
	Check("campaign: speed 2, the first saved speed kept", GameOptionsClass::Instance.GameSpeed == 2
		&& SessionClass::SavedGameSpeed == 4);
	Game::hWnd = pumpWindow;
	Check("campaign: the input locked until three frames from now", scenario.UserInputLocked && told > 0
		&& told < 100
		&& ScenarioClass::InputUnlockFrame == 123);
	Check("campaign: the mouse captured", mouse.Captured);

	InputManagerClass::Instance = savedManager;
	scenario.UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	ScenarioClass::InputUnlockFrame = 0;
	session.InGameFrameActive = false;
	session.GameMode = savedMode;
	GameOptionsClass::Instance.GameSpeed = savedSpeed;
	SessionClass::SavedGameSpeed = -1;
	SessionClass::PausedLevels = nullptr;
	Game::IsActive = savedActive;
	Unsorted::CurrentFrame = savedFrame;
	WWMouseClass::Instance = savedMouse;
}

// --- ScenarioClass::ReadStartPoints ---

bool At(Point2D const & point, int x, int y)
{
	return point.X == x && point.Y == y;
}

void TestStartPoints()
{
	ScenarioClass * const scenario = new ScenarioClass;
	for (Point2D & point : scenario->StartingPoints) {
		point = Point2D{9, 9};
	}
	scenario->NumCoopHumanStartSpots = 4;
	CCINIClass ini;
	ini.WriteString("Header", "StartX", "5");
	ini.WriteString("Header", "Width", "60");
	ini.WriteString("Header", "NumberStartingPoints", "3");
	ini.WriteString("Header", "Waypoint1", "10,20");
	ini.WriteString("Header", "Waypoint3", "30,40");
	ini.WriteString("Header", "Waypoint4", "50,60");
	Check("start points: true", scenario->ReadStartPoints(ini));
	Check("start points: the rectangle, -1 where missing", scenario->StartX == 5 && scenario->StartY == -1
		&& scenario->Width == 60 && scenario->Height == -1 && scenario->NumberStartingPoints == 3);
	Check("start points: the coop spots kept", scenario->NumCoopHumanStartSpots == 4);
	Check("start points: three read, a missing one 0,0", At(scenario->StartingPoints[0], 10, 20)
		&& At(scenario->StartingPoints[1], 0, 0) && At(scenario->StartingPoints[2], 30, 40));
	Check("start points: the rest zeroed", At(scenario->StartingPoints[3], 0, 0) && At(scenario->StartingPoints[7], 0, 0));

	// The coop spots read; no points.
	ini.WriteString("Header", "NumCoopHumanStartSpots", "2");
	ini.WriteString("Header", "NumberStartingPoints", "0");
	scenario->ReadStartPoints(ini);
	Check("start points: coop spots read, none", scenario->NumCoopHumanStartSpots == 2
		&& scenario->NumberStartingPoints == 0 && At(scenario->StartingPoints[0], 0, 0));

	// More than eight: the executable writes the rest past the array, over
	// HouseIndices (the ninth over its first two words, the tenth's default
	// the words it lands on); with the fixes they are read and dropped.
	ini.WriteString("Header", "NumberStartingPoints", "10");
	ini.WriteString("Header", "Waypoint8", "7,8");
	ini.WriteString("Header", "Waypoint9", "1,2");
	for (int i = 0; i < 4; ++i) {
		scenario->HouseIndices[i] = 50 + i;
	}
	Check("start points: ten asked", scenario->ReadStartPoints(ini));
	Check("start points: the eighth kept, the coop spots unharmed", At(scenario->StartingPoints[7], 7, 8)
		&& scenario->NumCoopHumanStartSpots == 2 && scenario->NumberStartingPoints == 10);
	if constexpr (Fixes::Enabled) {
		Check("start points: past the eighth dropped (fix)", scenario->HouseIndices[0] == 50
			&& scenario->HouseIndices[1] == 51 && scenario->HouseIndices[2] == 52 && scenario->HouseIndices[3] == 53);
	} else {
		Check("start points: the ninth over HouseIndices, the tenth kept", scenario->HouseIndices[0] == 1
			&& scenario->HouseIndices[1] == 2 && scenario->HouseIndices[2] == 52 && scenario->HouseIndices[3] == 53);
	}
	delete scenario;
}

// --- RulesClass::Read_Colors ---

void TestColors()
{
	RulesClass & rules = *RulesClass::Instance;
	BSurface screen(1, 1, 2, nullptr);
	Surface * const savedPrimary = ScreenSurface::Primary;
	ScreenSurface::Primary = &screen;
	ColorScheme::ClearPaletteColors();
	FileSystem::UnitPalette.Entries[0] = ColorStruct{11, 22, 33};
	int const before = ColorScheme::Array.Count;

	CCINIClass none;
	Check("colours: no section, false", !rules.Read_Colors(&none) && ColorScheme::Array.Count == before);

	CCINIClass ini;
	ini.WriteString("Colors", "Gold", "10,20,30");
	ini.WriteString("Colors", "Red", "0,255,255");
	Check("colours: true", rules.Read_Colors(&ini));
	PaletteSchemeTable * const table = PaletteSchemeTable::Get();
	Check("colours: listed in the palette table", table->Names->Count == 2
		&& std::strcmp(table->Names->Items[0], "Gold") == 0 && std::strcmp(table->Names->Items[1], "Red") == 0
		&& table->Colors->Items[0] == HSVColor{10, 20, 30} && table->Colors->Items[1] == HSVColor{0, 255, 255});
	Check("colours: four schemes made", ColorScheme::Array.Count == before + 4);
	if (ColorScheme::Array.Count == before + 4) {
		ColorScheme * const gold1 = ColorScheme::Array.Items[before];
		ColorScheme * const gold53 = ColorScheme::Array.Items[before + 1];
		ColorScheme * const red1 = ColorScheme::Array.Items[before + 2];
		ColorScheme * const red53 = ColorScheme::Array.Items[before + 3];
		Check("colours: names and shade counts in order", std::strcmp(gold1->ID, "Gold") == 0 && gold1->ShadeCount == 1
			&& std::strcmp(gold53->ID, "Gold") == 0 && gold53->ShadeCount == 53 && std::strcmp(red1->ID, "Red") == 0
			&& red1->ShadeCount == 1 && std::strcmp(red53->ID, "Red") == 0 && red53->ShadeCount == 53);
		Check("colours: the base colour", gold1->BaseColor.R == 10 && gold1->BaseColor.G == 20 && gold1->BaseColor.B == 30);
		Check("colours: over the unit palette and TEMPERAT_PAL", gold1->Colors.Entries[0].R == 11
			&& gold1->Colors.Entries[0].G == 22 && gold1->Colors.Entries[0].B == 33 && gold1->LightConvert != nullptr
			&& gold1->LightConvert->UsedPalette2 == &FileSystem::TEMPERAT_PAL);
	}
	// Again: the colours listed twice more, no new schemes.
	rules.Read_Colors(&ini);
	Check("colours again: listed again, the schemes found", table->Names->Count == 4
		&& ColorScheme::Array.Count == before + 4);

	while (ColorScheme::Array.Count > before) {
		delete ColorScheme::Array.Items[ColorScheme::Array.Count - 1];
	}
	ColorScheme::ClearPaletteColors();
	FileSystem::UnitPalette.Entries[0] = ColorStruct{0, 0, 0};
	ScreenSurface::Primary = savedPrimary;
}

// --- SuperWeaponTypeClass(char const *) ---

void TestSuperWeaponType()
{
	int const before = SuperWeaponTypeClass::Array.Count;
	SuperWeaponTypeClass * const first = new SuperWeaponTypeClass("NukeSpecial");
	SuperWeaponTypeClass * const second = new SuperWeaponTypeClass("LightningStormSpecial");
	Check("sw type: appended, indexed", SuperWeaponTypeClass::Array.Count == before + 2
		&& SuperWeaponTypeClass::Array.Items[before] == first && first->ArrayIndex == before
		&& second->ArrayIndex == before + 1 && SuperWeaponTypeClass::ArrayCount == before + 2
		&& SuperWeaponTypeClass::ArrayItems[before + 1] == second);
	Check("sw type: the name", std::strcmp(first->ID, "NukeSpecial") == 0);
	Check("sw type: -1 fields", first->RechargeVoice == -1 && first->ChargingVoice == -1 && first->ImpatientVoice == -1
		&& first->SuspendVoice == -1 && first->Type == -1 && first->SpecialSound == -1 && first->StartSound == -1
		&& first->FlashSidebarTabFrames == -1 && first->PreDependent == -1);
	Check("sw type: recharge 4500, powered", first->RechargeTime == 4500 && first->IsPowered);
	Check("sw type: the rest zero", first->WeaponType == nullptr && first->SidebarImage == nullptr && first->Action == 0
		&& first->AuxBuilding == nullptr && !first->UseChargeDrain && !first->DisableableFromShell && !first->AIDefendAgainst
		&& !first->PreClick && !first->PostClick && !first->ShowTimer && !first->ManualControl && first->Range == 0.0f
		&& first->LineMultiplier == 0);
	Check("sw type: the sidebar image named as the type", std::strcmp(first->SidebarImageFile, "NukeSpecial") == 0
		&& first->zero_E4 == 0);
	// A full-length name: 24 characters fill the file name, the 25th
	// byte (the terminator) goes into zero_E4.
	SuperWeaponTypeClass * const third = new SuperWeaponTypeClass("ABCDEFGHIJKLMNOPQRSTUVWX");
	Check("sw type: 24 characters", std::memcmp(third->SidebarImageFile, "ABCDEFGHIJKLMNOPQRSTUVWX", 24) == 0
		&& third->zero_E4 == 0);
	SuperWeaponTypeClass::Array.Count = before;
	delete third;
	delete second;
	delete first;
}

} // namespace

int main()
{
	static World world;
	theWorld = &world;
	TestScroll();
	TestButtonDraw();
	TestSetToolTip();
	TestResume();
	TestStartPoints();
	TestColors();
	TestSuperWeaponType();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
