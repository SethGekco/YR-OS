#include "shell/msengine.h"

#include "audio/audiocontroller.h"
#include "convert/palettefade.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/sleep.h"
#include "platform/stricmp.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/systemtimer.h"
#include "shell/msanim.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdlib>
#include <cstring>
#include <new>

// The shell's animation engine and its sounds. See shell/msengine.h.
// Wave 17b, middle range.

bool MSEngine::RedrawPending = false; // 0x8A00A0 (zero-initialized data)

// gamemd 0x5D5820 MSSfx::MSSfx(char const *, void const *)
MSSfx::MSSfx(char const * name, void const *)
{
	if (Audio::HasDevice()) { // 0x407000
		if constexpr (Fixes::Enabled) {
			// FIX MSSfxNullName: the executable's _strdup faults on a null
			// name (its only caller, MSEngine::Add_Sfx, passes none); this
			// leaves null as null.
			Name = name != nullptr ? strdup(name) : nullptr; // 0x7D5408 _strdup
		} else {
			Name = strdup(name); // 0x7D5408 _strdup
		}
	}
}

// gamemd 0x5D5850 MSSfx::~MSSfx()
MSSfx::~MSSfx()
{
	if (Name != nullptr) {
		std::free(Name); // 0x7C93E8
	}
}

// gamemd 0x5D1AA0 MSEngine::MSEngine()
MSEngine::MSEngine()
{
	// The members' constructors in line: no storage, IsInitialized set,
	// the lists' growth 10 (+0x2C, +0x44).
	DirtyRects.SetCapacity(0x14, nullptr); // slot 2 of 0x7ED970
	Anims.Clear();                         // slot 3
	Sfx.Clear();                           // slot 3
}

// gamemd 0x5D1B30 MSEngine::~MSEngine()
// gamemd 0x5D2700 MSEngine::~MSEngine() (deleting)
MSEngine::~MSEngine()
{
	for (int i = 0; i < Sfx.Count; ++i) { // +0x40
		MSSfx * const sfx = Sfx.Items[i];  // +0x34
		if (sfx != nullptr) {
			delete sfx; // 0x5D5850, then operator delete 0x7C8B3D
		}
	}
	Sfx.Clear(); // slot 3
	for (int i = 0; i < Anims.Count; ++i) { // +0x28
		MSAnim * const anim = Anims.Items[i]; // +0x1C
		if (anim != nullptr) {
			delete anim; // slot 0 with 1
		}
	}
	Anims.Clear();      // slot 3
	DirtyRects.Clear(); // slot 3
	// The three members' destructors follow in line (vtables 0x7EEC44,
	// 0x7EEC24, 0x7ED970: the storage, none left, and the flags).
}

// gamemd 0x5AE590 MSEngine::AfterRedraw(Surface *) (?)
void MSEngine::AfterRedraw(Surface *)
{
}

// gamemd 0x5D26F0 MSEngine::Process() (?)
void MSEngine::Process()
{
}

// gamemd 0x5D1C20 MSEngine::Add(MSAnim *)
int MSEngine::Add(MSAnim * anim)
{
	if (anim == nullptr) {
		return -1;
	}
	// AddItem in line: a full list grows (slot 2) only when its storage is
	// its own or it has none, and by a positive increment.
	if (!Anims.AddItem(anim)) {
		return -1;
	}
	return Anims.FindItemIndex(anim); // slot 4
}

// gamemd 0x5D1C90 MSEngine::Replace(MSAnim *, MSAnim *)
void MSEngine::Replace(MSAnim * anim, MSAnim * old)
{
	int const index = Anims.FindItemIndex(old); // slot 4; -1 when not there
	bool room = Anims.Count < Anims.Capacity;   // +0x28, +0x20
	if (!room && (Anims.IsAllocated || Anims.Capacity == 0) && Anims.CapacityIncrement > 0) { // +0x25, +0x2C
		room = Anims.SetCapacity(Anims.Capacity + Anims.CapacityIncrement, nullptr); // slot 2
	}
	if (room) {
		if (index < Anims.Count - 1) {
			// The ones after `old` move up one (memcpy 0x7CA090, which
			// handles the overlap: memmove).
			std::memmove(&Anims.Items[index + 2], &Anims.Items[index + 1],
				static_cast<std::size_t>(Anims.Count - (index + 1)) * sizeof(MSAnim *));
		}
		Anims.Items[index + 1] = anim;
		++Anims.Count;
	}
	// Remove's body in line.
	if (old != nullptr && Anims.FindItemIndex(old) != -1) {
		int const at = Anims.FindItemIndex(old); // asked again
		if (at != -1) {
			Anims.RemoveItem(at); // in line: the later ones move down
		}
		delete old; // slot 0 with 1
	}
}

