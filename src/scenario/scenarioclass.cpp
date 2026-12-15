#include "scenario/scenarioclass.h"

#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/delta2.h"
#include "library/delta3.h"
#include "library/delta4.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "trigger/tagclass.h"

#include "cell/cellclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "trigger/waypointname.h"

CellStruct UndefinedWaypointCell = {0, 0}; // 0xB05458

// gamemd 0x68BCC0 ScenarioClass::GetWaypointCoords(CellStruct * dest, int index) const
void ScenarioClass::GetWaypointCoords(CellStruct * dest, int index) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		if (Library::Delta2::Far_Waypoint(index, dest)) {
			return;
		}
	}
	// No range check in the original either.
	*dest = Waypoints[index];
}

// gamemd 0x68BD80 ScenarioClass::IsDefinedWaypoint(int index) const
bool ScenarioClass::IsDefinedWaypoint(int index) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		int const far = Library::Delta2::Far_Defined(index);
		if (far >= 0) {
			return far != 0;
		}
	}
	if (index < WaypointCount && index >= 0) {
		CellStruct const & cell = Waypoints[index];
		if (cell.X != UndefinedWaypointCell.X || cell.Y != UndefinedWaypointCell.Y) {
			return true;
		}
	}
	return false;
}

ScenarioClass * ScenarioClass::Instance = nullptr;

// gamemd 0x68BCB0 ScenarioClass::NextUniqueID() (?)
int ScenarioClass::NextUniqueID()
{
	// The pseudocode shows no return value; the new count is left in EAX
	// and the one caller (0x410230) stores it.
	UniqueID = UniqueID + 1;
	return UniqueID;
}

// gamemd 0x555AC0 ScenarioClass::ScenarioLighting(int *, int *, int *)
void ScenarioClass::ScenarioLighting(int * red, int * green, int * blue)
{
	// A __fastcall: red in ECX, green in EDX, blue on the stack.
	int * const channels[3] = {red, green, blue};
	for (int * channel : channels) {
		if (*channel > 999) {
			*channel = 1000;
		}
	}
	for (int * channel : channels) {
		if (*channel < 1) {
			*channel = 0;
		}
	}
	// The low bits are masked away by the detail level; any other level
	// (the executable only knows 0 to 2) leaves the values alone.
	int mask;
	switch (GameOptionsClass::Instance.DetailLevel) {
	case 0:
		mask = ~0x7F;
		break;
	case 1:
		mask = ~0x3F;
		break;
	case 2:
		mask = ~0x1F;
		break;
	default:
		return;
	}
	for (int * channel : channels) {
		*channel &= mask;
	}
}

#include "convert/colorscheme.h"
#include "lighting/lightconvertclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

// gamemd 0x53AD00 ScenarioClass::RecalcLighting(int, int, int, bool)
void ScenarioClass::RecalcLighting(int red, int green, int blue, bool tint)
{
	for (int i = 0; i < LightConvertClass::Array.Count; ++i) { // 0x87F698
		LightConvertClass::Array.Items[i]->UpdateColors(red, green, blue, tint); // slot 1
	}
	for (int i = 0; i < ColorScheme::Array.Count; ++i) { // 0xB054D0
		ColorScheme * const scheme = ColorScheme::Array.Items[i];
		if (scheme->ShadeCount > 1) { // +0x310
			scheme->LightConvert->UpdateColors(red, green, blue, tint); // +0x30C
		}
	}
	// The extra palettes (YRpp: UpdateHashPalLighting 0x53AC80, inlined).
	HashIterator it;
	for (DynamicVectorClass<ColorScheme *> * schemes = ColorScheme::GetPaletteSchemesFromIterator(&it); // 0x626690
		 schemes != nullptr; schemes = ColorScheme::GetPaletteSchemesFromIterator(&it)) {
		// LIBRARY Delta4 (Phobos 0.4): the whole list.
		int const count = Library::Points ? Library::Delta4::Palette_Count(ColorScheme::GetNumberOfSchemes(), schemes->Count)
			: ColorScheme::GetNumberOfSchemes(); // 0x626C60
		for (int i = 0; i < count; ++i) {
			// FIX ScenarioPaletteSchemesShort: the executable reads Items[i]
			// for every colour of the colour table, past the end of a list
			// made before colours were added (it holds fewer); this passes
			// over the schemes the list lacks.
			if (!Fixes::Enabled || i < schemes->Count) {
				schemes->Items[i]->LightConvert->UpdateColors(red, green, blue, tint);
			}
		}
	}
	UpdateCellLighting(); // 0x4AE4C0 (ECX still holds the map object, unused)
	MapClass::Instance.RedrawSidebar(1); // 0x87F7E8; 0x4F42F0
}

