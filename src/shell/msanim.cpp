#include "shell/msanim.h"

#include "bitfont/bitfont.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "file/ccfileclass.h"
#include "file/filesystem.h"
#include "graphics/readpcx.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "movie/binkplayer.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"
#include "runtime/wstring.h"

#include <new>

unsigned const MSFadeFlags[4] = {0x406, 0x404, 0x402, 0x400}; // 0x830078

namespace {

// The time the animation's timer has left, as each body inlines it: the
// kept time less the time since the start, 0 once that has used it up;
// the kept time as it is for a stopped timer.
int TimeLeftOf(CDTimerClass const & timer)
{
	int const remain = timer.TimeLeft;
	if (timer.StartTime != -1) {
		int const passed = static_cast<int>(SystemTimer::GetTime()) - timer.StartTime; // 0x6C8C40
		if (passed < remain) {
			return remain - passed;
		} else {
			return 0;
		}
	}
	return remain;
}

// Starts the timer again with `delay`. The executable also copies the
// clock word of a temporary timer it never set into the timer's own (the
// clock carries no data); that copy is left out.
void RestartTimer(CDTimerClass & timer, int delay)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	timer.TimeLeft = delay;
}

// The flags of fade step `step`: solid from 3 on (the bodies index the
// table with min(step, 3)).
unsigned FadeOf(unsigned step)
{
	return step < 4 ? MSFadeFlags[step] : MSFadeFlags[3];
}

// The rectangle the next screen update must cover (each Update inlines
// it): the new frame's rectangle `dirty` grown to take in the old one when
// both are not empty. Quirk: an old right or bottom edge beyond the new
// one is reached with one pixel to spare. The old rectangle when the new
// one is empty; the new one as it is when only the old one is.
void JoinDirty(RectangleStruct & dirty, RectangleStruct const & old)
{
	if (dirty.Width <= 0 || dirty.Height <= 0) {
		dirty = old;
		return;
	}
	if (old.Width <= 0 || old.Height <= 0) {
		return;
	}
	int x = dirty.X;
	int y = dirty.Y;
	int width = dirty.Width;
	int height = dirty.Height;
	if (x > old.X) {
		width += x - old.X;
		x = old.X;
	}
	if (y > old.Y) {
		height += y - old.Y;
		y = old.Y;
	}
	if (x + width < old.X + old.Width) {
		width = old.Width - x + 1 + old.X;
	}
	if (y + height < old.Y + old.Height) {
		height = old.Height - y + 1 + old.Y;
	}
	dirty = RectangleStruct{x, y, width, height};
}

// The shape's frame drawn on `surface` at (x, y) within `bounds` with
// `flags`, full brightness, no remap, depth or offsets (CC_Draw_Shape,
// 0x4AED70; every body passes the same arguments).
void DrawShape(Surface * surface, ConvertClass * convert, SHPStruct * shape, unsigned frame, int x, int y,
	RectangleStruct const & bounds, unsigned flags)
{
	Point2D const where{x, y};
	CC_Draw_Shape(surface, convert, shape, static_cast<int>(frame), &where, &bounds, flags, nullptr, 0, 0, 1000, 0,
		nullptr, 0, 0, 0);
}

// Every animation of `others` but `self` drawn on `surface` within `clip`
// (slot 5), found by the vector's FindItemIndex (slot 4).
void RedrawOthers(DynamicVectorClass<MSAnim *> * others, MSAnim * self, Surface * surface, RectangleStruct const * clip)
{
	int const index = others->FindItemIndex(self);
	for (int i = 0; i < others->Count; ++i) {
		if (i != index) {
			others->Items[i]->Draw(surface, clip);
		}
	}
}

// Whether the frame's rectangle overlaps `clip` (the Draw slots inline
// it: Intersect, 0x421B60).
bool Overlaps(RectangleStruct const & clip, RectangleStruct const & rect)
{
	RectangleStruct overlap;
	Drawing::Intersect(&overlap, clip, rect, nullptr, nullptr);
	return overlap.Width > 0 && overlap.Height > 0;
}

} // namespace

// gamemd 0x4A3970 FileSystem::LoadWholeFileEx(Wstring const&, bool&)
void * FileSystem::LoadWholeFileEx(Wstring const & name, bool & allocated)
{
	// The steps of the char const * overload (0x4A38D0) on the text
	// (Wstring::PeekBuffer, 0x7B5440), inlined in the original.
	return LoadWholeFileEx(name.PeekBuffer(), allocated);
}

// gamemd 0x5CB6C0 MSAnim::MSAnim()
MSAnim::MSAnim() = default;

// gamemd 0x5CEB60 MSAnim::~MSAnim() (deleting)
MSAnim::~MSAnim() = default;

// gamemd 0x5CEAC0 MSAnim::SetVisible(bool) (?)
void MSAnim::SetVisible(bool visible)
{
	Visible = visible;
}

// gamemd 0x5CEAD0 MSAnim::Pause() (?)
void MSAnim::Pause()
{
	if (Timer.StartTime == -1) {
		return;
	}
	Timer.TimeLeft = TimeLeftOf(Timer);
	Timer.StartTime = -1;
}

// gamemd 0x5CEB20 MSAnim::Resume() (?)
void MSAnim::Resume()
{
	if (Timer.StartTime == -1) {
		Timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	}
}

// gamemd 0x5CEB40 MSAnim::IsDone() (?)
bool MSAnim::IsDone()
{
	return false;
}

// gamemd 0x5CEB50 MSAnim::DrawToBackground(int) (?)
void MSAnim::DrawToBackground(int unused)
{
	(void)unused;
}