// gamemd 0x5D1D80 MSEngine::Remove(MSAnim *)
void MSEngine::Remove(MSAnim * anim)
{
	if (anim == nullptr || Anims.FindItemIndex(anim) == -1) { // slot 4
		return;
	}
	int const at = Anims.FindItemIndex(anim); // asked again
	if (at != -1) {
		Anims.RemoveItem(at); // in line: the later ones move down
	}
	delete anim; // slot 0 with 1
}

// gamemd 0x5D1DF0 MSEngine::Wait_For(MSAnim *, int)
void MSEngine::Wait_For(MSAnim * anim, int timeout)
{
	// The start of a timer of `timeout` ticks that nothing reads.
	(void)SystemTimer::GetTime(); // 0x6C8C40
	for (;;) {
		int const at = Anims.FindItemIndex(anim); // slot 4
		if (at == -1) {
			return;
		}
		if (Anims.Items[at]->IsDone()) { // slot 7
			return;
		}
		if (timeout == 0) {
			return;
		}
		Run(1);
	}
}

// gamemd 0x5D1E50 MSEngine::Redraw_All()
void MSEngine::Redraw_All()
{
	RedrawPending = true; // 0x8A00A0
	Update(DSurface::Hidden); // 0x88730C
}

// gamemd 0x5D1E70 MSEngine::Update(Surface *)
void MSEngine::Update(Surface * surface)
{
	// One local for the background's place and every step's rectangle.
	// The original leaves it unset until one of them writes it; zero here
	// (an empty rectangle, which AddDirtyRect ignores).
	RectangleStruct rect{0, 0, 0, 0};
	if (RedrawPending) { // 0x8A00A0
		RedrawPending = false;
		surface->Fill(0); // slot 6
		Surface * const background = DSurface::Alternate; // 0x887310
		RectangleStruct whole;
		rect = *background->GetRect(&whole); // slot 30
		// Centred; the halves round toward zero.
		rect.X = (surface->GetWidth() - rect.Width) / 2;   // slot 31
		rect.Y = (surface->GetHeight() - rect.Height) / 2; // slot 32
		surface->CopyFromPart(background->GetRect(&whole), background, &rect, false, true); // slots 30, 2
		for (int i = 0; i < Anims.Count; ++i) {
			Anims.Items[i]->Draw(surface, nullptr); // slot 5
		}
		DirtyCount = 0; // +0x04
		AddDirtyRect(surface->GetRect(&whole)); // slot 30
		AfterRedraw(surface); // slot 1
	}
	for (int i = 0; i < Anims.Count; ++i) {
		if (Anims.Items[i]->Update(surface, &rect)) { // slot 4: finished
			MSAnim * const done = Anims.Items[i];
			if (done != nullptr) {
				delete done; // slot 0 with 1
			}
			// In line: taken out when the index is still in the list. The
			// next one moves into index i, which the loop then leaves.
			Anims.RemoveItem(i);
		}
		AddDirtyRect(&rect);
	}
}

