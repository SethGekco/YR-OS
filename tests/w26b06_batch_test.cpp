// Wave 26 batch B06 (upper range): the session's option defaults and its
// dump, a shape frame's transparency flag, the SHA straw, the ship's
// slope and head-to helpers, the side's destructor, the sidebar's tab,
// strip and cameo-button helpers, the skirmish dialog's combo mappings,
// the slave manager's loading constructor and the slider's assignment.
//
// Expected values by hand, read off the pseudocode and the disassembly
// (the SHA-1 digests are the standard test vectors of "abc" and of no
// bytes). The scroll rows: a sidebar 382 high at Y 0, StripTop 0, side 0:
// (382 - 0x1A - 7) / 50 = 6 rows (12 slots).
//
// VERIFIES 0x697050
// VERIFIES 0x698CB0
// VERIFIES 0x69E8D0
// VERIFIES 0x69E9F0
// VERIFIES 0x69EA30
// VERIFIES 0x69F0C0
// VERIFIES 0x69F1B0
// VERIFIES 0x69F210
// VERIFIES 0x69F5E0
// VERIFIES 0x6A0470
// VERIFIES 0x6A04C0
// VERIFIES 0x6A4610
// VERIFIES 0x6A4D10
// VERIFIES 0x6A4E40
// VERIFIES 0x6A6220
// VERIFIES 0x6A6290
// VERIFIES 0x6A67A0
// VERIFIES 0x6A6820
// VERIFIES 0x6A74A0
// VERIFIES 0x6A76F0
// VERIFIES 0x6A7760
// VERIFIES 0x6A8080
// VERIFIES 0x6A8090
// VERIFIES 0x6A8160
// VERIFIES 0x6A8180
// VERIFIES 0x6A8860
// VERIFIES 0x6A8920
// VERIFIES 0x6A89B0
// VERIFIES 0x6A89E0
// VERIFIES 0x6A8B10
// VERIFIES 0x6A94F0
// VERIFIES 0x6AACB0
// VERIFIES 0x6AACE0
// VERIFIES 0x6ABA20
// VERIFIES 0x6ABA60
// VERIFIES 0x6ABD10
// VERIFIES 0x6AC3E0
// VERIFIES 0x6AC740
// VERIFIES 0x6ACB60
// VERIFIES 0x6ACBC0
// VERIFIES 0x6ACC20
// VERIFIES 0x6AF440
// VERIFIES 0x4B56E0
#include "w10a_world.h"

#include "display/displayclass.h"
#include "graphics/sidebarpalette.h"
#include "game/globals.h"
#include "graphics/matrix3d.h"
#include "graphics/matrix3dmath.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "locomotion/shiplocomotionclass.h"
#include "rules/rulesclass.h"
#include "runtime/shastraw.h"
#include "scenario/scenarioclass.h"
#include "session/multimission.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "side/sideclass.h"
#include "sidebar/sidebarclass.h"
#include "spawn/slavemanagerclass.h"
#include "super/superweapontypeclass.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "ui/shapebuttonclass.h"
#include "ui/skirmishdialog.h"
#include "ui/sliderclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>

using namespace W10a;

namespace {

void TestSessionOptions()
{
	SessionOptionsClass const options;
	bool slots = true;
	for (int i = 0; i < 8; ++i) {
		slots = slots && options.SlotData[i][0] == 0 && options.SlotData[i][1] == 0 && options.SlotData[i][2] == 0;
	}
	Check("options: the integers", options.MPGameMode == 0 && options.ScenIndex == 0 && options.GameSpeed == 1
		&& options.Credits == 10000 && options.UnitCount == 10);
	Check("options: the flags", options.ShortGame && options.SuperWeaponsAllowed && options.BuildOffAlly
		&& options.MCVRepacks && options.CratesAppear);
	Check("options: the slots", slots);
}

std::string Dumped(SessionClass & session)
{
	std::FILE * const file = std::tmpfile();
	bool const answer = session.Dump(file);
	std::rewind(file);
	std::string text;
	char buffer[256];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
		text.append(buffer, got);
	}
	std::fclose(file);
	return answer ? text : std::string("false");
}