// gamemd 0x5CB6D0 MSShapeAnim::MSShapeAnim(Wstring const&, int, int, ConvertClass*, int, bool, unsigned) (?)
MSShapeAnim::MSShapeAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay, bool loop,
	unsigned flags)
{
	X = x;
	Y = y;
	Visible = true;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	Timer.TimeLeft = 0;
	Convert = convert;
	Loop = loop;
	Flags = flags;
	Delay = delay;
	Frame = 0;
	ShapeAllocated = false;
	Shape = static_cast<SHPStruct *>(FileSystem::LoadWholeFileEx(name, ShapeAllocated));
	FirstFrame = 0;
	if constexpr (Fixes::Enabled) {
		// FIX MSShapeAnimNoShape: the executable reads the frame count of a
		// missing file through null (LoadWholeFileEx's answer); this makes
		// it a shape of no frames (LastFrame 0xFFFFFFFF) that the slots draw
		// nothing for.
		LastFrame = static_cast<unsigned>((Shape != nullptr ? Shape->Frames : 0) - 1);
	} else {
		LastFrame = static_cast<unsigned>(Shape->Frames - 1);
	}
}

// gamemd 0x5CEB80 MSShapeAnim::~MSShapeAnim() (deleting)
// gamemd 0x5CB750 MSShapeAnim::~MSShapeAnim()
// gamemd 0x5CC2F0 MSShapeAnim::~MSShapeAnim()
MSShapeAnim::~MSShapeAnim()
{
	if (Shape != nullptr && ShapeAllocated) {
		::operator delete(Shape); // 0x7C8B3D
		Shape = nullptr;
		ShapeAllocated = false;
	}
}

RectangleStruct MSShapeAnim::FrameRect(unsigned frame, unsigned flags) const
{
	if constexpr (Fixes::Enabled) {
		// FIX MSShapeAnimNoShape (all zero for a missing shape; the bodies
		// read its bounds through null)
		if (Shape == nullptr) {
			return RectangleStruct{0, 0, 0, 0};
		}
	}
	RectangleStruct rect;
	Shape->GetFrameBounds(&rect, static_cast<int>(frame)); // 0x69E7E0
	rect.X += X;
	rect.Y += Y;
	if ((flags & 0x200) != 0) { // BlitterFlags::Centered
		rect.X -= Shape->Width / 2;
		rect.Y -= Shape->Height / 2;
	}
	return rect;
}

// gamemd 0x5CBCB0 MSShapeAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSShapeAnim::GetRect(RectangleStruct * result)
{
	*result = FrameRect(Frame, Flags);
	return result;
}

// gamemd 0x5CB880 MSShapeAnim::Update(Surface*, RectangleStruct*) (?)
bool MSShapeAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (!Visible || TimeLeftOf(Timer) != 0) {
		*dirty = RectangleStruct{0, 0, 0, 0};
		return false;
	}
	RestartTimer(Timer, Delay);
	RectangleStruct const old = FrameRect(Frame, Flags);
	surface->CopyFromPart(&old, DSurface::Alternate, &old, false, true); // 0x887310
	++Frame;
	if (Frame > LastFrame) {
		if (!Loop) {
			*dirty = old;
			return true;
		}
		Frame = FirstFrame;
	}
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, Flags | 0x400);
	*dirty = FrameRect(Frame, Flags);
	JoinDirty(*dirty, old);
	return false;
}

// gamemd 0x5CBB80 MSShapeAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSShapeAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (clip != nullptr && !Overlaps(*clip, FrameRect(Frame, Flags))) {
		return;
	}
	if (Visible) {
		RectangleStruct bounds;
		surface->GetRect(&bounds);
		DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, Flags | 0x400);
	}
}

// gamemd 0x5CB790 MSShapeAnim::SetFrame(int) (?)
void MSShapeAnim::SetFrame(int frame)
{
	RectangleStruct old;
	GetRect(&old); // slot 6
	Frame = static_cast<unsigned>(frame);
	RectangleStruct now;
	GetRect(&now);
	if (old.X != now.X || old.Y != now.Y || old.Width != now.Width || old.Height != now.Height) {
		DSurface::Hidden->CopyFromPart(&old, DSurface::Alternate, &old, false, true); // 0x88730C, 0x887310
	}
	// FIX MSShapeAnimNoShape (a missing shape has no frames to cut to; the
	// executable reads the count through null)
	unsigned const frames = (Fixes::Enabled && Shape == nullptr) ? 0u : static_cast<unsigned>(Shape->Frames);
	if (Frame >= frames) {
		Frame = frames - 1;
	}
}

// gamemd 0x5CB840 MSShapeAnim::SetFirstFrame(unsigned) (?)
void MSShapeAnim::SetFirstFrame(unsigned frame)
{
	FirstFrame = frame;
	// FIX MSShapeAnimNoShape (no frames; the executable reads through null)
	unsigned const frames = (Fixes::Enabled && Shape == nullptr) ? 0u : static_cast<unsigned>(Shape->Frames);
	if (frames <= frame) {
		FirstFrame = frames - 1;
	}
}

// gamemd 0x5CB860 MSShapeAnim::SetLastFrame(unsigned) (?)
void MSShapeAnim::SetLastFrame(unsigned frame)
{
	LastFrame = frame;
	// FIX MSShapeAnimNoShape (no frames; the executable reads through null)
	unsigned const frames = (Fixes::Enabled && Shape == nullptr) ? 0u : static_cast<unsigned>(Shape->Frames);
	if (frames <= frame) {
		LastFrame = frames - 1;
	}
}

// gamemd 0x5CBD20 MSFadeAnim::MSFadeAnim(Wstring const&, int, int, ConvertClass*, int, unsigned, DynamicVectorClass<MSAnim*>*) (?)
MSFadeAnim::MSFadeAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay, unsigned flags,
	DynamicVectorClass<MSAnim *> * others)
	: MSShapeAnim(name, x, y, convert, delay, false, flags)
{
	// MSShapeAnim's constructor inlined.
	Others = others;
	Step = 0;
}

// gamemd 0x5CEBD0 MSFadeAnim::~MSFadeAnim() (deleting)
MSFadeAnim::~MSFadeAnim() = default;

// gamemd 0x5CBDA0 MSFadeAnim::Update(Surface*, RectangleStruct*) (?)
bool MSFadeAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (!Visible || TimeLeftOf(Timer) != 0) {
		*dirty = RectangleStruct{0, 0, 0, 0};
		return false;
	}
	RestartTimer(Timer, Delay);
	unsigned flags = Flags | FadeOf(Step);
	RectangleStruct const old = FrameRect(Frame, flags);
	surface->CopyFromPart(&old, DSurface::Alternate, &old, false, true); // 0x887310
	if (Others != nullptr) {
		RedrawOthers(Others, this, surface, &old);
	}
	++Frame;
	if (Frame > LastFrame) {
		if (!Loop) {
			*dirty = RectangleStruct{0, 0, 0, 0};
			return true;
		}
		Frame = FirstFrame;
	}
	++Step;
	flags = Flags | FadeOf(Step);
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, flags);
	*dirty = FrameRect(Frame, flags);
	JoinDirty(*dirty, old);
	return false;
}