// gamemd 0x53AC80 ScenarioClass::UpdateHashPalLighting(int, int, int, bool)
void ScenarioClass::UpdateHashPalLighting(int red, int green, int blue, bool tint)
{
	HashIterator it; // all zero
	for (DynamicVectorClass<ColorScheme *> * schemes = ColorScheme::GetPaletteSchemesFromIterator(&it); // 0x626690
		 schemes != nullptr; schemes = ColorScheme::GetPaletteSchemesFromIterator(&it)) {
		// LIBRARY Delta4 (Phobos 0.4): the whole list.
		int const count = Library::Points ? Library::Delta4::Palette_Count(ColorScheme::GetNumberOfSchemes(), schemes->Count)
			: ColorScheme::GetNumberOfSchemes(); // 0x626C60, asked again for each palette
		for (int i = 0; i < count; ++i) {
			// Items[i] unchecked, as in RecalcLighting (see FIX
			// ScenarioPaletteSchemesShort).
			if (!Fixes::Enabled || i < schemes->Count) {
				schemes->Items[i]->LightConvert->UpdateColors(red, green, blue, tint); // +0x30C, slot 1
			}
		}
	}
}

// gamemd 0x53C280 ScenarioClass::UpdateLighting()
void ScenarioClass::UpdateLighting()
{
	ScenarioClass * const scenario = Instance; // 0xA8B230
	// Each tint component times ten, as value * 1000 / 100 in 32-bit
	// arithmetic (the product wraps, the division is signed); blue is
	// worked out first, then green, then red.
	auto const tenfold = [](int value) {
		return static_cast<int>(static_cast<unsigned>(value) * 1000u) / 100;
	};
	auto const towards = [&](int ambient, LightingStruct const & lighting) {
		scenario->AmbientTarget = ambient; // +0x3530
		int const blue = tenfold(lighting.Tint.Blue);
		int const green = tenfold(lighting.Tint.Green);
		int const red = tenfold(lighting.Tint.Red);
		RecalcLighting(red, green, blue, true); // 0x53AD00
	};
	if (NukeFlash::Status == 1 || ChronoScreenEffect::Status != 0) { // 0xA9FABC, 0xA9FAB0
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Light.* (Ares 0.2): the nuke's own lighting.
			if (LightingStruct const * const own = Library::Gamma2::Super_Lighting(0)) {
				towards(Library::Gamma2::Super_Ambient(0, scenario->NukeAmbient), *own);
				return;
			}
		}
		towards(scenario->NukeAmbient, scenario->NukeLighting); // +0x3560, +0x3564
	} else if (LightningStorm::Active) { // 0xA9FAB4
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's storm that
			// lights nothing leaves the map's own light.
			if (!Library::Alpha5::Storm_Lit()) {
				scenario->AmbientTarget = scenario->AmbientOriginal;
				RecalcLighting(-1, -1, -1, false);
				return;
			}
			// A clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha5::Storm_Lighting()) {
				towards(Library::Alpha5::Storm_Ambient(scenario->IonAmbient), *clone);
				return;
			}
		}
		towards(scenario->IonAmbient, scenario->IonLighting); // +0x3548, +0x354C
	} else if (PsyDom::Status != 0 && PsyDom::Status != 5) { // 0xA9FAC0
		if constexpr (Library::Points) {
			// LIBRARY Alpha3 DomLight (1.06): a clone's run that lights
			// nothing leaves the map's own light.
			if (!Library::Alpha2::Dominator_Lit()) {
				scenario->AmbientTarget = scenario->AmbientOriginal;
				RecalcLighting(-1, -1, -1, false);
				return;
			}
			// LIBRARY Alpha2 NewDominator (1.05): a clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha2::Dominator_Lighting()) {
				towards(Library::Alpha2::Dominator_Ambient(scenario->DominatorAmbient), *clone);
				return;
			}
		}
		towards(scenario->DominatorAmbient, scenario->DominatorLighting); // +0x357C, +0x3580
	} else {
		scenario->AmbientTarget = scenario->AmbientOriginal; // +0x3530 = +0x3528
		RecalcLighting(-1, -1, -1, false);
	}
}