void TestDump()
{
	SessionClass & session = SessionClass::Instance;
	GameOptionsType const savedConfig = session.Config;
	int const savedMode = session.GameMode;
	int const savedCount = session.MPlayerCount;
	IPXAddressClass const savedRouter = session.RouterAddress;
	char savedHandle[20];
	std::memcpy(savedHandle, session.Handle, sizeof(savedHandle));
	int const savedAhead = Game::Network::MaxAhead;

	static MultiMission mission;
	mission.Description[0] = u'M';
	mission.Description[1] = u'p';
	session.MultiMission.AddItem(&mission);
	alignas(NodeNameType) static unsigned char nodeStorage[sizeof(NodeNameType)] = {};
	NodeNameType * const node = reinterpret_cast<NodeNameType *>(nodeStorage);
	unsigned char const address[10] = {0x01, 0x02, 0xA3, 0x04, 0x10, 0x20, 0x30, 0x40, 0x50, 0xFF};
	std::memcpy(node->Address, address, 10);
	NodeNameType::Array.AddItem(node);
	unsigned char const router[10] = {0, 0, 0, 0, 1, 2, 3, 4, 5, 6};
	std::memcpy(static_cast<void *>(&session.RouterAddress), router, 10);

	session.Config.ScenarioIndex = -3;
	std::strcpy(session.Handle, "Ada");
	session.MPlayerCount = 1;
	Game::Network::MaxAhead = 15;
	session.GameMode = 3;
	std::string const text = Dumped(session);
	Check("dump: a bad index becomes 0", session.Config.ScenarioIndex == 0);
	Check("dump: the head", text.rfind("BOGUS scenario index!?!\nScenario = M\nHandle = Ada\n"
		"Player Addr[0] = 0102A304:1020304050FF\n\nAddress = 00000000:010203040506\n\nMaxAhead = 15\n", 0) == 0);
	Check("dump: IPX", text.find("NumPlayers = 1\nOptions.Bases = ") != std::string::npos
		&& text.size() > 11 && text.compare(text.size() - 11, 11, "Type = IPX\n") == 0);
	session.GameMode = 4;
	session.MPlayerCount = 0;
	std::string const internet = Dumped(session);
	Check("dump: INTERNET, no players", internet.rfind("Scenario = M\nHandle = Ada\n\nAddress = ", 0) == 0
		&& internet.find("Type = INTERNET\n") != std::string::npos);
	session.GameMode = 0;
	Check("dump: unknown", Dumped(session).find("Type = !!Unknown!!\n") != std::string::npos);

	NodeNameType::Array.Clear();
	session.MultiMission.Clear();
	session.Config = savedConfig;
	session.GameMode = savedMode;
	session.MPlayerCount = savedCount;
	session.RouterAddress = savedRouter;
	std::memcpy(session.Handle, savedHandle, sizeof(savedHandle));
	Game::Network::MaxAhead = savedAhead;
}

void TestShape()
{
	alignas(4) static unsigned char bytes[8 + 3 * 0x18] = {};
	bytes[6] = 3; // Frames
	bytes[8 + 0x08] = 1;            // frame 0: transparent
	bytes[8 + 0x18 + 0x08] = 2;     // frame 1: compressed only
	bytes[8 + 0x30 + 0x08] = 3;     // frame 2: both
	SHPStruct * const shape = reinterpret_cast<SHPStruct *>(bytes);
	Check("shape: frame 0", shape->HasTransparency(0));
	Check("shape: frame 1", !shape->HasTransparency(1));
	Check("shape: frame 2", shape->HasTransparency(2));
	Check("shape: out of range", !shape->HasTransparency(3) && !shape->HasTransparency(-1));
}

class TextStraw : public Straw
{
public:
	int Get(void * buffer, int length) override
	{
		int const n = length < Left ? length : Left;
		std::memcpy(buffer, Text, static_cast<std::size_t>(n));
		Text += n;
		Left -= n;
		return n;
	}
	char const * Text = "abc";
	int Left = 3;
};