// gamemd 0x5CC110 MSFadeAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSFadeAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (clip != nullptr && !Overlaps(*clip, FrameRect(Frame, Flags))) {
		return;
	}
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, Flags | FadeOf(Step));
}

// gamemd 0x5CC250 MSOverlayAnim::MSOverlayAnim(Wstring const&, int, int, ConvertClass*, int, DynamicVectorClass<MSAnim*>*, bool, int, bool) (?)
MSOverlayAnim::MSOverlayAnim(Wstring const & name, int x, int y, ConvertClass * convert, int delay,
	DynamicVectorClass<MSAnim *> * others, bool keep, int frame, bool fadeIn)
	: MSShapeAnim(name, x, y, convert, delay, false, 0)
{
	// MSShapeAnim's constructor inlined.
	Keep = keep;
	Step = 0;
	Others = others;
	Frame = static_cast<unsigned>(frame);
	if (!fadeIn) {
		Step = 4;
	}
}

// gamemd 0x5CEC20 MSOverlayAnim::~MSOverlayAnim() (deleting)
MSOverlayAnim::~MSOverlayAnim() = default;

// gamemd 0x5CC330 MSOverlayAnim::Update(Surface*, RectangleStruct*) (?)
bool MSOverlayAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (!Visible || TimeLeftOf(Timer) != 0) {
		*dirty = RectangleStruct{0, 0, 0, 0};
		return false;
	}
	RestartTimer(Timer, Delay);
	if (Step >= 4) {
		return false;
	}
	*dirty = FrameRect(Frame, Flags);
	surface->CopyFromPart(dirty, DSurface::Alternate, dirty, false, true); // 0x887310
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, Flags | FadeOf(Step));
	if (Others != nullptr) {
		RedrawOthers(Others, this, surface, dirty);
	}
	++Step;
	if (Step >= 4) {
		// The solid frame onto the background, within the screen
		// surface's rectangle.
		surface->GetRect(&bounds);
		DrawShape(DSurface::Alternate, Convert, Shape, Frame, X, Y, bounds, Flags | 0x400);
	}
	return !Keep;
}

// gamemd 0x5CC550 MSOverlayAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSOverlayAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (!Visible) {
		return;
	}
	if (clip != nullptr && !Overlaps(*clip, FrameRect(Frame, Flags))) {
		return;
	}
	RectangleStruct bounds;
	surface->GetRect(&bounds);
	DrawShape(surface, Convert, Shape, Frame, X, Y, bounds, Flags | FadeOf(Step));
}

// gamemd 0x5CC740 MSOverlayAnim::IsDone() (?)
bool MSOverlayAnim::IsDone()
{
	return !Visible || Step >= 4;
}

// gamemd 0x5CC6C0 MSOverlayAnim::DrawToBackground(int) (?)
void MSOverlayAnim::DrawToBackground(int unused)
{
	(void)unused;
	if (!Visible) {
		return;
	}
	Surface * const background = DSurface::Alternate; // 0x887310
	RectangleStruct bounds;
	background->GetRect(&bounds);
	DrawShape(background, Convert, Shape, Frame, X, Y, bounds, Flags | FadeOf(Step));
}

// gamemd 0x5CC690 MSOverlayAnim::Restart() (?)
void MSOverlayAnim::Restart()
{
	Step = 0;
}

// gamemd 0x5CC6A0 MSOverlayAnim::Restart(int) (?)
void MSOverlayAnim::Restart(int frame)
{
	Step = 0;
	Frame = static_cast<unsigned>(frame);
}

bool MSPCXAnim::Load(Wstring const & name, DynamicVectorClass<MSAnim *> * others, bool keep)
{
	X = 0;
	Y = 0;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Background = DSurface::Alternate; // 0x887310
	Others = others;
	Image = nullptr;
	Keep = keep;
	Shown = false;
	Rect = RectangleStruct{0, 0, 0, 0};
	Visible = true;
	if (!(name != nullptr)) { // 0x7B47F0
		return false;
	}
	Wstring token;                // 0x7B4620
	name.GetToken(0, ".", token); // 0x7B5F10; "." at 0x826598
	// token + ".PCX" (0x8241AC) is built into storage of the caller's
	// (0x7B4DA0 constructs its answer there) and destroyed once the file
	// has its name.
	alignas(Wstring) unsigned char storage[sizeof(Wstring)];
	Wstring * const fileName = new (storage) Wstring(token + ".PCX"); // 0x7B4DA0
	CCFileClass file(*fileName); // 0x473A30
	fileName->~Wstring();        // 0x7B46F0
	if (!file.Exists(false)) {   // 0x473C50
		return false;
	}
	Image = ::Read_PCX_File(&file, nullptr, nullptr, 0); // 0x630310
	if (Image == nullptr) {
		return false;
	}
	RectangleStruct size;
	Rect = *Image->GetRect(&size); // slot 30
	return true;
}

// gamemd 0x5CE4A0 MSPCXAnim::MSPCXAnim(Wstring const&, DynamicVectorClass<MSAnim*>*, bool) (?)
MSPCXAnim::MSPCXAnim(Wstring const & name, DynamicVectorClass<MSAnim *> * others, bool keep)
{
	if (!Load(name, others, keep)) {
		return;
	}
	RectangleStruct background;
	Background->GetRect(&background);
	// cdq; sub; sar 1: the signed halves round toward zero.
	Rect.X += (background.Width - Rect.Width) / 2;
	Rect.Y += (background.Height - Rect.Height) / 2;
}

