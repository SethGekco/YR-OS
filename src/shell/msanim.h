#pragma once

#include "core/basicstructures.h"
#include "runtime/timer.h"
#include "runtime/vectorclass.h"
#include "runtime/wstring.h"

class ConvertClass;
class Surface;
struct SHPStruct;

// The main menu's ("main shell") animations (RTTI MSAnim, MSShapeAnim,
// MSFadeAnim, MSOverlayAnim; YRpp has none of them, so the field and slot
// names are chosen by behavior). Each is an object with a nine-slot vtable
// that the shell's engine updates on a wall-clock timer (SystemTimer, in
// units of 16 ms) and draws on the screen: what it erases is copied back
// from DSurface::Alternate, the off-screen copy of the menu's background.
//
// The timer is a CDTimerClass at +0x10 counted in SystemTimer::GetTime()
// units instead of frames; the bodies inline its arithmetic.

// The four translucency steps of a fade, in the order a fade-in shows them
// (0x830078): 75 % (0x406), 50 % (0x404), 25 % (0x402) and solid (0x400),
// each with the BlitterFlags bit 0x400 every shell drawing sets. A step of
// 4 or more is solid.
extern unsigned const MSFadeFlags[4]; // 0x830078

// The base, 0x1C bytes (vtable 0x7EE8E8): a position, a shown flag and the
// timer. Its slots 4 to 6 are the executable's shared return-zero stub
// (0x4C9150).
class MSAnim
{
public:
	// The vtable only: the derived constructors set every field
	// themselves (zero here).
	MSAnim();

	// Slot 0 (deleting destructor 0x5CEB60): nothing to release.
	virtual ~MSAnim();

	// Slot 1 (+0x04): shows or hides the animation.
	virtual void SetVisible(bool visible);

	// Slot 2 (+0x08): stops the timer, keeping the time it had left (0
	// when it had run out).
	virtual void Pause();

	// Slot 3 (+0x0C): restarts a stopped timer from now with the time it
	// kept; a running one is left alone.
	virtual void Resume();

	// Slot 4 (+0x10): when the animation is due, the next step is drawn on
	// `surface`; `dirty` gets the screen rectangle that changed. True
	// when the animation has finished. The base answers false and leaves
	// `dirty` alone (the shared stub).
	virtual bool Update(Surface * /*surface*/, RectangleStruct * /*dirty*/) { return false; }

	// Slot 5 (+0x14): draws the current frame on `surface`, or nothing
	// when it does not overlap `clip` (all of it for a null `clip`). The
	// base draws nothing.
	virtual void Draw(Surface * /*surface*/, RectangleStruct const * /*clip*/) {}

	// Slot 6 (+0x18): the screen rectangle the current frame covers into
	// `result`; answers `result`. The base answers null and writes
	// nothing.
	virtual RectangleStruct * GetRect(RectangleStruct * /*result*/) { return nullptr; }

	// Slot 7 (+0x1C): whether the animation is over; the base says no.
	virtual bool IsDone();

	// Slot 8 (+0x20): draws the current frame onto the background
	// (DSurface::Alternate) so it stays when the animation is gone; the
	// argument is not read. The base does nothing.
	virtual void DrawToBackground(int unused);

	int X = 0;            // +0x04
	int Y = 0;            // +0x08
	bool Visible = false; // +0x0C
	CDTimerClass Timer;   // +0x10  StartTime +0x10, Clock +0x14, TimeLeft +0x18; SystemTimer units
};