void TestShaStraw()
{
	unsigned char const abc[20] = {0xA9, 0x99, 0x3E, 0x36, 0x47, 0x06, 0x81, 0x6A, 0xBA, 0x3E,
		0x25, 0x71, 0x78, 0x50, 0xC2, 0x6C, 0x9C, 0xD0, 0xD8, 0x9D};
	unsigned char const empty[20] = {0xDA, 0x39, 0xA3, 0xEE, 0x5E, 0x6B, 0x4B, 0x0D, 0x32, 0x55,
		0xBF, 0xEF, 0x95, 0x60, 0x18, 0x90, 0xAF, 0xD8, 0x07, 0x09};
	{
		TextStraw source;
		SHAStraw sha;
		sha.Get_From(&source);
		char buffer[8] = {};
		Check("sha straw: no buffer", sha.Get(nullptr, 4) == 0 && sha.Get(buffer, 0) == 0);
		Check("sha straw: the bytes", sha.Get(buffer, 8) == 3 && std::memcmp(buffer, "abc", 3) == 0);
		unsigned char digest[20] = {};
		Check("sha straw: result", sha.Result(digest) == 20 && std::memcmp(digest, abc, 20) == 0);
	}
	{
		TextStraw source;
		SHAStraw sha;
		sha.IsDisabled = true;
		sha.Get_From(&source);
		char buffer[8] = {};
		Check("sha straw: disabled passes the bytes", sha.Get(buffer, 8) == 3);
		unsigned char digest[20] = {};
		sha.Result(digest);
		Check("sha straw: disabled hashes nothing", std::memcmp(digest, empty, 20) == 0);
	}
}

bool SameMatrix(Matrix3D const & left, Matrix3D const & right)
{
	return std::memcmp(&left, &right, sizeof(Matrix3D)) == 0;
}

void TestShip()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 100;
	ShipLocomotionClass loco;
	loco.SlopeRate = 0;
	Check("ship progress: no rate", loco.Slope_Progress() == 1.0);
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = Unsorted::CurrentFrame - 1;
	loco.SlopeTimer.TimeLeft = 3;
	Check("ship progress: two of four left", loco.Slope_Progress() == 0.5);
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 1;
	Check("ship progress: a stopped timer", loco.Slope_Progress() == 0.75);

	Matrix3D identity;
	Matrix3D_MakeIdentity(&identity);
	loco.SlopeRate = 0;
	loco.CurrentRamp = 0;
	Check("ship slope matrix: flat", SameMatrix(loco.Slope_Matrix(), identity));
	loco.CurrentRamp = 3;
	Matrix3D ramp;
	CopyVoxelRampMatrix(&ramp, 3);
	Check("ship slope matrix: the ramp", SameMatrix(loco.Slope_Matrix(), ramp));
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 2;
	loco.PreviousRamp = 1;
	Matrix3D blend;
	BlendVoxelRampMatrix(&blend, 1, 3, 0.5);
	Check("ship slope matrix: halfway", SameMatrix(loco.Slope_Matrix(), blend));

	loco.CurrentRamp = 2;
	loco.PreviousRamp = 7;
	loco.SlopeRate = 0;
	loco.Start_Slope(2);
	Check("ship start slope: the same ramp", loco.PreviousRamp == 7 && loco.SlopeRate == 0);
	loco.Start_Slope(5);
	Check("ship start slope: three frames", loco.CurrentRamp == 5 && loco.PreviousRamp == 2 && loco.SlopeRate == 3
		&& loco.SlopeTimer.TimeLeft == 3 && loco.SlopeTimer.StartTime == Unsorted::CurrentFrame);

	CoordStruct const zero{0, 0, 0};
	loco.HeadToCoord = CoordStruct{1, 2, 3};
	loco.IsDriving = true;
	Check("ship clear head to: was set", loco.Clear_Head_To() && loco.HeadToCoord.X == 0 && !loco.IsDriving);
	Check("ship clear head to: was not", !loco.Clear_Head_To());
	loco.HeadToCoord = CoordStruct{4, 5, 6};
	loco.IsDriving = true;
	Check("ship set head to: zero", !loco.Set_Head_To(zero) && loco.HeadToCoord.X == 0 && loco.HeadToCoord.Z == 0
		&& !loco.IsDriving);

	alignas(TechnoClass) static unsigned char technoStorage[sizeof(TechnoClass)];
	TechnoClass * const techno = reinterpret_cast<TechnoClass *>(technoStorage);
	loco.LinkedTo = techno;
	loco.SlopeRate = 0;
	techno->AngleRotatedSideways = 0.004f;
	techno->AngleRotatedForwards = -0.004f;
	Check("ship upright: both angles small", loco.Is_Upright());
	techno->AngleRotatedSideways = 0.006f;
	Check("ship upright: tilted sideways", !loco.Is_Upright());
	techno->AngleRotatedSideways = 0.0f;
	loco.SlopeRate = 4;
	loco.SlopeTimer.StartTime = -1;
	loco.SlopeTimer.TimeLeft = 1;
	Check("ship upright: still tipping", !loco.Is_Upright());
	loco.LinkedTo = nullptr;
	Unsorted::CurrentFrame = savedFrame;
}