// gamemd 0x5CE640 MSPCXAnim::MSPCXAnim(Wstring const&, DynamicVectorClass<MSAnim*>*, Point2D const&, bool) (?)
MSPCXAnim::MSPCXAnim(Wstring const & name, DynamicVectorClass<MSAnim *> * others, Point2D const & position,
	bool keep)
{
	if (!Load(name, others, keep)) {
		return;
	}
	Rect.X = position.X;
	Rect.Y = position.Y;
	RectangleStruct unused;
	Background->GetRect(&unused); // the answer is not read
}

// gamemd 0x5CED70 MSPCXAnim::~MSPCXAnim() (deleting)
// gamemd 0x5CE7B0 MSPCXAnim::~MSPCXAnim()
MSPCXAnim::~MSPCXAnim()
{
	delete Image; // slot 0 with 1
}

// gamemd 0x5CE7D0 MSPCXAnim::Update(Surface*, RectangleStruct*) (?)
bool MSPCXAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (!Shown && Visible) {
		if (Image != nullptr) {
			RectangleStruct from;
			Background->CopyFromPart(&Rect, Image, Image->GetRect(&from), false, true);
			Draw(surface, nullptr); // slot 5
			*dirty = Rect;
			RectangleStruct const clip = Rect;
			bool redraw = true;
			if constexpr (Fixes::Enabled) {
				// FIX MSAnimNoOthers: the executable reads the list of the
				// other animations without a test (a null one is read at
				// address 0); this redraws nothing without one.
				redraw = Others != nullptr;
			}
			if (redraw) {
				RedrawOthers(Others, this, surface, &clip);
			}
		}
		Shown = true;
	}
	return Shown && !Keep;
}

// gamemd 0x5CE8C0 MSPCXAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSPCXAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (Image == nullptr || Shown || !Visible) {
		return;
	}
	// The overlap is inlined against a zeroed rectangle (0x42E410).
	if (clip != nullptr && !Overlaps(*clip, Rect)) {
		return;
	}
	RectangleStruct from;
	surface->CopyFromPart(&Rect, Image, Image->GetRect(&from), false, true);
}

// gamemd 0x5CEA80 MSPCXAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSPCXAnim::GetRect(RectangleStruct * result)
{
	*result = Rect;
	return result;
}

// gamemd 0x5CEAB0 MSPCXAnim::IsDone() (?)
bool MSPCXAnim::IsDone()
{
	return Shown;
}

// gamemd 0x5CEA40 MSPCXAnim::DrawToBackground(int) (?)
void MSPCXAnim::DrawToBackground(int unused)
{
	(void)unused;
	if (Image == nullptr || !Visible) {
		return;
	}
	RectangleStruct from;
	Background->CopyFromPart(&Rect, Image, Image->GetRect(&from), false, true);
}

namespace {

// What MSBitPrintAnim's Update and Draw share (inlined in each): the bit
// font's bounds set to `bounds` as left, top, right and bottom (the last
// pixel inside), and the text drawn in its box. The executable first tests
// the BitText pointer at 0x89C4B8 and the font at 0x89C4D0; the printer is
// an object here (bitfont/bitfont.h), so only the font is tested.
void PrintInBox(MSBitPrintAnim const & anim, Surface * surface, RectangleStruct const & bounds)
{
	BitFont * const font = BitFont::Instance; // 0x89C4D0
	if (font == nullptr) {
		return;
	}
	LTRBStruct const ltrb{bounds.X, bounds.Y, bounds.X + bounds.Width - 1, bounds.Y + bounds.Height - 1};
	font->SetBounds(&ltrb); // 0x433CA0
	BitText::Instance.DrawText(font, surface, anim.Text.PeekBuffer(), anim.Box.X, anim.Box.Y, anim.Box.Width,
		anim.Box.Height, anim.Centred ? 1 : 0, 0, 0); // 0x434CD0
}

} // namespace

// gamemd 0x5CD330 MSBitPrintAnim::MSBitPrintAnim(WideWstring const&, RectangleStruct const&, bool) (?)
MSBitPrintAnim::MSBitPrintAnim(WideWstring const & text, RectangleStruct const & box, bool centred)
	: Text(text) // 0x7B6720
	, Box(box)
	, Keep(false)
	, Centred(centred)
{
	X = box.X;
	Y = box.Y;
	Visible = true;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
}

// gamemd 0x5CED10 MSBitPrintAnim::~MSBitPrintAnim() (deleting)
// gamemd 0x5CD3A0 MSBitPrintAnim::~MSBitPrintAnim()
MSBitPrintAnim::~MSBitPrintAnim() = default; // Text's destructor, 0x7B6760

// gamemd 0x5CD3C0 MSBitPrintAnim::SetKeep(bool) (?)
void MSBitPrintAnim::SetKeep(bool keep)
{
	Keep = keep;
}

// gamemd 0x5CD410 MSBitPrintAnim::Update(Surface*, RectangleStruct*) (?)
bool MSBitPrintAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	PrintInBox(*this, surface, Box);
	*dirty = Box;
	return !Keep;
}

// gamemd 0x5CD4D0 MSBitPrintAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSBitPrintAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	PrintInBox(*this, surface, clip != nullptr ? *clip : Box);
}

// gamemd 0x5CD3D0 MSBitPrintAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSBitPrintAnim::GetRect(RectangleStruct * result)
{
	*result = Box;
	return result;
}

// gamemd 0x5CD400 MSBitPrintAnim::IsDone() (?)
bool MSBitPrintAnim::IsDone()
{
	return Keep;
}

// --- MSPrintAnim --------------------------------------------------------

#include "shell/msfont.h"

// gamemd 0x5CD570 MSPrintAnim::MSPrintAnim(WideWstring const&, int, int, MSFont*, RectangleStruct const*, int, int, bool, bool) (?)
MSPrintAnim::MSPrintAnim(WideWstring const & text, int x, int y, MSFont * font, RectangleStruct const * box,
	int index, int delay, bool cursor, bool centred)
	: Text(text) // 0x7B6720
{
	// The base's part in line (vtable 0x7EE8E8): the corner, shown, the
	// timer started now with no time.
	X = x;
	Y = y;
	Visible = true;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Delay = delay;   // +0x2C
	Cursor = cursor; // +0x30
	LineStart = 0;   // +0x20
	Index = static_cast<unsigned>(index); // +0x24
	EndCount = 0;    // +0x28
	Font = font;     // +0x34
	Keep = false;    // +0x48
	Centred = centred; // +0x49
	CentreOffset = 0;  // +0x4C
	// The timer started again (vtable 0x7EEA00 stored first) with `index`
	// as its time left; the clock word (+0x14) takes an unset stack word
	// of the executable's (the clock asked for the time is a stack
	// temporary): left as it is here.
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = index; // +0x18
	Fit_To_Box(box); // 0x5CD690
	if (centred) {
		// In line: the first line's width from the text itself (no copy,
		// the same sums as CentreLine's), stored in CentreOffset.
		CentreLine(0);
	}
}