// gamemd 0x5D1FD0 MSEngine::AddDirtyRect(RectangleStruct const *)
void MSEngine::AddDirtyRect(RectangleStruct const * rect)
{
	int const width = rect->Width;
	int const height = rect->Height;
	if (width <= 0 || height <= 0) {
		return;
	}
	int const count = DirtyCount; // +0x04
	int const x = rect->X;
	int const y = rect->Y;
	for (int i = 0; i < count; ++i) {
		RectangleStruct const & kept = DirtyRects.Items[i]; // +0x0C
		// Overlapping or touching on each axis.
		bool const acrossX = x < kept.X ? kept.X <= x + width : x <= kept.X + kept.Width;
		bool const acrossY = y < kept.Y ? kept.Y <= y + height : y <= kept.Y + kept.Height;
		if (acrossX && acrossY) {
			RectangleStruct merged;
			merged.X = x < kept.X ? x : kept.X;
			merged.Y = y < kept.Y ? y : kept.Y;
			merged.Width = (kept.X + kept.Width < x + width ? x + width : kept.X + kept.Width) - merged.X;
			merged.Height = (kept.Y + kept.Height < y + height ? y + height : kept.Y + kept.Height) - merged.Y;
			DirtyCount = count - 1;
			for (int j = i; j < DirtyCount; ++j) {
				DirtyRects.Items[j] = DirtyRects.Items[j + 1];
			}
			AddDirtyRect(&merged);
			return;
		}
	}
	if (count < DirtyRects.Capacity) { // +0x10
		DirtyRects.Items[count] = *rect;
		++DirtyCount;
		return;
	}
	// Full: the kept rectangle whose union with this one is the smallest
	// becomes that union.
	int best = 0;
	unsigned bestArea = 0xFFFFFFFFu;
	RectangleStruct merged{0, 0, 0, 0};
	for (int i = 0; i < count; ++i) {
		RectangleStruct const & kept = DirtyRects.Items[i];
		int const left = kept.X <= x ? kept.X : x;
		int const top = y < kept.Y ? y : kept.Y;
		int const right = kept.X + kept.Width < x + width ? x + width : kept.X + kept.Width;
		int const bottom = kept.Y + kept.Height < y + height ? y + height : kept.Y + kept.Height;
		unsigned const area = static_cast<unsigned>(bottom - top) * static_cast<unsigned>(right - left);
		if (area < bestArea) {
			best = i;
			bestArea = area;
			merged = RectangleStruct{left, top, right - left, bottom - top};
		}
	}
	// With no storage at all (no rectangle kept and no capacity) the
	// executable writes the zero rectangle through a null pointer.
	bool stored = true;
	if constexpr (Fixes::Enabled) {
		// FIX MSEngineDirtyNoStorage: the executable writes through the null
		// vector of an engine with no storage; this writes nothing then.
		stored = DirtyRects.Items != nullptr;
	}
	if (stored) {
		DirtyRects.Items[best] = merged;
	}
}

// gamemd 0x5D2260 MSEngine::BlitDirty(Surface *)
void MSEngine::BlitDirty(Surface * surface)
{
	if (DirtyCount <= 0) { // +0x04
		return;
	}
	// The client area's corner on the screen (GetClientRect's left and
	// top moved by ClientToScreen). Without a handler the platform shim
	// writes nothing; the corner is then (0, 0) here.
	LTRBStruct client{0, 0, 0, 0};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	Point2D corner{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->func_3C(surface, false); // slot 15
	}
	for (int i = 0; i < DirtyCount; ++i) {
		RectangleStruct const & dirty = DirtyRects.Items[i];
		RectangleStruct const to{dirty.X + corner.X, dirty.Y + corner.Y, dirty.Width, dirty.Height};
		DSurface::Primary->CopyFromPart(&to, surface, &dirty, false, true); // 0x887308; slot 2
	}
	DirtyCount = 0;
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->func_40(surface, false); // slot 16
	}
}