// gamemd 0x4AE4C0 ScenarioClass::UpdateCellLighting()
void ScenarioClass::UpdateCellLighting()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		cell->UpdateCellLighting(); // 0x484680
	}
}

// gamemd 0x689760 ScenarioClass::GetGlobalVariable(int, bool *) const (?)
bool ScenarioClass::GetGlobalVariable(int index, bool * value) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric, unlimited variables (Phobos 0.3).
		int const answer = Library::Delta3::Variable_Get(index, true, value);
		if (answer != -1) {
			return answer != 0;
		}
	}
	if (index >= 0 && index < GlobalVariableCount) {
		*value = GlobalVariables[index].Value;
		return true;
	}
	return false;
}

// gamemd 0x689A00 ScenarioClass::GetLocalVariable(int, bool *) const (?)
bool ScenarioClass::GetLocalVariable(int index, bool * value) const
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric, unlimited variables (Phobos 0.3).
		int const answer = Library::Delta3::Variable_Get(index, false, value);
		if (answer != -1) {
			return answer != 0;
		}
	}
	if (index >= 0 && index < LocalVariableCount) {
		*value = LocalVariables[index].Value;
		return true;
	}
	return false;
}

// gamemd 0x68BD00 ScenarioClass::GetWaypointCoords3D(CoordStruct *, int) const (?)
CoordStruct * ScenarioClass::GetWaypointCoords3D(CoordStruct * result, int index) const
{
	// No range check on the waypoint in the original either.
	// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
	CellClass const * const cell = Library::Points ? Library::Delta2::Waypoint_Cell(index, Waypoints)
												   : MapClass::Instance.GetCellAt(Waypoints[index]);
	CoordStruct coords;
	cell->GetCoords(&coords);
	int z = coords.Z;
	// The cell's own GetCoords (slot 18) is asked, not the bridge-aware
	// slot 20; the bridge is added here from the height the executable
	// keeps at 0xB054BC (the cell level height times four).
	if ((cell->Flags & 0x500u) != 0) {
		z += InitialValues::g_b054bc;
	}
	result->X = coords.X;
	result->Y = coords.Y;
	result->Z = z;
	return result;
}

// gamemd 0x689670 ScenarioClass::SetGlobalVariable(unsigned, bool) (?)
bool ScenarioClass::SetGlobalVariable(unsigned index, bool value)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric, unlimited variables (Phobos 0.3): 1 or 0.
		int const answer = Library::Delta3::Variable_Set(static_cast<int>(index), true, value);
		if (answer != -1) {
			return answer != 0;
		}
	}
	if (index >= static_cast<unsigned>(GlobalVariableCount)) {
		return false;
	}
	bool const previous = GlobalVariables[index].Value;
	if (previous != value) {
		GlobalVariables[index].Value = value;
		VariablesChanged = true;
		TagClass::NotifyGlobalChanged(static_cast<int>(index));
	}
	return previous;
}

// gamemd 0x689910 ScenarioClass::SetLocalVariable(unsigned, bool) (?)
bool ScenarioClass::SetLocalVariable(unsigned index, bool value)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta3 numeric, unlimited variables (Phobos 0.3): 1 or 0.
		int const answer = Library::Delta3::Variable_Set(static_cast<int>(index), false, value);
		if (answer != -1) {
			return answer != 0;
		}
	}
	if (index >= static_cast<unsigned>(LocalVariableCount)) {
		return false;
	}
	bool const previous = LocalVariables[index].Value;
	if (previous != value) {
		LocalVariables[index].Value = value;
		VariablesChanged = true;
		TagClass::NotifyLocalChanged(static_cast<int>(index));
	}
	return previous;
}

