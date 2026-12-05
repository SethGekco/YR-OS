#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class MSAnim;
class Surface;

// The rectangle comparison the vectors of rectangles inline
// (VectorClass<TRect<int>>::operator== 0x5ACCC0 and the two FindItemIndex
// slots 0x5ACE50 and 0x5ACFC0): equal when all four fields are. YRpp has
// it as TRect's operator==. MERGE: it belongs with RectangleStruct
// (core/basicstructures.h, not this range's); declared here for the
// engine's vector of dirty rectangles until that header has it.
inline bool operator==(RectangleStruct const & left, RectangleStruct const & right)
{
	return left.X == right.X && left.Y == right.Y && left.Width == right.Width && left.Height == right.Height;
}
inline bool operator!=(RectangleStruct const & left, RectangleStruct const & right)
{
	return !(left == right);
}

// A sound the shell's engine keeps (RTTI none; 0xC bytes, no vtable).
// Only its name is set: the other two fields stay zero in everything
// converted. YRpp has no such class; the field names are chosen by
// behavior.
class MSSfx
{
public:
	// The fields zeroed; with a sound device (Audio::HasDevice) the name
	// is a copy of `name` (_strdup). The second argument is not read.
	MSSfx(char const * name, void const * unused);

	// Frees the copied name.
	~MSSfx();

	char * Name = nullptr;      // +0x00  malloc'ed (_strdup), null without a sound device
	int unknown_4 = 0;          // +0x04
	bool unknown_8 = false;     // +0x08
};

// The main menu's ("main shell") animation engine (RTTI MSEngine; vtable
// 0x7EEBD4, 3 slots; 0x48 bytes). YRpp has none of it, so the names are
// chosen by behavior. It owns the animations (shell/msanim.h) it plays and
// draws them on DSurface::Hidden, keeping up to 20 dirty rectangles that
// it then copies to the screen (DSurface::Primary) once a frame. The map
// selection screen (MapSelect, vtable 0x7EDB4C) and the World Domination
// Tour's (vtable 0x7F72B4) derive from it.
class MSEngine
{
public:
	// No dirty rectangles, room for 20 (DirtyRects.SetCapacity(0x14)
	// through its vtable), and the two lists emptied (Clear through their
	// vtables), each with a growth of 10.
	MSEngine();

	// Each sound freed (0x5D5850 and operator delete), the list emptied;
	// each animation deleted (its slot 0), the list emptied; the dirty
	// rectangles' storage freed.
	virtual ~MSEngine();

	// Slot 1 (+0x04): called by Update with its surface once everything
	// has been redrawn from the background. Nothing here (a shared stub,
	// `ret 4`, also MapSelect's and WorldDominationTour::Selection's entry).
	virtual void AfterRedraw(Surface * surface);

	// Slot 2 (+0x08): the derived screen's own work, once a frame at the
	// start of Run (MapSelect's 0x5AE4C0 reads the keyboard there).
	// Nothing here (a one-byte `ret`, also WorldDominationTour::Selection's).
	virtual void Process();

	// Appends `anim` (growing the list by its increment when full and its
	// storage is its own), answering its index (FindItemIndex through the
	// vtable: the first equal entry). -1 for null or when the list may not
	// grow.
	int Add(MSAnim * anim);

	// `anim` is inserted right after `old` (at the front when `old` is not
	// in the list or null; the list grows as Add's), then `old`, when it
	// is in the list, is taken out and deleted (slot 0). Quirk kept: when
	// the list may not grow `anim` is not added (nor deleted) while `old`
	// still goes.
	void Replace(MSAnim * anim, MSAnim * old);

	// When `anim` is in the list: taken out (the later ones moved down)
	// and deleted (slot 0). Nothing for null or an animation not there.
	void Remove(MSAnim * anim);

	// Runs frames (Run(1)) until `anim` is done (its slot 7) or no longer
	// in the list. With `timeout` 0 the state is looked at once and no
	// frame is run. Quirk kept: the timer the original sets from `timeout`
	// (SystemTimer, started now) is never read, so any other value waits
	// for as long as it takes.
	void Wait_For(MSAnim * anim, int timeout);

	// RedrawPending set, then Update(DSurface::Hidden): everything is drawn
	// again from the background.
	void Redraw_All();