void TestSide()
{
	static RulesClass rules;
	RulesClass * const savedRules = RulesClass::Instance;
	RulesClass::Instance = &rules;
	int const before = SideClass::Array.Count;
	SideClass * const side = new SideClass("W26B06");
	Check("side: joined", SideClass::Array.Count == before + 1);
	delete side;
	Check("side: left", SideClass::Array.Count == before);
	RulesClass::Instance = savedRules;
}

// SidebarClass::TabButtons' exit routine runs ShapeButtonClass's
// destructor on each.
static_assert(!std::is_trivially_destructible_v<ShapeButtonClass>);

void TestGadgets()
{
	SBGadgetClass const gadget;
	Check("sb gadget", gadget.X == 0 && gadget.Y == 0 && gadget.Width == 1 && gadget.Height == 1
		&& gadget.Flags == 8 && !gadget.IsSticky);
	SelectClass select;
	Check("select", select.Width == 0x3C && select.Height == 0x30 && select.Flags == 0x19 && select.ID == 0
		&& select.Strip == nullptr && select.Slot == 0);
	StripClass * const strip = reinterpret_cast<StripClass *>(static_cast<std::uintptr_t>(0x40));
	select.Set_Slot(strip, 7);
	Check("select: set slot", select.Strip == strip && select.Slot == 7);
	select.Strip = nullptr;
	bool const savedLocked = Unsorted::UserInputLocked;
	select.IsMouseOver = true;
	Unsorted::UserInputLocked = false;
	Check("select: hovered", select.Is_Hovered());
	Unsorted::UserInputLocked = true;
	Check("select: locked", !select.Is_Hovered());
	select.IsMouseOver = false;
	Unsorted::UserInputLocked = false;
	Check("select: not over", !select.Is_Hovered());
	Unsorted::UserInputLocked = savedLocked;
}