#include <cstring>

// (0x68BF70 is the same body again: MapClass::GetCellAt, 0x5657A0, on
// 0x87F7E8 with the waypoint's cell. Nothing calls it.)
// gamemd 0x68BCE0 ScenarioClass::GetWaypointCell(int) const (?)
// gamemd 0x68BF70 ScenarioClass::GetWaypointCell(int) const (the second copy) (?)
CellClass * ScenarioClass::GetWaypointCell(int index) const
{
	// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
	return Library::Points ? Library::Delta2::Waypoint_Cell(index, Waypoints) : MapClass::Instance.GetCellAt(Waypoints[index]);
}

// gamemd 0x68BF50 ScenarioClass::SetWaypoint(int, CellStruct) (?)
void ScenarioClass::SetWaypoint(int index, CellStruct cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		if (Library::Delta2::Set_Far_Waypoint(index, cell)) {
			return;
		}
	}
	Waypoints[index] = cell;
}

// gamemd 0x68BD60 ScenarioClass::ClearWaypoints() (?)
void ScenarioClass::ClearWaypoints()
{
	for (int i = 0; i < WaypointCount; ++i) {
		Waypoints[i] = UndefinedWaypointCell;
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		Library::Delta2::Clear_Far_Waypoints();
	}
}

// gamemd 0x68BF30 ScenarioClass::ClearWaypoint(int) (?)
void ScenarioClass::ClearWaypoint(int index)
{
	if constexpr (Library::Points) {
		// LIBRARY Delta2 waypoints past 701 (Phobos 0.2).
		if (Library::Delta2::Clear_Far_Waypoint(index)) {
			return;
		}
	}
	Waypoints[index] = UndefinedWaypointCell; // +0x632; 0xB05458
}

// gamemd 0x68BF90 ScenarioClass::FirstFreeWaypointName() const (?)
// gamemd 0x68BFA6 ScenarioClass::FirstFreeWaypointName() const (no function starts there: part of 0x68BF90)
// gamemd 0x68BFB0 ScenarioClass::FirstFreeWaypointName() const (no function starts there: part of 0x68BF90)
char const * ScenarioClass::FirstFreeWaypointName() const
{
	// The undefined cell's two words are read once (0xB05458, 0xB0545A).
	CellStruct const undefined = UndefinedWaypointCell;
	for (int i = 0; i < WaypointCount; ++i) {
		// The loop head (0x68BFA6) also checks 0 <= i < 702 again, as an
		// inlined IsDefinedWaypoint would; it never fails here.
		CellStruct const & waypoint = Waypoints[i]; // +0x632
		if (waypoint.X == undefined.X && waypoint.Y == undefined.Y) {
			return Waypoint::Name(i); // 0x763610, a jump
		}
	}
	return ""; // 0x889F64
}

#include "campaign/campaignclass.h"
#include "housetype/housetypeclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

// gamemd 0x68BFE0 ScenarioClass::Required_CD() (?)
int ScenarioClass::Required_CD()
{
	if (SessionClass::Instance.GameMode == 0) { // 0xA8B238
		int const campaign = ScenarioClass::Instance->CampaignIndex; // 0xA8B230; +0x34CC
		if (campaign == -1) {
			return 0;
		}
		return CampaignClass::ArrayItems[campaign]->idxCD; // 0xA83CFC; +0x98
	}
	int country = NodeNameType::Array.Items[0]->Country; // 0xA8DA78; +0x4B
	if (country == -3) {
		country = 0;
	}
	return HouseTypeClass::ArrayItems[country]->SideIndex; // 0xA83C9C; +0xBC
}

// gamemd 0x68C030 ScenarioClass::GetHouseIndex(int) const (?)
int ScenarioClass::GetHouseIndex(int position) const
{
	if (position >= 0 && position < 16) {
		return HouseIndices[position];
	}
	return -1;
}