// gamemd 0x5CD690 MSPrintAnim::Fit_To_Box(RectangleStruct const*) (?)
void MSPrintAnim::Fit_To_Box(RectangleStruct const * box)
{
	if (box->Width <= 0 || box->Height <= 0) {
		Font->GetTextRect(Text.PeekBuffer(), &Rect); // 0x7B7100; 0x5D30C0
		Rect.X = X;
		Rect.Y = Y;
		return;
	}
	Font->GetTextRect(Text.PeekBuffer(), &Rect);
	X += (box->Width - Rect.Width) / 2; // +0x40; cdq; sub; sar 1
	int const lineHeight = Font->Height; // +0x08
	Y += (box->Height - box->Height / lineHeight * lineHeight) / 2;
	Rect.X += X;
	Rect.Y += Y;
	// The overlap with the box in line (0x42E410 makes the all-zero
	// rectangle answered when there is none).
	RectangleStruct cut{0, 0, 0, 0};
	int left = Rect.X;
	int top = Rect.Y;
	int width = Rect.Width;
	int height = Rect.Height;
	if (box->Width > 0 && box->Height > 0 && Rect.Width > 0 && Rect.Height > 0) {
		if (left < box->X) {
			width += left - box->X;
			left = box->X;
		}
		if (width >= 1) {
			if (top < box->Y) {
				height += top - box->Y;
				top = box->Y;
			}
			if (height >= 1) {
				if (width + left > box->Width + box->X) {
					width = box->X - left + box->Width;
				}
				if (width >= 1) {
					if (top + height > box->Height + box->Y) {
						height = box->Height + box->Y - top;
					}
					if (height >= 1) {
						cut = RectangleStruct{left, top, width, height};
					}
				}
			}
		}
	}
	Rect = cut;
	X += Font->Width / 2; // +0x04
}

// gamemd 0x5CED40 MSPrintAnim::~MSPrintAnim()
MSPrintAnim::~MSPrintAnim() = default;

int MSPrintAnim::CentreLine(unsigned start)
{
	WideWstring rest(Text);                     // 0x7B6720
	rest.TrimRange(0, static_cast<int>(start)); // 0x7B6D90
	int const fontWidth = Font->Width;          // +0x04
	int width = 0;
	if (rest.GetChar(0) != 0) {
		for (unsigned i = 0; rest.GetChar(i) != 10;) {
			width += Font->GetCharWidth(rest.GetChar(i)); // slot 1
			++i;
			if (rest.GetChar(i) == 0) {
				break;
			}
		}
	}
	int const offset = (Rect.Width - width - fontWidth) / 2;
	CentreOffset = offset;
	return offset; // the copy goes (0x7B6760)
}

// gamemd 0x5CDC50 MSPrintAnim::Update(Surface*, RectangleStruct*) (?)
bool MSPrintAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	*dirty = RectangleStruct{0, 0, 0, 0};
	// The timer is asked first; Visible is compared with 1.
	if (TimeLeftOf(Timer) != 0 || !Visible) {
		return false;
	}
	RestartTimer(Timer, Delay);
	if (Index > Text.Length() && EndCount > 2) { // 0x7B71B0
		return !Keep;
	}
	if (Cursor) {
		surface->CopyFromPart(&Rect, DSurface::Alternate, &Rect, false, true); // slot 2; 0x887310
	}
	int x = X;
	int y = Y;
	bool centred = Centred;
	for (unsigned i = LineStart; i <= Index; ++i) {
		WideChar const c = Text.GetChar(i); // 0x7B7110
		if (c == 0) {
			++EndCount;
			break;
		}
		if (centred) {
			x += CentreLine(i);
			centred = false;
		}
		if (c == 10) {
			x = X;
			centred = Centred;
			int const height = Font->Height; // +0x08
			y += height;
			if (height - Y + y > Rect.Height) {
				// No room for the next line: the next update starts after
				// this one (past its break).
				unsigned next = LineStart;
				if (Text.GetChar(next) != 0) { // 0x7B7180
					while (Text.GetChar(next) != 10) {
						++next;
						if (Text.GetChar(next) == 0) {
							break;
						}
					}
				}
				if (Text.GetChar(next) == 10) {
					++next;
				}
				LineStart = next;
				break;
			}
			continue;
		}
		unsigned frame = 2;
		if (Cursor && Index - i < 2) {
			frame = Index - i;
		}
		Font->DrawChar(surface, static_cast<char>(c), x, y, static_cast<int>(frame), 1); // slot 4
		x += Font->GetCharWidth(c);                                                      // slot 1
	}
	*dirty = Rect;
	++Index;
	return false;
}

// gamemd 0x5CDEE0 MSPrintAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSPrintAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (clip != nullptr) {
		RectangleStruct overlap;
		Drawing::Intersect(&overlap, *clip, Rect, nullptr, nullptr); // 0x421B60
		if (overlap.Width <= 0 || overlap.Height <= 0) {
			return;
		}
	}
	int x = X;
	bool centred = Centred;
	int y = Y;
	unsigned const end = Index < Text.Length() ? Index : static_cast<unsigned>(Text.Length());
	for (unsigned i = LineStart; i < end; ++i) {
		if (Text.GetChar(i) == 10) { // 0x7B7180
			centred = Centred;
			int const height = Font->Height;
			x = X;
			y += height;
			if (height + y >= surface->GetHeight()) { // slot 32
				return;
			}
			continue;
		}
		if (centred) {
			x += CentreLine(i);
			centred = false;
		}
		Font->DrawChar(surface, static_cast<char>(Text.GetChar(i)), x, y, 2, 1); // slot 4
		x += Font->GetCharWidth(Text.GetChar(i));                                // slot 1
	}
}