// A shape file played frame by frame (vtable 0x7EE910, 0x40 bytes): the
// frames FirstFrame to LastFrame of Shape, one every Delay units, drawn
// through Convert with Flags at (X, Y) (centred on it with the
// BlitterFlags bit 0x200).
class MSShapeAnim : public MSAnim
{
public:
	// Plays the shape file `name` (loaded whole: from a mounted archive,
	// or read from disk into a block of its own that the destructor frees)
	// from its first frame to its last, shown, and due at once.
	// The executable reads the frame count of a missing file through a
	// null pointer (FIX MSShapeAnimNoShape: a shape of no frames, LastFrame
	// 0xFFFFFFFF, that the slots draw nothing for).
	MSShapeAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay, bool loop, unsigned flags);

	// Slot 0 (deleting 0x5CEB80, plain 0x5CB750 and 0x5CC2F0): frees the
	// shape when it was read from disk.
	~MSShapeAnim() override;

	// Slot 4: when shown and due, the timer restarts with Delay, the old
	// frame's rectangle is restored from the background (CopyFromPart,
	// slot 2, from DSurface::Alternate) and the frame advances. Past
	// LastFrame a looping animation goes back to FirstFrame; one that
	// does not loop answers true with `dirty` the old rectangle (the
	// frame index stays one past the end). Otherwise the new frame is
	// drawn and `dirty` is the union of the two rectangles, false. Not
	// shown or not due: `dirty` all zero, false.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the current frame when shown.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: the frame's rectangle in the shape, moved to (X, Y) (and back
	// by half the shape's size when centred).
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Shows frame `frame` (cut to the last frame of the shape): when the
	// rectangle changes, the old one is restored on DSurface::Hidden from
	// DSurface::Alternate.
	void SetFrame(int frame);

	// The first frame of the loop, cut to the last frame of the shape.
	void SetFirstFrame(unsigned frame);

	// The last frame of the loop, cut to the last frame of the shape.
	void SetLastFrame(unsigned frame);

	SHPStruct * Shape = nullptr;     // +0x1C
	ConvertClass * Convert = nullptr; // +0x20
	int Delay = 0;                    // +0x24  timer units between frames
	unsigned Frame = 0;               // +0x28
	unsigned FirstFrame = 0;          // +0x2C
	unsigned LastFrame = 0;           // +0x30
	bool Loop = false;                // +0x34
	unsigned Flags = 0;               // +0x38  BlitterFlags
	bool ShapeAllocated = false;      // +0x3C  Shape was read from disk (operator new)

protected:
	// The rectangle GetRect answers, for frame `frame` with `flags` deciding
	// the centring (the bodies inline it each time). The executable reads
	// a missing shape's bounds through null (FIX MSShapeAnimNoShape: all
	// zero).
	RectangleStruct FrameRect(unsigned frame, unsigned flags) const;
};

// A shape that fades in over its first four steps (vtable 0x7EE938, 0x48
// bytes) while the other animations of the menu are redrawn over the place
// it erased.
class MSFadeAnim : public MSShapeAnim
{
public:
	// As MSShapeAnim's, not looping, at step 0; `others` is the menu's list
	// of animations (this one among them).
	MSFadeAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay, unsigned flags,
		DynamicVectorClass<MSAnim *> * others);

	// Slot 0 (deleting 0x5CEBD0): MSShapeAnim's destructor does the work.
	~MSFadeAnim() override;

	// Slot 4: as MSShapeAnim's, the frames drawn with the translucency of
	// the step (MSFadeFlags), the step counted up after each restore; the
	// other animations are redrawn over the restored rectangle. A finished
	// animation that does not loop answers true with `dirty` all zero.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the current frame with the step's translucency. Quirk: drawn
	// whether shown or not.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	unsigned Step = 0;                              // +0x40  fade step, solid from 4
	DynamicVectorClass<MSAnim *> * Others = nullptr; // +0x44
};

// One frame of a shape faded in over four steps and then left on the
// background (vtable 0x7EE960, 0x4C bytes).
class MSOverlayAnim : public MSShapeAnim
{
public:
	// Frame `frame` of the shape file `name`, no flags, not looping; it
	// fades in from step 0 when `fadeIn`, else it starts solid (step 4).
	MSOverlayAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay,
		DynamicVectorClass<MSAnim *> * others, bool keep, int frame, bool fadeIn);

	// Slot 0 (deleting 0x5CEC20): MSShapeAnim's destructor does the work.
	~MSOverlayAnim() override;

	// Slot 4: when shown and due and still fading (step below 4): the
	// rectangle is restored from the background, the frame drawn with the
	// step's translucency, the other animations redrawn over it, the step
	// counted up; at step 4 the solid frame is also drawn onto the
	// background. Answers !Keep then (true: finished). Not shown or not
	// due: `dirty` all zero, false. Quirk: when due with the fade over,
	// false and `dirty` is not written.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the frame with the step's translucency, when shown.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 7: hidden, or the fade is over.
	bool IsDone() override;

	// Slot 8: the frame, with the step's translucency, drawn onto the
	// background when shown.
	void DrawToBackground(int unused) override;

	// Fades in again from step 0.
	void Restart();

	// Fades in frame `frame` from step 0.
	void Restart(int frame);

	unsigned Step = 0;                              // +0x40
	DynamicVectorClass<MSAnim *> * Others = nullptr; // +0x44
	bool Keep = false;                              // +0x48  Update answers false at the end
};