void TestSidebar()
{
	static SidebarClass bar;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedTop = SidebarClass::StripTop;
	int const savedObserverRows = SidebarClass::ObserverRowCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass * const savedObserver = HouseClass::Observer;
	int const savedSide = scenario.PlayerSideIndex;
	void * const savedAnim = SidebarClass::unknown_B0B478;
	int const savedFrame = Unsorted::CurrentFrame;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 382};
	SidebarClass::StripTop = 0;
	scenario.PlayerSideIndex = 0;
	HouseClass * const someone = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000));
	HouseClass::CurrentPlayer = someone;
	HouseClass::Observer = nullptr;
	SidebarClass::unknown_B0B478 = nullptr;

	Check("visible rows", SidebarClass::Visible_Rows() == 6);
	scenario.PlayerSideIndex = 1;
	Check("visible rows: side 1", SidebarClass::Visible_Rows() == 7);
	scenario.PlayerSideIndex = 0;

	int const savedColumn = SidebarClass::CameoColumnSpacing;
	int const savedRow = SidebarClass::CameoRowSpacing;
	SidebarClass::CameoColumnSpacing = 62;
	SidebarClass::CameoRowSpacing = 50;
	Check("column offset", SidebarClass::Column_Offset(2) == 124);
	Check("row offset", SidebarClass::Row_Offset(3) == 151);
	SidebarClass::CameoColumnSpacing = savedColumn;
	SidebarClass::CameoRowSpacing = savedRow;

	// First tab with cameos.
	for (StripClass & strip : bar.Tabs) {
		strip.CameoCount = 0;
	}
	Check("first tab: none", bar.First_Tab_With_Cameos() == -1);
	bar.Tabs[2].CameoCount = 3;
	Check("first tab: 2", bar.First_Tab_With_Cameos() == 2);

	// The two toggles (the paths that leave the flag set or unchanged).
	bar.unknown_bool_5515 = false;
	bar.SidebarNeedsRedraw = false;
	Check("toggle 5515: clear stays clear", !bar.Toggle_unknown_5515(0) && !bar.unknown_bool_5515
		&& !bar.SidebarNeedsRedraw);
	Check("toggle 5515: flipped on", !bar.Toggle_unknown_5515(-1) && bar.unknown_bool_5515 && bar.SidebarNeedsRedraw);
	bar.SidebarNeedsRedraw = false;
	Check("toggle 5515: set stays set", bar.Toggle_unknown_5515(1) && bar.unknown_bool_5515 && !bar.SidebarNeedsRedraw);
	bar.unknown_bool_5514 = false;
	Check("toggle 5514: set", !bar.Toggle_unknown_5514(1) && bar.unknown_bool_5514 && bar.SidebarNeedsRedraw);
	bar.unknown_bool_5514 = false;
	bar.SidebarNeedsRedraw = false;
	Check("toggle 5514: 2 clears, clear stays clear", !bar.Toggle_unknown_5514(2) && !bar.unknown_bool_5514
		&& !bar.SidebarNeedsRedraw);

	// Tab gained cameos: no tab has any, the animation starts.
	for (StripClass & strip : bar.Tabs) {
		strip.CameoCount = 0;
	}
	bar.ActiveTabIndex = 0;
	SidebarClass::unknown_B0B478 = &bar;
	bar.unknown_5398 = 7;
	bar.unknown_5394 = 7;
	SidebarClass::TabButtons[1].Disabled = true;
	bar.Tab_Gained_Cameos(1);
	Check("gained: animation", bar.unknown_5398 == 1 && bar.unknown_5394 == 0);
	Check("gained: button enabled", !SidebarClass::TabButtons[1].Disabled);
	SidebarClass::unknown_B0B478 = nullptr;

	// Tab lost cameos: the first tab with some is the one showing.
	bar.Tabs[2].CameoCount = 3;
	bar.ActiveTabIndex = 2;
	bar.Tab_Lost_Cameos(1);
	Check("lost: button disabled, tab kept", SidebarClass::TabButtons[1].Disabled && bar.ActiveTabIndex == 2);
	// None left: the animation runs down from the shape's frame count.
	alignas(4) static unsigned char animShape[8] = {0, 0, 0, 0, 0, 0, 9, 0};
	SidebarClass::unknown_B0B478 = animShape;
	bar.Tabs[2].CameoCount = 0;
	bar.Tab_Lost_Cameos(2);
	Check("lost: none left", bar.unknown_5398 == -1 && bar.unknown_5394 == 9 && bar.ActiveTabIndex == 2);
	SidebarClass::unknown_B0B478 = nullptr;
	// Another tab has cameos: it is shown.
	bar.Tabs[3].CameoCount = 2;
	bar.Tabs[3].Index = 3;
	bar.Tabs[2].Index = 2;
	SidebarClass::CameosChanged = false;
	bar.SidebarBackgroundNeedsRedraw = false;
	bar.Tab_Lost_Cameos(1);
	Check("lost: the next tab shown", bar.ActiveTabIndex == 3 && bar.Tabs[3].AllowedToDraw && !bar.Tabs[2].AllowedToDraw
		&& SidebarClass::CameosChanged && bar.SidebarBackgroundNeedsRedraw);
	Check("lost: its buttons listed", SelectClass::Buttons[3 * 60].GetPrev() != nullptr
		|| SelectClass::Buttons[3 * 60].GetNext() != nullptr);
	for (int i = 0; i < 60; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[3 * 60 + i]);
	}

	// Show tab.
	bar.Tabs[1].Index = 1;
	bar.Tabs[1].AllowedToDraw = false;
	SidebarClass::CameosChanged = false;
	bar.SidebarBackgroundNeedsRedraw = false;
	bar.Show_Tab(1);
	Check("show tab", bar.ActiveTabIndex == 1 && bar.Tabs[1].AllowedToDraw && SidebarClass::CameosChanged
		&& !bar.SidebarBackgroundNeedsRedraw);
	for (int i = 0; i < 60; ++i) {
		DisplayClass::Instance.RemoveButton(&SelectClass::Buttons[60 + i]);
	}

	// Flashing tabs.
	Unsorted::CurrentFrame = 23; // 7 frames to 30, an odd tenth
	SidebarClass::Flash_Tab(2);
	ShapeButtonClass & tab = SidebarClass::TabButtons[2];
	Check("flash tab", tab.FlashDelay == 10 && tab.FlashCounter == 17 && !tab.IsToFlash && SidebarClass::CameosChanged);
	SidebarClass::Stop_Flash_Tab(2);
	Unsorted::CurrentFrame = 15; // 5 frames to 20
	SidebarClass::Flash_Tab(2);
	Check("flash tab: even", tab.FlashCounter == 15 && tab.IsToFlash);
	SidebarClass::Stop_Flash_Tab(2);
	Check("stop flash", !tab.IsFlashing());

	// Strip scrolls: 6 rows.
	StripClass & strip = bar.Tabs[0];
	strip.TopRowIndex = 0;
	strip.unknown_48 = 5;
	strip.CameoCount = 12;
	Check("strip scroll: up at the top", !strip.Scroll(true) && strip.unknown_48 == 5);
	Check("strip scroll: nothing below", !strip.Scroll(false) && !strip.Scroll_Rows(false, 3) && !strip.Scroll_Page(false));
	strip.CameoCount = 13;
	Check("strip scroll: down", strip.Scroll(false) && strip.unknown_48 == 6);
	Check("strip scroll rows: down", strip.Scroll_Rows(false, 3) && strip.unknown_48 == 9);
	Check("strip scroll page: down", strip.Scroll_Page(false) && strip.unknown_48 == 15);
	strip.TopRowIndex = 1;
	Check("strip scroll: up", strip.Scroll(true) && strip.unknown_48 == 14);
	Check("strip scroll rows: up", strip.Scroll_Rows(true, 4) && strip.unknown_48 == 10);
	Check("strip scroll page: up", strip.Scroll_Page(true) && strip.unknown_48 == 4);
	HouseClass::Observer = someone;
	SidebarClass::ObserverRowCount = 5;
	strip.TopRowIndex = 1;
	Check("strip observer: 3 + 1 below 5", strip.Scroll_Page(false) && strip.unknown_48 == 5);
	strip.TopRowIndex = 2;
	Check("strip observer: 3 + 2 not below 5", !strip.Scroll(false) && !strip.Scroll_Rows(false, 2));
	HouseClass::Observer = nullptr;
	strip.NeedsRedraw = false;
	strip.Flag_To_Redraw();
	Check("strip redraw", strip.NeedsRedraw);

	// Cameo progress, factory and flash.
	strip.Cameos[1].CurrentFactory = nullptr;
	strip.Cameos[1].unknown_10 = 1;
	strip.Cameos[1].Progress.Value = 9;
	Check("progress: halfway to the stage", strip.Cameo_Progress(1) == 4);
	strip.Cameos[1].unknown_10 = 0;
	Check("progress: no factory", strip.Cameo_Progress(1) == 0);
	strip.CameoCount = 2;
	strip.Cameos[0].ItemType = AbstractType::Unit;
	strip.Cameos[0].ItemIndex = 4;
	strip.Cameos[1].ItemType = AbstractType::Infantry;
	strip.Cameos[1].ItemIndex = 4;
	FactoryClass * const factory = reinterpret_cast<FactoryClass *>(static_cast<std::uintptr_t>(0x2000));
	strip.NeedsRedraw = false;
	strip.unknown_3D = 0;
	Check("set factory: found", strip.Set_Factory(factory, AbstractType::Infantry, 4) && strip.Cameos[1].CurrentFactory == factory
		&& strip.Cameos[0].CurrentFactory == nullptr && strip.NeedsRedraw && strip.unknown_3D == 1);
	Check("set factory: not listed", !strip.Set_Factory(factory, AbstractType::Aircraft, 4));
	strip.Cameos[1].CurrentFactory = nullptr;
	Unsorted::CurrentFrame = 100;
	strip.Cameos[0].FlashEndFrame = 0;
	strip.Cameos[1].FlashEndFrame = 0;
	strip.Flash_Cameo(4, 30);
	Check("flash cameo: the first of the index", strip.Cameos[0].FlashEndFrame == 130 && strip.Cameos[1].FlashEndFrame == 0);

	for (StripClass & each : bar.Tabs) {
		each.CameoCount = 0;
	}
	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
	SidebarClass::ObserverRowCount = savedObserverRows;
	HouseClass::CurrentPlayer = savedPlayer;
	HouseClass::Observer = savedObserver;
	scenario.PlayerSideIndex = savedSide;
	SidebarClass::unknown_B0B478 = savedAnim;
	Unsorted::CurrentFrame = savedFrame;
}

