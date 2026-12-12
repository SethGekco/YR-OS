#include "map/mapclass.h"

#include "display/displayclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/abuffer.h"
#include "graphics/zbuffer.h"
#include "platform/com.h"
#include "runtime/fixes.h"
#include "sidebar/sidebarclass.h"

// The GScreenClass part of the map object (vtable 0x7EA6FC) and MapClass's
// Init_Clear. See map/mapclass.h.

// gamemd 0x4F4240 GScreenClass::QueryInterface(REFIID, void **)
long OPENYR_SYSTEM_CALL GScreenClass::QueryInterface(ClassID const & interfaceId, void ** out)
{
	// The ids at 0x7F7C90 and 0x7EA6E8.
	static ClassID const IUnknownId{0x00000000u, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
	static ClassID const IGameMapId{0x96F02EC7u, 0x6FE8, 0x11D1, {0xB6, 0xFD, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

	if (out == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// `*out` is not cleared first (unlike HouseClass's).
	if (!Platform_SameId(interfaceId, IUnknownId) && !Platform_SameId(interfaceId, IGameMapId)) {
		return static_cast<long>(0x80004002u); // E_NOINTERFACE
	}
	*out = static_cast<IGameMap *>(this);
	AddRef(); // slot 1, through the vtable
	return 0; // S_OK
}

// gamemd 0x40D230 GScreenClass::AddRef()
unsigned long OPENYR_SYSTEM_CALL GScreenClass::AddRef()
{
	return 1;
}

// gamemd 0x40D240 GScreenClass::Release()
unsigned long OPENYR_SYSTEM_CALL GScreenClass::Release()
{
	return 1;
}

// gamemd 0x4F42A0 GScreenClass::One_Time()
void MapClass::GScreenOneTime()
{
	DisplayClass::Buttons = nullptr; // 0xA8EF54
}

// gamemd 0x4F42B0 GScreenClass::Init(int)
void MapClass::GScreenInit(int theater)
{
	(void)theater; // not read
	// Slots 7 and 8 on `this`, the one map object: MouseClass's
	// Init_Clear (0x5BDF50) and ScrollClass's Init_IO (0x40D270).
	MouseInitClear();
	ScrollClass::Instance.Init_IO();
}

// gamemd 0x4F42D0 GScreenClass::Init_Clear()
void MapClass::GScreenInitClear()
{
	RedrawBitfield = 2; // +0x0C
}

// gamemd 0x4F42E0 GScreenClass::Init_IO()
void MapClass::GScreenInitIO()
{
	DisplayClass::Buttons = nullptr; // 0xA8EF54
}

namespace {

// One shake offset a step back: past zero and one smaller.
int Settle(int offset)
{
	if (offset < 0) {
		return -1 - offset;
	}
	if (offset > 0) {
		return 1 - offset;
	}
	return offset;
}

} // namespace

// gamemd 0x4F4BB0 GScreenClass::Update(int const &, Point2D const &)
void MapClass::GScreenUpdate(int const & key, Point2D const & mouse)
{
	(void)key;
	(void)mouse;
	if ((Unsorted::CurrentFrame & 1) != 0) { // 0xA8ED84, its low byte tested
		return;
	}
	ScreenShakeX = Settle(ScreenShakeX); // +0x04
	ScreenShakeY = Settle(ScreenShakeY); // +0x08
}

// gamemd 0x5659F0 MapClass::Init_Clear()
void MapClass::Init_Clear()
{
	// The entry and exit debug prints (0x4068E0, "MapClass::Init_Clear
	// entry/done") are compiled out.
	Game::CallBack(); // 0x48D080
	// Both buffers are filled unchecked (the game makes both before any
	// map is cleared).
	bool fillZ = true;
	bool fillA = true;
	if constexpr (Fixes::Enabled) {
		// FIX MapClearNoBuffers: the executable fills the depth and alpha
		// buffers through ZBuffer::Instance and ABuffer::Instance unchecked
		// (a fault without one); this leaves a missing buffer alone.
		fillZ = ZBuffer::Instance != nullptr;
		fillA = ABuffer::Instance != nullptr;
	}
	if (fillZ) {
		ZBuffer::Instance->Fill(0xFFFF); // 0x887644; 0x7BCF50
	}
	if (fillA) {
		ABuffer::Instance->Fill(0x7F); // 0x87E8A4; 0x4112D0, its answer unused
	}
	Game::CallBack();
	GScreenInitClear(); // 0x4F42D0
	Game::CallBack();
	for (Crate & crate : Crates) { // +0x158, 0x100 of 0x10 bytes
		// Every crate is put nowhere, also one already stopped.
		crate.Location = CellStruct{InitialValues::g_abd480, InitialValues::g_abd482}; // +0x0C; 0xABD480
		// CDTimerClass's stop, inlined: a running timer keeps what was left.
		if (crate.CrateTimer.StartTime != -1) {
			int const elapsed = Unsorted::CurrentFrame - crate.CrateTimer.StartTime; // 0xA8ED84
			crate.CrateTimer.TimeLeft = elapsed < crate.CrateTimer.TimeLeft ? crate.CrateTimer.TimeLeft - elapsed : 0;
			crate.CrateTimer.StartTime = -1;
		}
	}
	LowestLevel = 13; // +0x148
	Redraws = 0;      // +0x1158
}