// A PCX picture shown once on the menu and on its background (vtable
// 0x7EEA2C, 0x3C bytes); it has no timer of its own (the base's runs and is
// never read).
class MSPCXAnim : public MSAnim
{
public:
	// The picture of `name` with its extension replaced by ".PCX" (the
	// text up to the first '.' and ".PCX"; nothing for a null name or a
	// file that is not there), centred on the background
	// (DSurface::Alternate, taken here): the offset is half the
	// difference of the sizes, rounded toward zero. Shown, not yet drawn.
	MSPCXAnim(Wstring const & name, DynamicVectorClass<MSAnim *> * others, bool keep);

	// As the other, the picture's corner at `position`; the background's
	// rectangle is asked for and not used.
	MSPCXAnim(Wstring const & name, DynamicVectorClass<MSAnim *> * others, Point2D const & position, bool keep);

	// Slot 0 (deleting 0x5CED70, plain 0x5CE7B0): deletes the picture
	// (its slot 0).
	~MSPCXAnim() override;

	// Slot 4: the first time it runs while shown, the picture is copied
	// onto the background, drawn on `surface` (slot 5), `dirty` set to its
	// rectangle and the other animations redrawn within it; then it counts
	// as shown, with or without a picture (`dirty` not written without
	// one). Answers whether it has been shown and is not kept. `dirty` is
	// not written on the other calls.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the picture on `surface` when there is one, it is shown and
	// has not been shown yet, and its rectangle overlaps `clip` (any for a
	// null `clip`); the whole picture is copied.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: the picture's rectangle.
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Slot 7: whether it has been shown.
	bool IsDone() override;

	// Slot 8: the picture copied onto the background when there is one and
	// it is shown (shown before or not).
	void DrawToBackground(int unused) override;

	Surface * Background = nullptr;                  // +0x1C  DSurface::Alternate when made
	DynamicVectorClass<MSAnim *> * Others = nullptr; // +0x20
	Surface * Image = nullptr;                       // +0x24  owned
	bool Keep = false;                               // +0x28  Update never answers true
	bool Shown = false;                              // +0x29
	RectangleStruct Rect{0, 0, 0, 0};                // +0x2C  where the picture goes

private:
	// The steps the two constructors share (inlined in each): the fields,
	// then the picture read through Read_PCX_File (0x630310) with Rect its
	// size at (0, 0). Whether a picture was read.
	bool Load(Wstring const & name, DynamicVectorClass<MSAnim *> * others, bool keep);
};

// A text printed in the bit font within a box (vtable 0x7EE9D8, 0x34
// bytes); it has no timer of its own (the base's runs and is never read).
class MSBitPrintAnim : public MSAnim
{
public:
	// `text` in the box `box` (X and Y are its corner), centred line by
	// line when `centred`; shown, not kept.
	MSBitPrintAnim(WideWstring const & text, RectangleStruct const & box, bool centred);

	// Slot 0 (deleting 0x5CED10, plain 0x5CD3A0): the text goes.
	~MSBitPrintAnim() override;

	// Keeps the text (Update stops answering true) or lets it go.
	void SetKeep(bool keep);

	// Slot 4: the text printed on `surface` within its box (with the
	// font's bounds set to the box) when the font is loaded; `dirty` is
	// the box either way. Answers !Keep. Quirk: printed whether shown or
	// not, on every call.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the text printed on `surface`, the font's bounds set to
	// `clip` (the box for a null `clip`), when the font is loaded; shown
	// or not.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: the box.
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Slot 7: Keep.
	bool IsDone() override;

	WideWstring Text;                // +0x1C
	RectangleStruct Box{0, 0, 0, 0}; // +0x20
	bool Keep = false;               // +0x30
	bool Centred = false;            // +0x31  BitText::DrawText's flags bit 1
};

class MSFont;