	// With RedrawPending (cleared): `surface` filled with 0 (slot 6), the
	// background (DSurface::Alternate) copied on it centred (slot 2: the
	// rectangle of Alternate's size, centred on `surface`, from Alternate),
	// every animation drawn whole (its slot 5 with no clip), the dirty
	// rectangles replaced by the whole of `surface`, and AfterRedraw
	// (slot 1). Then each animation's step (its slot 4): one that has
	// finished is deleted and taken out of the list. The rectangle each
	// step reports is added (AddDirtyRect). Quirks kept: after a removal
	// the next animation moves into the index just done and waits for the
	// next frame; the rectangle is one local, so a step that writes
	// nothing (the base's) adds the one before it (the centred background
	// after a full redraw; zero, which adds nothing, before any).
	void Update(Surface * surface);

	// An empty rectangle (width or height not positive) is ignored. One
	// that overlaps or touches a kept rectangle replaces it with their
	// union (the kept one taken out and the union added again, the same
	// way); otherwise it is appended while there is room (Capacity, 20);
	// when there is none the kept rectangle whose union with it has the
	// smallest area (compared unsigned; the first one on a tie) becomes
	// that union.
	void AddDirtyRect(RectangleStruct const * rect);

	// When there are dirty rectangles: each copied from `surface` to the
	// screen (DSurface::Primary's slot 2) at its place moved by the game
	// window's client corner on the screen (GetClientRect and
	// ClientToScreen of Game::hWnd), with the mouse cursor drawn on
	// `surface` meanwhile (WWMouseClass::Instance's slot 15 before, slot 16
	// after, each when there is a mouse); then none are left.
	void BlitDirty(Surface * surface);

	// `frames` frames, each: Game::CallBack, Process (slot 2), Wait_Blit,
	// Update and BlitDirty on DSurface::Hidden, Message_Pump; while the
	// window has no focus (DSurface::IsFocused) the frame's clock stops
	// and the animations are paused (Pause_While_Unfocused); Sleep(0);
	// repeated until the frame's one tick (SystemTimer, 16 ms) has passed.
	// Quirk kept: `frames` counts down to 0 from any value, so 0 (or less)
	// runs until the count wraps around.
	void Run(int frames);

	// Without the focus: every animation paused (slot 2), Sleep(500) and
	// Message_Pump until the focus is back, then every animation resumed
	// (slot 3). Nothing with the focus. (The debug prints in between are
	// compiled out.)
	void Pause_While_Unfocused();

	// Both arguments set: a new MSSfx (null when there was no memory)
	// appended to the sounds as Add appends; true when it was. Quirk kept:
	// a sound the list has no room for is not freed.
	bool Add_Sfx(char const * name, void const * unused);

	// (?) One rectangle `rect` of `surface` copied to the screen
	// (0x5D2350; a thiscall of two words that does not read its object,
	// static here; no caller): nothing for an empty rectangle; else as
	// BlitDirty does for each dirty one: the client area's corner on the
	// screen, the mouse's slots 15 and 16 around the copy (CopyFromPart,
	// slot 2, onto DSurface::Primary at the rectangle moved by the
	// corner). Named by behavior.
	static void Blit_Rect(Surface * surface, RectangleStruct const * rect);

	// (?) The sound named `name` played (0x5D2350's neighbour 0x5D2650; no
	// caller): with a name and a sound device (Audio::HasDevice), the
	// first sound whose Name matches without case (_stricmp) gets `volume`
	// times the sound volume cut toward zero (_ftol) through 0x5D5860, an
	// empty function (`ret 4`): nothing is played. Named by behavior.
	void Play_Sfx(char const * name, int volume);

	// Every animation's slot 8 with `unused`.
	void DrawToBackground_All(int unused);

	// (?) Set to redraw everything from the background on the next Update
	// (Redraw_All sets it; Update clears it). Named by behavior.
	static bool RedrawPending; // 0x8A00A0

	int DirtyCount = 0;                      // +0x04
	VectorClass<RectangleStruct> DirtyRects; // +0x08  vtable 0x7ED970 (VectorClass<TRect<int>>); Items +0x0C, Capacity +0x10
	DynamicVectorClass<MSAnim *> Anims;      // +0x18  vtable 0x7EEC04; Items +0x1C, Count +0x28
	DynamicVectorClass<MSSfx *> Sfx;         // +0x30  vtable 0x7EEBE4; Items +0x34, Count +0x40
};