void TestSuperCameo()
{
	SuperWeaponTypeClass ** const savedItems = SuperWeaponTypeClass::ArrayItems;
	int const savedCount = SuperWeaponTypeClass::ArrayCount;
	alignas(SuperWeaponTypeClass) static unsigned char storage[sizeof(SuperWeaponTypeClass)];
	SuperWeaponTypeClass * const type = reinterpret_cast<SuperWeaponTypeClass *>(storage);
	SHPStruct * const image = reinterpret_cast<SHPStruct *>(static_cast<std::uintptr_t>(0x3000));
	type->SidebarImage = image;
	SuperWeaponTypeClass * items[1] = {type};
	SuperWeaponTypeClass::ArrayItems = items;
	SuperWeaponTypeClass::ArrayCount = 1;
	Check("super cameo", StripClass::Super_Cameo(0) == image);
	Check("super cameo: out of range", StripClass::Super_Cameo(1) == nullptr && StripClass::Super_Cameo(0xFFFFFFFFu) == nullptr);
	SuperWeaponTypeClass::ArrayItems = savedItems;
	SuperWeaponTypeClass::ArrayCount = savedCount;
}

void TestStripOneTime()
{
	SHPStruct * const saved = FileSystem::DARKEN_SHP;
	FileSystem::DARKEN_SHP = reinterpret_cast<SHPStruct *>(static_cast<std::uintptr_t>(0x5000));
	StripClass::One_Time(3);
	Check("strip one time: no mixes, no shape", FileSystem::DARKEN_SHP == nullptr);
	FileSystem::DARKEN_SHP = saved;
}