// gamemd 0x5CE2B0 MSPrintAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSPrintAnim::GetRect(RectangleStruct * result)
{
	*result = Rect;
	return result;
}

// gamemd 0x5CE2E0 MSPrintAnim::SetKeep(bool) (?)
void MSPrintAnim::SetKeep(bool keep)
{
	if (keep != Keep) {
		Keep = keep; // +0x48
	}
}

// gamemd 0x5CE300 MSPrintAnim::IsDone() (?)
bool MSPrintAnim::IsDone()
{
	return Keep && Index > Text.Length() && EndCount > 2;
}

// gamemd 0x5CE330 MSPrintAnim::Line_Width(WideWstring const&) (?)
int MSPrintAnim::Line_Width(WideWstring const & text)
{
	int width = 0;
	if (text.GetChar(0) == 0) { // 0x7B7180
		return width;
	}
	for (unsigned i = 0; text.GetChar(i) != 10;) {
		width += Font->GetCharWidth(text.GetChar(i)); // slot 1; +0x34
		++i;
		if (text.GetChar(i) == 0) {
			break;
		}
	}
	return width;
}

// The vector functions the executable holds for MSAnim *: each is a
// template body of runtime/vectorclass.h again (ledger/vectors.tsv names
// them).
// gamemd 0x5D2CA0 VectorClass<MSAnim *>::~VectorClass() (deleting)
// gamemd 0x5D2CF0 DynamicVectorClass<MSAnim *>::~DynamicVectorClass() (deleting)
template VectorClass<MSAnim *>::~VectorClass();
// gamemd 0x5D27E0 VectorClass<MSAnim *>::operator==(VectorClass<MSAnim *> const &) const
template bool VectorClass<MSAnim *>::operator==(VectorClass<MSAnim *> const &) const;
// gamemd 0x5D2820 VectorClass<MSAnim *>::SetCapacity(int, MSAnim * *)
template bool VectorClass<MSAnim *>::SetCapacity(int, MSAnim * *);
// gamemd 0x5D2960 DynamicVectorClass<MSAnim *>::SetCapacity(int, MSAnim * *)
template bool DynamicVectorClass<MSAnim *>::SetCapacity(int, MSAnim * *);
// gamemd 0x5D28D0 VectorClass<MSAnim *>::Clear()
template void VectorClass<MSAnim *>::Clear();
// gamemd 0x5D2720 DynamicVectorClass<MSAnim *>::Clear()
template void DynamicVectorClass<MSAnim *>::Clear();
// gamemd 0x5D2900 VectorClass<MSAnim *>::FindItemIndex(MSAnim * const &) const
template int VectorClass<MSAnim *>::FindItemIndex(MSAnim * const &) const;
// gamemd 0x5D2A10 DynamicVectorClass<MSAnim *>::FindItemIndex(MSAnim * const &) const
template int DynamicVectorClass<MSAnim *>::FindItemIndex(MSAnim * const &) const;
// gamemd 0x5D2940 VectorClass<MSAnim *>::GetItemIndex(MSAnim * const *) const
// gamemd 0x5D2750 VectorClass<MSAnim *>::GetItemIndex(MSAnim * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<MSAnim *>::GetItemIndex(MSAnim * const *) const;
// gamemd 0x5D2770 VectorClass<MSAnim *>::GetItem(int) const
template MSAnim * VectorClass<MSAnim *>::GetItem(int) const;

// --- MSBinkAnim ---------------------------------------------------------

// gamemd 0x5CC760 MSBinkAnim::MSBinkAnim(Wstring const&, Surface*, DynamicVectorClass<MSAnim*>*, RectangleStruct const&, bool) (?)
MSBinkAnim::MSBinkAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others,
	RectangleStruct const & rect, bool keep)
{
	X = rect.X;
	Y = rect.Y;
	Visible = true;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Player = nullptr;
	Target = target;
	Rect = rect;
	Others = others;
	Keep = keep;
	if (name.Length() > 0) { // 0x7B54B0
		Player = new BinkPlayer(name.PeekBuffer(), target); // 0x7C8E17 (0x34 bytes); 0x7B5440; 0x4326C0
		// The executable calls SetPosition on whatever the allocation gave
		// (null when it failed); the allocation does not fail here.
		Player->SetPosition(rect.X, rect.Y); // 0x432AB0
	}
}

// gamemd 0x5CEC70 MSBinkAnim::~MSBinkAnim() (deleting)
// gamemd 0x5CC820 MSBinkAnim::~MSBinkAnim()
MSBinkAnim::~MSBinkAnim()
{
	delete Player; // 0x432700, 0x7C8B3D
}

// gamemd 0x5CC8A0 MSBinkAnim::Update(Surface*, RectangleStruct*) (?)
bool MSBinkAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (surface == nullptr) {
		return false;
	}
	if (Player == nullptr) {
		return true;
	}
	if (!Player->IsDone() && Player->Update()) { // 0x432C50; 0x433040
		Draw(surface, nullptr); // slot 5
		*dirty = Rect;
		// The list is read without a test.
		if (!Fixes::Enabled || Others != nullptr) { // FIX MSAnimNoOthers (a null list not looked at)
			RedrawOthers(Others, this, surface, &Rect);
		}
	}
	return Player->IsDone() && !Keep;
}

// gamemd 0x5CC970 MSBinkAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSBinkAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	// The overlap with `clip` is computed inline and not used: the whole
	// rectangle is copied whatever `clip` is.
	static_cast<void>(clip);
	surface->CopyFromPart(&Rect, DSurface::Alternate, &Rect, false, true); // slot 2; 0x887310
}

// gamemd 0x5CC850 MSBinkAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSBinkAnim::GetRect(RectangleStruct * result)
{
	*result = Rect;
	return result;
}

// gamemd 0x5CC880 MSBinkAnim::IsDone() (?)
bool MSBinkAnim::IsDone()
{
	return Player == nullptr || Player->IsDone(); // 0x432C50
}