// gamemd 0x686700 ScenarioClass::SetFileName(char const *) (?)
void ScenarioClass::SetFileName(char const * name)
{
	if (name != nullptr) {
		std::strncpy(FileName, name, sizeof(FileName));
		FileName[sizeof(FileName) - 1] = 0;
	}
}

#include "audio/audiocontroller.h"
#include "graphics/surface.h"
#include "game/game.h"
#include "runtime/systemtimer.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

bool ScenarioClass::InputWasLockedBeforePause = false; // 0xB054CC
int ScenarioClass::InputUnlockFrame = 0;               // 0xB07784
int ScenarioClass::NewINIFormat = 0;                   // 0xA8ED7C
bool ScenarioClass::WasGameSaved = false;              // 0xABCE08

// gamemd 0x684240 ScenarioClass::LockUserInput() (?)
void ScenarioClass::LockUserInput()
{
	ScrollClass::Instance.CancelBand(); // the Map object 0x87F7E8; 0x6938C0
	if (WWMouseClass::Instance->GetRefCount() == 0) { // slot 10
		WWMouseClass::Instance->HideCursor();          // slot 3
	}
	Instance->UserInputLocked = true; // +0x35A2
	Unsorted::UserInputLocked = true;
	InputManagerClass::Instance->DoSomething(); // 0x54F720 on 0x87F770
	InputUnlockFrame = 0;
}

// gamemd 0x684290 ScenarioClass::UnlockUserInput() (?)
void ScenarioClass::UnlockUserInput()
{
	if (Instance->UserInputLocked) { // +0x35A2 (compared with 1)
		while (WWMouseClass::Instance->GetRefCount() != 0) { // slot 10
			WWMouseClass::Instance->ShowCursor();            // slot 4
		}
	}
	Instance->UserInputLocked = false;
	Unsorted::UserInputLocked = false;
	InputManagerClass::Instance->DoSomething();
	InputUnlockFrame = 0;
}

// gamemd 0x6842F0 ScenarioClass::ToggleDisplayMode(bool) (?)
void ScenarioClass::ToggleDisplayMode(bool game)
{
	RectangleStruct const & window = DSurface::WindowBounds; // 0x886FB0
	GameOptionsClass const & options = GameOptionsClass::Instance;
	if (game) {
		if (window.Width != options.ScreenWidth || window.Height != options.ScreenHeight) { // +0x24, +0x28
			Game::ChangeVideoMode(options.ScreenWidth, options.ScreenHeight); // 0x560BF0, a tail call
		}
		return;
	}
	// Both sides must differ (&&, as in the original).
	if (window.Width != options.ShellWidth && window.Height != options.ShellHeight) { // +0x2C, +0x30
		Game::ChangeVideoMode(options.ShellWidth, options.ShellHeight); // 0x560BF0, a tail call
	}
}

// gamemd 0x684060 ScenarioClass::PauseFor(int) (?)
void ScenarioClass::PauseFor(int seconds)
{
	if (seconds != 0) {
		Instance->PauseTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // +0x620; 0x6C8C40
		// (+0x624, the timer's clock word, takes an uninitialized stack
		// word in the original; left alone here.)
		Instance->PauseTimer.TimeLeft = seconds * 60; // +0x628
		if (Instance->IsGamePaused) { // +0x630
			return;
		}
		Instance->IsGamePaused = true;
	}
	if (Instance->PauseCount == 0) { // +0x62C
		Audio::Pause(); // 0x406F00
		int const mode = SessionClass::Instance.GameMode; // 0xA8B238: 0 campaign, 5 skirmish
		if ((mode == 0 || mode == 5) && Instance->ElapsedTimer.StartTime != -1) { // +0x614
			// The elapsed timer stops: the ticks since its start join
			// the ones gathered.
			int const now = static_cast<int>(SystemTimer::GetTime());
			int const started = Instance->ElapsedTimer.StartTime;
			Instance->ElapsedTimer.StartTime = -1;
			Instance->ElapsedTimer.TimeLeft += now - started; // +0x61C
		}
		InputWasLockedBeforePause = Instance->UserInputLocked;
		if (!InputWasLockedBeforePause) {
			// LockUserInput (0x684240), inlined.
			ScrollClass::Instance.CancelBand();
			if (WWMouseClass::Instance->GetRefCount() == 0) {
				WWMouseClass::Instance->HideCursor();
			}
			Instance->UserInputLocked = true;
			Unsorted::UserInputLocked = true;
			InputManagerClass::Instance->DoSomething();
			InputUnlockFrame = 0;
		}
	}
	++Instance->PauseCount;
}