void TestSkirmish()
{
	int const ids[7] = {0x50B, 0x50E, 0x516, 0x51A, 0x51B, 0x51C, 0x51D};
	bool ok = true;
	for (int i = 0; i < 7; ++i) {
		ok = ok && SkirmishDialog::Player_Combo_Of(i) == ids[i] && SkirmishDialog::Place_Of_Player_Combo(ids[i]) == i;
	}
	Check("skirmish: the seven combos", ok);
	Check("skirmish: others", SkirmishDialog::Player_Combo_Of(7) == -1 && SkirmishDialog::Player_Combo_Of(-1) == -1
		&& SkirmishDialog::Place_Of_Player_Combo(0x50C) == -1);
	// A loaded table without labels (as w23d stages it): every label is
	// MISSING. Put back at the end.
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedLabelCount = StringTable::LabelCount;
	int const savedValueCount = StringTable::ValueCount;
	bool const savedLoaded = StringTable::IsLoaded;
	CSFLabel * const labels = new CSFLabel[1];
	StringTable::Labels = labels;
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	Check("skirmish: none", std::u16string(SkirmishDialog::Computer_Name(-1)) == u"MISSING:'STT:PlayerNone'");
	Check("skirmish: easy", std::u16string(SkirmishDialog::Computer_Name(2)) == u"MISSING:'STT:PlayerDumbAI'");
	Check("skirmish: normal", std::u16string(SkirmishDialog::Computer_Name(1)) == u"MISSING:'STT:PlayerSmartAI'");
	Check("skirmish: hard", std::u16string(SkirmishDialog::Computer_Name(0)) == u"MISSING:'STT:PlayerGeniusAI'");
	Check("skirmish: other", SkirmishDialog::Computer_Name(3) == nullptr);
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedLabelCount;
	StringTable::ValueCount = savedValueCount;
	StringTable::IsLoaded = savedLoaded;
	delete[] labels;
}