// gamemd 0x5CCA10 MSBinkAnim::DrawToBackground(int) (?)
void MSBinkAnim::DrawToBackground(int)
{
}

// --- MSVQAnim -----------------------------------------------------------

#include "game/gameoptionsclass.h"
#include "movie/vqaplayer.h"

// gamemd 0x5CCA20 MSVQAnim::MSVQAnim(Wstring const&, Surface*, DynamicVectorClass<MSAnim*>*, RectangleStruct const*, bool) (?)
MSVQAnim::MSVQAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others,
	RectangleStruct const * area, bool keep)
{
	X = 0;
	Y = 0;
	Visible = false;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Keep = keep;
	Player = nullptr;
	Target = target;
	Others = others;
	Image = nullptr;
	Done = false;
	if (!(name != nullptr) || target == nullptr) { // 0x7B47F0
		return;
	}
	// The sound volume (0xA8EB98) times 255.0 (0x7EAA50), cut toward zero
	// (_ftol 0x7C5F00), as the constructor below.
	int const volume = static_cast<int>(
		static_cast<long long>(static_cast<double>(GameOptionsClass::Instance.SoundVolume) * 255.0));
	RectangleStruct const none{0, 0, 0, 0};
	Player = VQAPlayer::Create(name.PeekBuffer(), target, none, none, volume, 0); // 0x7B5440; 0x5BFAA0
	if (Player != nullptr) {
		// The render size (0x8A00A4, 0x8A00A8) read before the target's
		// slots and again for the halves; cdq; sub; sar 1 rounds them
		// toward zero.
		int const width = Drawing::RenderWidth;
		int const height = Drawing::RenderHeight;
		int const top = (target->GetHeight() - Drawing::RenderHeight) / 2;  // slot 32
		int const left = (target->GetWidth() - Drawing::RenderWidth) / 2;   // slot 31
		Player->Source = RectangleStruct{left, top, width, height}; // +0x24
		Player->Area = *area;                                       // +0x34, unchecked
	}
	Wstring token;                // 0x7B4620
	name.GetToken(0, ".", token); // 0x7B5F10; "." at 0x826598
	// token + ".PCX" (0x8241AC) built in the caller's storage (0x7B4DA0)
	// and destroyed once the file has its name.
	alignas(Wstring) unsigned char storage[sizeof(Wstring)];
	Wstring * const fileName = new (storage) Wstring(token + ".PCX");
	CCFileClass file(*fileName); // 0x473A30
	fileName->~Wstring();        // 0x7B46F0
	if (file.Exists(false)) {    // 0x473C50
		Image = ::Read_PCX_File(&file, nullptr, nullptr, 0); // 0x630310
	}
}

// gamemd 0x5CCC30 MSVQAnim::MSVQAnim(Wstring const&, Surface*, DynamicVectorClass<MSAnim*>*, bool) (?)
MSVQAnim::MSVQAnim(Wstring const & name, Surface * target, DynamicVectorClass<MSAnim *> * others, bool keep)
{
	X = 0;
	Y = 0;
	Visible = false;
	Timer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
	Timer.TimeLeft = 0;
	Keep = keep;
	Player = nullptr;
	Target = target;
	Others = others;
	Image = nullptr;
	Done = false;
	if (!(name != nullptr) || target == nullptr) { // 0x7B47F0
		return;
	}
	// The sound volume (GameOptionsClass +0x38, 0xA8EB98) times 255.0
	// (0x7EAA50), cut toward zero (_ftol); the product of a float and 255
	// is exact in a double.
	int const volume = static_cast<int>(
		static_cast<long long>(static_cast<double>(GameOptionsClass::Instance.SoundVolume) * 255.0));
	RectangleStruct const none{0, 0, 0, 0};
	Player = VQAPlayer::Create(name.PeekBuffer(), target, none, none, volume, 0); // 0x7B5440; 0x5BFAA0
	if (Player != nullptr) {
		// cdq; sub; sar 1: the signed halves round toward zero.
		Player->Source = RectangleStruct{(target->GetWidth() - 640) / 2, (target->GetHeight() - 400) / 2, 640,
			400}; // +0x24; slots 31, 32
		Surface * const hidden = DSurface::Hidden; // 0x88730C
		Player->Area = RectangleStruct{(hidden->GetWidth() - 640) / 2, (hidden->GetHeight() - 400) / 2, 640,
			400}; // +0x34
	}
	Wstring token;                // 0x7B4620
	name.GetToken(0, ".", token); // 0x7B5F10; "." at 0x826598
	// token + ".PCX" (0x8241AC) is built into storage of the caller's
	// (0x7B4DA0 constructs its answer there) and destroyed once the file
	// has its name.
	alignas(Wstring) unsigned char storage[sizeof(Wstring)];
	Wstring * const fileName = new (storage) Wstring(token + ".PCX"); // 0x7B4DA0
	CCFileClass file(*fileName); // 0x473A30
	fileName->~Wstring();        // 0x7B46F0
	if (file.Exists(false)) {    // 0x473C50
		Image = ::Read_PCX_File(&file, nullptr, nullptr, 0); // 0x630310
	}
}

// gamemd 0x5CECB0 MSVQAnim::~MSVQAnim() (deleting)
// gamemd 0x5CCE40 MSVQAnim::~MSVQAnim()
MSVQAnim::~MSVQAnim()
{
	delete Image; // slot 0 with 1
	if (Player != nullptr) {
		VQAPlayer::Free(Player); // 0x5BFF00
		delete Player;           // 0x5C01F0, 0x7C8B3D
	}
}