// gamemd 0x684180 ScenarioClass::EndPause() (?)
void ScenarioClass::EndPause()
{
	if (Instance->PauseCount == 0) { // +0x62C
		return;
	}
	--Instance->PauseCount;
	if (Instance->PauseCount != 0) {
		return;
	}
	if (!InputWasLockedBeforePause) {
		// UnlockUserInput (0x684290), inlined.
		if (Instance->UserInputLocked) {
			while (WWMouseClass::Instance->GetRefCount() != 0) {
				WWMouseClass::Instance->ShowCursor();
			}
		}
		Instance->UserInputLocked = false;
		Unsorted::UserInputLocked = false;
		InputManagerClass::Instance->DoSomething();
		InputUnlockFrame = 0;
	}
	if (Instance->ElapsedTimer.StartTime == -1) { // +0x614
		Instance->ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	}
	Audio::Resume(); // 0x406F40
}

#include "audio/volumestruct.h"
#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "movie/movie.h"
#include "ui/tooltipmanager.h"

int ScenarioClass::VolumeBeforePause = 0x4000; // 0x83D834

// gamemd 0x683EB0 ScenarioClass::PauseGame()
void ScenarioClass::PauseGame()
{
	Audio::Pause(); // 0x406F00
	if (AudioLevelsTag * const levels = SessionClass::PausedLevels) { // 0x87E758, unchecked in the original
		VolumeBeforePause = static_cast<int>(levels->Volume.GetTarget()); // +0x00; 0x4072B0
		levels->Volume.Set(0x4000);                                       // 0x407150
	}
	int const mode = SessionClass::Instance.GameMode; // 0xA8B238: 0 campaign, 5 skirmish
	if ((mode == 0 || mode == 5) && Instance->ElapsedTimer.StartTime != -1) { // +0x614
		// The elapsed timer stops: the ticks since its start join the
		// ones gathered.
		int const now = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int const started = Instance->ElapsedTimer.StartTime;
		Instance->ElapsedTimer.StartTime = -1;
		Instance->ElapsedTimer.TimeLeft += now - started; // +0x61C
	}
	Game::PauseInGameMovie(1); // 0x5BF500
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(false); // 0x7241A0
	}
	ScrollClass::Instance.CancelBand();            // the Map object 0x87F7E8; 0x6938C0
	DisplayClass::Instance.UpdateCursor(0, false); // 0x5BDC80
	WWMouseClass::Instance->HideCursor();          // slot 3 on 0x887640
	MapClass::Instance.RedrawSidebar(2);           // 0x4F42F0
	MapClass::Instance.Render();                   // 0x4F4480
	WWMouseClass::Instance->ShowCursor();          // slot 4, a tail jump
}

// gamemd 0x683FB0 ScenarioClass::ResumeGame()
void ScenarioClass::ResumeGame()
{
	DisplayClass::Instance.RestoreCursor(); // 0x5BDAA0 on the map object
	// Quirk: started again in any game mode.
	if (Instance->ElapsedTimer.StartTime == -1) { // +0x614
		Instance->ElapsedTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	}
	if (ToolTipManager::GameInstance != nullptr) { // 0x887368
		ToolTipManager::GameInstance->SetState(GameOptionsClass::Instance.Tooltips); // 0xA8EB80 (+0x20); 0x7241A0
	}
	if (AudioLevelsTag * const levels = SessionClass::PausedLevels) { // 0x87E758, unchecked in the original
		levels->Volume.Set(VolumeBeforePause); // 0x407150
	}
	VolumeBeforePause = 0x4000;
	Game::PauseInGameMovie(0); // 0x5BF500
	Audio::Resume();           // 0x406F40, a tail jump
}