void TestSlaveManager()
{
	int const savedFrame = Unsorted::CurrentFrame;
	Unsorted::CurrentFrame = 77;
	int const before = SlaveManagerClass::Array.Count;
	SlaveManagerClass manager;
	manager.SlaveNodes.CapacityIncrement = 3;
	manager.RespawnTimer.TimeLeft = 5;
	manager.ConstructLoading();
	Check("slave loading: vector", manager.SlaveNodes.Count == 0 && manager.SlaveNodes.CapacityIncrement == 10);
	Check("slave loading: timer", manager.RespawnTimer.StartTime == 77 && manager.RespawnTimer.TimeLeft == 0);
	Check("slave loading: not in the array", SlaveManagerClass::Array.Count == before);
	Unsorted::CurrentFrame = savedFrame;
}

void TestSlider()
{
	SliderClass from;
	SliderClass to;
	from.X = 1;
	from.Y = 2;
	from.Width = 3;
	from.Height = 4;
	from.NeedsRedraw = true;
	from.IsSticky = true;
	from.Disabled = true;
	from.Flags = 0x15;
	from.ID = 9;
	from.IsColorized = true;
	from.HasThumb = true;
	from.IsHorizontal = true;
	from.MaxValue = 50;
	from.CurrentValue = 20;
	from.ClickDiff = 3;
	ShapeButtonClass * const plus = reinterpret_cast<ShapeButtonClass *>(static_cast<std::uintptr_t>(0x4000));
	from.PlusGadget = plus;
	from.BelongToList = true;
	from.Thumb = 6;
	from.ThumbSize = 7;
	from.ThumbStart = 8;
	Check("slider assign: answers itself", &(to = from) == &to);
	Check("slider assign: the gadget", to.X == 1 && to.Y == 2 && to.Width == 3 && to.Height == 4 && to.NeedsRedraw
		&& to.IsSticky && to.Disabled && to.Flags == 0x15);
	Check("slider assign: control and gauge", to.ID == 9 && to.IsColorized && to.HasThumb && to.IsHorizontal
		&& to.MaxValue == 50 && to.CurrentValue == 20 && to.ClickDiff == 3);
	Check("slider assign: the slider", to.PlusGadget == plus && to.MinusGadget == nullptr && to.BelongToList
		&& to.Thumb == 6 && to.ThumbSize == 7 && to.ThumbStart == 8);
	from.PlusGadget = nullptr;
	to.PlusGadget = nullptr;
}

} // namespace

int main()
{
	static World world;
	TestSessionOptions();
	TestDump();
	TestShape();
	TestShaStraw();
	TestShip();
	TestSide();
	TestGadgets();
	TestSidebar();
	TestSuperCameo();
	TestStripOneTime();
	TestSkirmish();
	TestSlaveManager();
	TestSlider();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