// gamemd 0x5CCE90 MSVQAnim::Update(Surface*, RectangleStruct*) (?)
bool MSVQAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	if (Player != nullptr) {
		if (!Done) {
			char done = 0;
			if (Player->AdvanceFrame(&done)) { // 0x5C0080
				Draw(surface, nullptr); // slot 5
				*dirty = Player->Area;  // +0x34
				// The list is read without a test, as below.
				if (!Fixes::Enabled || Others != nullptr) { // FIX MSAnimNoOthers (a null list not looked at)
					RedrawOthers(Others, this, surface, &Player->Area);
				}
			}
			if (done == 1 && Image != nullptr) {
				RectangleStruct from;
				Target->CopyFromPart(&Player->Source, Image, Image->GetRect(&from), false, true); // slots 2, 30
				Draw(surface, nullptr);
				*dirty = Player->Area;
				if (!Fixes::Enabled || Others != nullptr) { // FIX MSAnimNoOthers
					RedrawOthers(Others, this, surface, &Player->Area);
				}
			}
			// The byte itself is stored; AdvanceFrame only writes 0 and 1.
			if (done != 0) {
				Done = true; // +0x2D
			}
		}
	} else {
		if (!Done && Image != nullptr) {
			RectangleStruct from;
			RectangleStruct const rect = *Image->GetRect(&from); // slot 30
			Target->CopyFromPart(&rect, Image, &rect, false, true);
			Draw(surface, nullptr); // draws nothing without a movie
			*dirty = rect;
			if (!Fixes::Enabled || Others != nullptr) { // FIX MSAnimNoOthers
				RedrawOthers(Others, this, surface, &rect);
			}
		}
		Done = true;
	}
	return Done && !Keep;
}

// gamemd 0x5CD0E0 MSVQAnim::Draw(Surface*, RectangleStruct const*) (?)
void MSVQAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (Player == nullptr || Done) {
		return;
	}
	// The overlap is inlined against a zeroed rectangle (0x54A120).
	if (clip != nullptr && !Overlaps(*clip, Player->Area)) {
		return;
	}
	surface->CopyFromPart(&Player->Source, DSurface::Alternate, &Player->Area, false, true); // slot 2; 0x887310
}

// gamemd 0x5CD290 MSVQAnim::GetRect(RectangleStruct*) (?)
RectangleStruct * MSVQAnim::GetRect(RectangleStruct * result)
{
	// A function-local static (0xABFBA0, guard bit 0 of 0xABFB98, its
	// atexit 0x5CD310), all zero.
	static RectangleStruct const none{0, 0, 0, 0};
	*result = Player != nullptr ? Player->Area : none;
	return result;
}

// gamemd 0x5CD320 MSVQAnim::IsDone() (?)
bool MSVQAnim::IsDone()
{
	return Done;
}

// gamemd 0x5CD240 MSVQAnim::DrawToBackground(int) (?)
void MSVQAnim::DrawToBackground(int)
{
	if (Done && Player != nullptr && Image != nullptr) {
		RectangleStruct from;
		Target->CopyFromPart(&Player->Source, Image, Image->GetRect(&from), false, true); // slots 2, 30
	}
}

// --- MSTypingAnim (no caller) -------------------------------------------

#include "audio/audiocontroller.h"
#include "runtime/fpu.h"

// The update of a typed text nothing in the executable reaches (see the
// header): converted as written.
// gamemd 0x5CE0C0 MSTypingAnim::Update(Surface *, RectangleStruct *) (?)
bool MSTypingAnim::Update(Surface * surface, RectangleStruct * dirty)
{
	// The timer is asked first; Visible is compared with 1.
	if (TimeLeftOf(Timer) != 0 || !Visible) {
		*dirty = RectangleStruct{0, 0, 0, 0};
		return false;
	}
	RestartTimer(Timer, Delay);
	if (Index >= Text.Length()) { // 0x7B71B0
		// The sound volume (GameOptionsClass +0x38, 0xA8EB98) times 64.0
		// (0x7EEA24), cut toward zero (_ftol, 0x7C5F00); "bleep1" at
		// 0x830178.
		AudioEventTag::CreateNamed("bleep1",
			FPU::Ftol(static_cast<double>(GameOptionsClass::Instance.SoundVolume) * 64.0)); // 0x406670
		return true;
	}
	if (Cursor && LastRect.Width > 0 && LastRect.Height > 0) {
		surface->CopyFromPart(&LastRect, DSurface::Alternate, &LastRect, false, true); // slot 2; 0x887310
	}
	int x = X;
	if (Centred) {
		x += CentreOffset;
	}
	unsigned next = Index;
	WideChar c = Text.GetChar(next++); // 0x7B7180
	while (c != 10 && c != 0) {
		Font->DrawChar(surface, static_cast<char>(c), x, LineTop, static_cast<int>(CursorStep), 0); // slot 4
		x += Font->GetCharWidth(c);                                                                 // slot 1
		c = Text.GetChar(next++);
	}
	*dirty = RectangleStruct{Rect.X, LineTop, Rect.Width, Font->Height}; // +0x08
	if (CursorStep == 2) {
		LastRect = RectangleStruct{0, 0, 0, 0};
		Index = next;
		if (c == 10) {
			AudioEventTag::CreateNamed("bleep1",
				FPU::Ftol(static_cast<double>(GameOptionsClass::Instance.SoundVolume) * 64.0)); // 0x406670
			LineTop += Font->Height;
		}
	} else {
		LastRect = *dirty;
	}
	if (Cursor) {
		++CursorStep;
		if (CursorStep > 2) {
			CursorStep = 0;
		}
	}
	return false;
}

// gamemd 0x5CE3A0 MSTypingAnim::Draw(Surface *, RectangleStruct const *) (?)
void MSTypingAnim::Draw(Surface * surface, RectangleStruct const * clip)
{
	if (clip != nullptr) {
		RectangleStruct cut;
		Drawing::Intersect(&cut, Rect, *clip, nullptr, nullptr); // 0x421B60; +0x38
		if (cut.Width <= 0 || cut.Height <= 0) {
			return;
		}
	}
	unsigned const count = Index; // +0x20, read once
	int y = Y; // +0x08
	int x = X; // +0x04
	for (unsigned i = 0; i < count; ++i) {
		WideChar const c = Text.GetChar(i); // 0x7B7180
		if (c == 10) {
			x = X;
			int const lineHeight = Font->Height; // +0x08
			y += lineHeight;
			if (lineHeight + y >= surface->GetHeight()) { // slot 32
				return;
			}
		} else {
			Font->DrawChar(surface, static_cast<char>(Text.GetChar(i)), x, y, 2, 1); // slot 4
			x += Font->GetCharWidth(Text.GetChar(i));                             // slot 1
		}
	}
}