// Text typed out one character an update in the main menu's shape font
// (vtable 0x7EEA00, 0x50 bytes), from (X, Y) within Rect, a line break
// starting the next line one font height down (each line centred in Rect
// when Centred). Its constructor is 0x5CD570 (w26a12; no direct caller);
// the default one leaves the fields to whoever makes one.
class MSPrintAnim : public MSAnim
{
public:
	MSPrintAnim() = default;

	// 0x5CD570 (gamemd; see the .cpp, no direct caller, the only function
	// but the destructor that stores the vtable): `text` at (`x`, `y`) in
	// `font`, shown; Index `index` and the timer started now with `index`
	// as its time left (the clock word an unset stack word, left as it
	// is); Delay `delay`, Cursor `cursor`, Centred `centred`, not kept,
	// LineStart, EndCount and CentreOffset 0. Rect is fitted to `box`
	// (Fit_To_Box); when centred CentreOffset is the first line's (as
	// CentreLine(0) computes it).
	MSPrintAnim(WideWstring const & text, int x, int y, MSFont * font, RectangleStruct const * box,
		int index, int delay, bool cursor, bool centred);

	// (?) Rect fitted to `box` (0x5CD690, a thiscall of one word): Rect is
	// the text's size (MSFont::GetTextRect). For a box that is not empty,
	// X moves by half of what the box is wider than Rect and Y by half of
	// the box height's remainder modulo the font's Height (each rounded
	// toward zero), Rect's corner becomes (X, Y) plus its own, Rect is cut
	// to the box (Drawing::Intersect in line: all zero when they do not
	// overlap), and X moves on by half the font's Width. For an empty box
	// Rect's corner is (X, Y). Named by behavior.
	void Fit_To_Box(RectangleStruct const * box);

	// (?) Keep set to `keep` (0x5CE2E0; written only when it differs). No
	// caller. Named by behavior.
	void SetKeep(bool keep);

	// (?) The width of `text`'s first line (0x5CE330): the widths of its
	// characters (MSFont slot 1) up to a line break or its end. No caller.
	// Named by behavior.
	int Line_Width(WideWstring const & text);

	// Slot 0 (deleting 0x5CED40): the text goes.
	~MSPrintAnim() override;

	// Slot 4: `dirty` is cleared first. When shown and due the timer
	// restarts with Delay; once the text is out (Index past its length)
	// and three more updates have passed (EndCount above 2) the answer is
	// !Keep. Otherwise, with Cursor, Rect is restored from the background
	// (CopyFromPart, slot 2, from DSurface::Alternate); the characters from
	// LineStart to Index are drawn (MSFont slot 4, frame offset 2, or with
	// Cursor the distance to Index when below 2) and advanced over (slot
	// 1); a line break moves down a line, and when the next line would
	// pass Rect's height LineStart moves past the current line instead
	// and the drawing stops; the text's end counts in EndCount and stops
	// it. `dirty` is then Rect, Index moves on, false.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: when `clip` (if any) overlaps Rect, the characters from
	// LineStart up to Index (at most the text's length) at frame offset 2;
	// a line break moves down a line and ends the drawing when the next
	// line would reach the surface's height (slot 32).
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: Rect.
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Slot 7: Keep, once the text is out and three updates have passed.
	bool IsDone() override;

	WideWstring Text;                 // +0x1C
	unsigned LineStart = 0;           // +0x20  the first character drawn
	unsigned Index = 0;               // +0x24  the last character drawn
	unsigned EndCount = 0;            // +0x28  updates since the text ran out
	int Delay = 0;                    // +0x2C  timer units between characters
	bool Cursor = false;              // +0x30  restore Rect, draw the newest characters faded in
	MSFont * Font = nullptr;          // +0x34
	RectangleStruct Rect{0, 0, 0, 0}; // +0x38
	bool Keep = false;                // +0x48
	bool Centred = false;             // +0x49
	int CentreOffset = 0;             // +0x4C  the last line's centring offset

private:
	// (Not a game function.) The centring offset of the line at `start`
	// as both slots compute it inline: a copy of the text without its
	// first `start` characters, the widths of its characters up to a line
	// break or its end (MSFont slot 1), and (Rect.Width less that less
	// the font's Width) / 2; stored in CentreOffset.
	int CentreLine(unsigned start);
};