// gamemd 0x5D2350 MSEngine::Blit_Rect(Surface *, RectangleStruct const *) (?)
void MSEngine::Blit_Rect(Surface * surface, RectangleStruct const * rect)
{
	if (rect->Width <= 0 || rect->Height <= 0) {
		return;
	}
	// As BlitDirty: without a handler the corner is (0, 0) here.
	LTRBStruct client{0, 0, 0, 0};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4; 0xB73550
	Point2D corner{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
	if (WWMouseClass::Instance != nullptr) { // 0x887640
		WWMouseClass::Instance->func_3C(surface, false); // slot 15
	}
	RectangleStruct const to{rect->X + corner.X, rect->Y + corner.Y, rect->Width, rect->Height};
	DSurface::Primary->CopyFromPart(&to, surface, rect, false, true); // 0x887308; slot 2
	if (WWMouseClass::Instance != nullptr) {
		WWMouseClass::Instance->func_40(surface, false); // slot 16
	}
}

// gamemd 0x5D2410 MSEngine::Run(int)
void MSEngine::Run(int frames)
{
	// The frame's clock, a timer on SystemTimer in line: StartTime -1 is
	// stopped.
	int start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	int left = 1;
	// Counted down and compared with 0 after each frame: 0 or less runs
	// until the count wraps around (unsigned here for the wrap).
	unsigned count = static_cast<unsigned>(frames);
	for (;;) {
		int remaining = 0;
		do {
			Game::CallBack(); // 0x48D080
			Process();        // slot 2
			Wait_Blit();      // 0x4A4830
			Update(DSurface::Hidden);    // 0x88730C
			BlitDirty(DSurface::Hidden);
			Message_Pump(); // 0x5D4D50
			if (!DSurface::IsFocused) { // 0xA8ED80
				if (start != -1) { // stopped, keeping what is left
					int const passed = static_cast<int>(SystemTimer::GetTime()) - start;
					left = passed < left ? left - passed : 0;
					start = -1;
				}
				Pause_While_Unfocused();
				if (start == -1) { // started again
					start = static_cast<int>(SystemTimer::GetTime());
				}
			}
			Platform::Sleep_For(0); // 0x7E11F0
			remaining = left;
			if (start != -1) {
				int const passed = static_cast<int>(SystemTimer::GetTime()) - start;
				remaining = passed < left ? left - passed : 0;
			}
		} while (remaining > 0);
		start = static_cast<int>(SystemTimer::GetTime());
		left = 1;
		if (--count == 0) {
			return;
		}
	}
}

// gamemd 0x5D2530 MSEngine::Pause_While_Unfocused()
void MSEngine::Pause_While_Unfocused()
{
	if (DSurface::IsFocused) { // 0xA8ED80
		return;
	}
	// 0x4068E0 "MSEngine::  Pausing animations": the compiled-out debug
	// print, dropped (as the two below).
	for (int i = 0; i < Anims.Count; ++i) {
		Anims.Items[i]->Pause(); // slot 2
	}
	while (!DSurface::IsFocused) {
		Platform::Sleep_For(500); // 0x7E11F0
		Message_Pump(); // 0x5D4D50
	}
	for (int i = 0; i < Anims.Count; ++i) {
		Anims.Items[i]->Resume(); // slot 3
	}
}

// gamemd 0x5D25D0 MSEngine::Add_Sfx(char const *, void const *)
bool MSEngine::Add_Sfx(char const * name, void const * unused)
{
	if (name == nullptr || unused == nullptr) {
		return false;
	}
	MSSfx * const sfx = new (std::nothrow) MSSfx(name, unused); // 0x7C8E17
	return Sfx.AddItem(sfx); // in line, as Add's
}

// gamemd 0x5D2650 MSEngine::Play_Sfx(char const *, int) (?)
void MSEngine::Play_Sfx(char const * name, int volume)
{
	if (name == nullptr || !Audio::HasDevice()) { // 0x407000
		return;
	}
	for (int i = 0; i < Sfx.Count; ++i) { // +0x40
		if (Platform_Stricmp(name, Sfx.Items[i]->Name) == 0) { // 0x7C8D20; +0x34
			// fild volume; fmul the sound volume (0xA8EB98); _ftol
			// (0x7C5F00): the answer goes to 0x5D5860, a lone `ret 4`
			// (ledger/library.tsv), with the sound as its object.
			static_cast<void>(FPU::Ftol(static_cast<double>(volume) * GameOptionsClass::Instance.SoundVolume));
			return;
		}
	}
}

// gamemd 0x5D26C0 MSEngine::DrawToBackground_All(int)
void MSEngine::DrawToBackground_All(int unused)
{
	for (int i = 0; i < Anims.Count; ++i) {
		Anims.Items[i]->DrawToBackground(unused); // slot 8
	}
}