// (?) A typed text with a three-step cursor, of which only the update is
// left: 0x5CE0C0 has no caller, and no vtable or other word of the
// executable holds its address. It reads an object laid out as an MSAnim
// (X, Visible and the timer) with MSPrintAnim's text, delay, cursor flag,
// font and rectangle, a cursor step at +0x24 (MSPrintAnim's Index), and
// the current line's top and the last cursor rectangle after +0x50, past
// MSPrintAnim's 0x50 bytes. The words +0x00, +0x08, +0x28 and +0x48 are not
// read. Converted as written over its own struct; the field names are by
// behavior.
struct MSTypingAnim
{
	// (?) The update, as 0x5CE0C0 has it (a thiscall of two words, `ret 8`).
	// Due (the timer's time left, on the system clock, 0) and shown
	// (Visible compared with 1), or `dirty` is cleared and the answer is
	// false. The timer restarts with Delay. Once Index has reached the
	// text's length "bleep1" is made (AudioEventTag::CreateNamed, the sound
	// volume times 64 cut toward zero; the event is not kept) and the
	// answer is true, `dirty` not written. Otherwise, with Cursor and a
	// LastRect that is not empty, LastRect is restored from the background
	// (CopyFromPart, slot 2, from DSurface::Alternate); the characters from
	// Index up to a line break or the text's end are drawn (MSFont slot 4,
	// at LineTop, frame offset CursorStep) and advanced over (slot 1), from
	// X (plus CentreOffset when Centred); `dirty` is {Rect.X, LineTop,
	// Rect.Width, the font's Height}. At step 2 LastRect is emptied, Index
	// moves past the character that stopped the line, and a line break
	// makes "bleep1" again and moves LineTop down by the font's Height;
	// at any other step LastRect becomes `dirty` and Index stays. With
	// Cursor the step moves on, from 2 back to 0. False.
	bool Update(Surface * surface, RectangleStruct * dirty);

	// (?) The lines typed so far drawn on `surface` (0x5CE3A0, no caller;
	// a thiscall of two words): nothing when `clip` is given and Rect does
	// not overlap it (Drawing::Intersect). The characters before Index
	// from (X, Y) at frame offset 2 (MSFont slot 4, its last word 1) and
	// advanced over (slot 1); a line break moves back to X and a line down
	// (the font's Height) and ends the drawing once the next line would
	// reach the surface's height (slot 32). Named by behavior.
	void Draw(Surface * surface, RectangleStruct const * clip);

	int unknown_00 = 0;                   // +0x00  not read (MSAnim's vtable word)
	int X = 0;                            // +0x04
	int Y = 0;                            // +0x08  read by Draw only
	bool Visible = false;                 // +0x0C
	CDTimerClass Timer;                   // +0x10  SystemTimer units
	WideWstring Text;                     // +0x1C
	unsigned Index = 0;                   // +0x20  the first character of the line typed
	unsigned CursorStep = 0;              // +0x24  0 to 2; the frame offset drawn with
	int unknown_28 = 0;                   // +0x28  not read
	int Delay = 0;                        // +0x2C  timer units between updates
	bool Cursor = false;                  // +0x30
	MSFont * Font = nullptr;              // +0x34
	RectangleStruct Rect{0, 0, 0, 0};     // +0x38
	bool unknown_48 = false;              // +0x48  not read
	bool Centred = false;                 // +0x49
	int CentreOffset = 0;                 // +0x4C  added to X when Centred (not computed here)
	int LineTop = 0;                      // +0x50
	RectangleStruct LastRect{0, 0, 0, 0}; // +0x54
};

class BinkPlayer;

// (?) A Bink movie played within a rectangle of the main menu (vtable
// 0x7EE988, 0x3C bytes; the RTTI name MSBinkAnim). The movie draws itself
// onto `Target` (BinkPlayer's own drawing); Draw copies the rectangle
// back from the background copy. Field names by behavior.
class MSBinkAnim : public MSAnim
{
public:
	// gamemd 0x5CC760 (see the .cpp): the movie `name` (none for an empty
	// name) opened onto `target` at the rectangle's corner; shown, the
	// timer started now with no time.
	MSBinkAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others,
		RectangleStruct const & rect, bool keep);

	// Slot 0 (deleting 0x5CEC70, plain 0x5CC820): the movie closed and
	// deleted.
	~MSBinkAnim() override;

	// Slot 4: with a movie still running whose next frame was drawn
	// (BinkPlayer::Update), the rectangle is drawn on `surface` (slot 5),
	// `dirty` set to it and the other animations redrawn within it. Then:
	// true once the movie is over and it is not kept. Without a movie:
	// true; for a null `surface`: false.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: the rectangle copied onto `surface` from the background
	// copy (DSurface::Alternate), whatever `clip` says.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: the rectangle.
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Slot 7: no movie, or its movie is over.
	bool IsDone() override;

	// Slot 8: nothing (0x5CCA10).
	void DrawToBackground(int unused) override;

	BinkPlayer * Player = nullptr;                   // +0x1C  owned
	Surface * Target = nullptr;                      // +0x20
	RectangleStruct Rect{0, 0, 0, 0};                // +0x24
	DynamicVectorClass<MSAnim *> * Others = nullptr; // +0x34
	bool Keep = false;                               // +0x38  Update never answers true
};

class VQAPlayer;

// The main menu's VQA movie (RTTI MSVQAnim, vtable 0x7EE9B0, 0x30 bytes):
// a VQAPlayer playing onto a surface of the caller's and, when the movie
// is over, the picture of the same name with ".PCX" in its place.
class MSVQAnim : public MSAnim
{
public:
	// gamemd 0x5CCC30 (see the .cpp): not shown, at (0, 0), the timer
	// started now with no time. For a name that is not null and a target,
	// the movie `name` (VQAPlayer::Create with all-zero rectangles, the
	// sound volume times 255 cut toward zero, no flip) whose Source is a
	// 640 x 400 rectangle centred on the target and Area one centred on
	// DSurface::Hidden (halves rounded toward zero); then, made or not,
	// the picture of the text before the first '.' and ".PCX" when that
	// file exists (Read_PCX_File).
	MSVQAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others, bool keep);

	// 0x5CCA20 (gamemd; see the .cpp, no direct caller): as the one above,
	// but Source is a rectangle of the render size (Drawing::RenderWidth
	// by RenderHeight) centred on the target (halves rounded toward zero)
	// and Area is `area` as given.
	MSVQAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others,
		RectangleStruct const * area, bool keep);

	// Slot 0 (deleting 0x5CECB0, plain 0x5CCE40): the picture deleted (its
	// slot 0), the movie freed (VQAPlayer::Free) and deleted.
	~MSVQAnim() override;

	// Slot 4: with a movie not over: its next frame (AdvanceFrame); a frame
	// drawn is shown on `surface` (slot 5), `dirty` set to Area and the
	// other animations redrawn within it. At the movie's end the picture,
	// if any, is copied onto the target at Source (and shown, `dirty` set,
	// the others redrawn the same way); then it is over. Without a movie
	// it is over at once: the picture, if any, is copied onto the target at
	// its own rectangle, slot 5 runs (and draws nothing), `dirty` is set to
	// the picture's rectangle and the others redrawn within it. Answers
	// whether it is over and not kept.
	bool Update(Surface * surface, RectangleStruct * dirty) override;

	// Slot 5: with a movie not over whose Area overlaps `clip` (any for a
	// null `clip`), Area of the background copy (DSurface::Alternate)
	// copied onto `surface` at Source.
	void Draw(Surface * surface, RectangleStruct const * clip) override;

	// Slot 6: the movie's Area; all zero without a movie (a function-local
	// static, 0xABFBA0).
	RectangleStruct * GetRect(RectangleStruct * result) override;

	// Slot 7: whether it is over.
	bool IsDone() override;

	// Slot 8: once over, with a movie and a picture, the picture copied
	// onto the target at Source.
	void DrawToBackground(int unused) override;

	VQAPlayer * Player = nullptr;                    // +0x1C  owned
	Surface * Target = nullptr;                      // +0x20
	DynamicVectorClass<MSAnim *> * Others = nullptr; // +0x24
	Surface * Image = nullptr;                       // +0x28  owned; the ".PCX" picture
	bool Keep = false;                               // +0x2C  Update never answers true
	bool Done = false;                               // +0x2D
};

// MERGE: belongs to file/filesystem.h (not this pass's file), beside the
// char const * overload.
namespace FileSystem {

// The whole of the file named by `name`: LoadWholeFileEx of its text.
void * LoadWholeFileEx(Wstring const & name, bool & allocated);

} // namespace FileSystem
