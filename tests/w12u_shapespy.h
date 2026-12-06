#pragma once

// Not a game function: what CC_Draw_Shape (0x4AED70) drew, for the tests of
// its callers (TechnoClass::DrawObject 0x705E00, ParticleClass::DrawIt,
// VeinholeMonsterClass::DrawIt). Until wave 12b CC_Draw_Shape was a pending
// seam whose handler recorded its arguments; it is converted now
// (tests/w12l_shapedraw_test.cpp) and called directly, so these tests read
// the arguments back from what it does:
//
// - the screen: DSurface::Temp is a 1024 x 768 surface of two bytes a pixel,
//   with a depth buffer (ZBuffer::Instance) over it and no alpha buffer;
// - palettes (Palette): a LightConvertClass whose every blitter entry is a
//   recorder, so a run tells the palette and the entry the flags picked
//   (ConvertClass::SelectPlainBlitter, separately verified, answers which
//   entry a set of flags gives), and the palette's CurrentZRemap at the
//   time (the remap);
// - shapes (Sprite): every frame one row of `frameWidth` pixels of its own,
//   so a run's first source byte tells the shape, the frame and the column
//   the frame was cut from (a depth shape cuts it).
//
// Each call that draws makes one run (one row); a call cut away entirely
// (bounds without area, a point off the screen, a depth frame that misses)
// leaves none. The point a run was drawn at is read back as the callers
// pass it: every caller here draws centred (0x200), so the point is the
// pixel plus half the shape's size, less the frame's corner, relative to
// the bounds' corner (CC_Draw_Shape's rectangle is relative to the clip).
//
// A sprite takes itself off every spy watching it when it goes, so a spy
// that outlives a test function's sprites never reads them.

#include "convert/convertclass.h"
#include "graphics/abuffer.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "lighting/lightconvertclass.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <vector>

namespace ShapeSpy {

class Palette;
class Spy;

// The spies alive, for sprites to leave when they go.
inline std::vector<Spy *> & Spies()
{
	static std::vector<Spy *> spies;
	return spies;
}

// One run a blitter was handed.
struct Run
{
	Palette * Owner;
	int Entry;             // the plain table's entry (the run-length table's plus 100)
	unsigned char * Remap; // the palette's CurrentZRemap then
	void * Dst;
	unsigned char * Src;
	int Length;
	int Depth;
	int Brightness;
	unsigned short Tint;   // 0 from the untinted slots
};

inline std::vector<Run> & Runs()
{
	static std::vector<Run> runs;
	return runs;
}

class Recorder final : public Blitter
{
public:
	void Blit_Copy(void * dst, unsigned char * src, int len, int zval, unsigned short *, unsigned short *, int alvl,
		int) override
	{
		Note(dst, src, len, zval, alvl, 0);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short *, unsigned short *,
		int alvl, int, unsigned short tint) override
	{
		Note(dst, src, len, zval, alvl, tint);
	}
	void Blit_Move(void * dst, unsigned char * src, int len, int zval, unsigned short *, unsigned short *,
		int alvl) override
	{
		Note(dst, src, len, zval, alvl, 0);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int len, int zval, unsigned short *, unsigned short *,
		int alvl, unsigned short tint) override
	{
		Note(dst, src, len, zval, alvl, tint);
	}
	void Note(void * dst, unsigned char * src, int len, int zval, int alvl, unsigned short tint);
	Palette * Owner = nullptr;
	int Entry = 0;
};

class RLERecorder final : public RLEBlitter
{
public:
	void Blit_Copy(void * dst, unsigned char * src, int len, int, int zbase, unsigned short *, unsigned short *,
		int alvl, int, unsigned char *) override
	{
		Note(dst, src, len, zbase, alvl, 0);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int len, int, int zbase, unsigned short *,
		unsigned short *, int alvl, int, unsigned char *, unsigned short tint) override
	{
		Note(dst, src, len, zbase, alvl, tint);
	}
	void Note(void * dst, unsigned char * src, int len, int zval, int alvl, unsigned short tint);
	Palette * Owner = nullptr;
	int Entry = 0;
};

// A house-colour palette (what GetRemapColour answers) whose blitters are
// recorders. Its tables are emptied before it goes (the destructor would
// free them).
class Palette
{
public:
	Palette() : Light(&Colours(), &Colours(), &Backing, 1000, 1000, 1000, true, nullptr, 1)
	{
		for (int i = 0; i < 50; ++i) {
			Plain[i].Owner = this;
			Plain[i].Entry = i;
			Light.Blitters[i] = &Plain[i];
		}
		for (int i = 0; i < 39; ++i) {
			Rle[i].Owner = this;
			Rle[i].Entry = 100 + i;
			Light.RLEBlitters[i] = &Rle[i];
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Light.Blitters) {
			entry = nullptr;
		}
		for (RLEBlitter *& entry : Light.RLEBlitters) {
			entry = nullptr;
		}
	}
	Palette(Palette const &) = delete;
	Palette & operator=(Palette const &) = delete;

	LightConvertClass * Get() { return &Light; }

	// The entry ConvertClass::SelectPlainBlitter picks for `flags` (-1 for
	// none).
	int EntryFor(unsigned flags)
	{
		Blitter * const picked = Light.SelectPlainBlitter(static_cast<BlitterFlags>(flags));
		for (int i = 0; i < 50; ++i) {
			if (picked == &Plain[i]) {
				return i;
			}
		}
		return -1;
	}

	static BytePalette const & Colours()
	{
		static BytePalette const colours{};
		return colours;
	}

	BSurface Backing{1, 1, 2, nullptr};
	LightConvertClass Light;
	Recorder Plain[50];
	RLERecorder Rle[39];
};

inline void Recorder::Note(void * dst, unsigned char * src, int len, int zval, int alvl, unsigned short tint)
{
	Runs().push_back(Run{Owner, Entry, Owner->Light.CurrentZRemap, dst, src, len, zval, alvl, tint});
}

inline void RLERecorder::Note(void * dst, unsigned char * src, int len, int zval, int alvl, unsigned short tint)
{
	Runs().push_back(Run{Owner, Entry, Owner->Light.CurrentZRemap, dst, src, len, zval, alvl, tint});
}

// A shape whose frames are each `frameWidth` x 1 stored pixels at the
// frame area's corner (0, 0), with pixels of their own; Frame() moves or
// resizes one (its pixels stay, `frameWidth` of them).
class Sprite
{
public:
	Sprite(short width, short height, short frames, short frameWidth = 1)
		: FrameWidth(frameWidth), Count(frames),
		  Bytes(static_cast<std::size_t>(8 + frames * 0x18 + frames * frameWidth), 0)
	{
		SHPStruct * const shape = Get();
		shape->Type = 0;
		shape->Width = width;
		shape->Height = height;
		shape->Frames = frames;
		for (int i = 0; i < frames; ++i) {
			Frame(i, 0, 0, frameWidth, 1);
			Header(i)->Offset = PixelsAt(i);
		}
	}
	~Sprite();
	Sprite(Sprite const &) = delete;
	Sprite & operator=(Sprite const &) = delete;

	SHPStruct * Get() { return reinterpret_cast<SHPStruct *>(Bytes.data()); }

	void Frame(int index, short left, short top, short width, short height)
	{
		SHPFrame * const frame = Header(index);
		frame->Left = left;
		frame->Top = top;
		frame->Width = width;
		frame->Height = height;
	}

	SHPFrame * Header(int index) { return reinterpret_cast<SHPFrame *>(Bytes.data() + 8) + index; }

	// Whether `src` points into a frame's pixels: which, and the column.
	bool Owns(unsigned char const * src, int & frame, int & column) const
	{
		unsigned char const * const first = Bytes.data() + PixelsAt(0);
		if (src < first || src >= first + Count * FrameWidth) {
			return false;
		}
		int const at = static_cast<int>(src - first);
		frame = at / FrameWidth;
		column = at % FrameWidth;
		return true;
	}

	int PixelsAt(int index) const { return 8 + Count * 0x18 + index * FrameWidth; }

	short FrameWidth;
	short Count;
	std::vector<unsigned char> Bytes;
};

// What one call drew, read back from its run.
struct Drawn
{
	Surface * Target;
	ConvertClass * Convert;
	SHPStruct * Shape;     // null when the source is no watched sprite
	int Frame;
	int Column;            // the first stored column drawn (a depth shape's cut)
	Point2D Where;         // as the caller passed it (see the header comment)
	Point2D Pixel;         // the screen pixel of the run's start
	int Entry;             // the palette's blitter entry
	unsigned char * Remap;
	int Depth;
	int Brightness;
	int Tint;
	int Length;
};

// The screen, the depth buffer and the sprites watched. Puts itself in
// DSurface::Temp and ZBuffer::Instance (ABuffer::Instance null) and gives
// them back when it goes.
class Spy
{
public:
	static constexpr int Width = 1024;
	static constexpr int Height = 768;

	Spy() : Screen(Width, Height), Depth(RectangleStruct{0, 0, Width, Height})
	{
		SavedTemp = DSurface::Temp;
		SavedDepth = ZBuffer::Instance;
		SavedAlpha = ABuffer::Instance;
		DSurface::Temp = &Screen;
		ZBuffer::Instance = &Depth;
		ABuffer::Instance = nullptr;
		Runs().clear();
		Spies().push_back(this);
	}
	~Spy()
	{
		Spies().erase(std::remove(Spies().begin(), Spies().end(), this), Spies().end());
		DSurface::Temp = SavedTemp;
		ZBuffer::Instance = SavedDepth;
		ABuffer::Instance = SavedAlpha;
		Depth.ReleaseSurface();
		Runs().clear();
	}
	Spy(Spy const &) = delete;
	Spy & operator=(Spy const &) = delete;

	void Watch(Sprite & sprite) { Sprites.push_back(&sprite); }
	void Unwatch(Sprite & sprite)
	{
		Sprites.erase(std::remove(Sprites.begin(), Sprites.end(), &sprite), Sprites.end());
	}
	void Clear() { Runs().clear(); }
	std::size_t Count() const { return Runs().size(); }

	// The calls drawn so far, for bounds whose corner is `origin`.
	std::vector<Drawn> Draws(Point2D origin = Point2D{0, 0}) const
	{
		std::vector<Drawn> draws;
		unsigned char const * const pixels = static_cast<unsigned char const *>(Screen.Buffer.Block);
		int const pitch = Width * 2;
		for (Run const & run : Runs()) {
			Drawn drawn{};
			int const offset = static_cast<int>(static_cast<unsigned char const *>(run.Dst) - pixels);
			bool const onScreen = offset >= 0 && offset < pitch * Height;
			drawn.Target = onScreen ? static_cast<Surface *>(const_cast<BSurface *>(&Screen)) : nullptr;
			drawn.Convert = run.Owner->Get();
			drawn.Pixel = Point2D{(offset % pitch) / 2, offset / pitch};
			drawn.Frame = -1;
			for (Sprite * sprite : Sprites) {
				int frame = 0;
				int column = 0;
				if (sprite->Owns(run.Src, frame, column)) {
					SHPStruct * const shape = sprite->Get();
					SHPFrame const * const header = sprite->Header(frame);
					drawn.Shape = shape;
					drawn.Frame = frame;
					drawn.Column = column;
					drawn.Where = Point2D{drawn.Pixel.X - origin.X + shape->Width / 2 - header->Left,
						drawn.Pixel.Y - origin.Y + shape->Height / 2 - header->Top};
				}
			}
			drawn.Entry = run.Entry;
			drawn.Remap = run.Remap;
			drawn.Depth = run.Depth;
			drawn.Brightness = run.Brightness;
			drawn.Tint = run.Tint;
			drawn.Length = run.Length;
			draws.push_back(drawn);
		}
		return draws;
	}

	// The depth BitBlitClip (0x4373B0, separately verified) gives the first
	// of `rows` rows drawn at screen row `y` for `zAdjust` and `zGradient`
	// on this depth buffer (base word 0x8000, at the screen's top): a model
	// of its formula, by hand from the disassembly.
	static int DepthAt(int y, int zAdjust, int zGradient, int rows = 1)
	{
		struct Entry
		{
			int Snap;
			int Step;
			int Period;
			int Change;
			bool FromTop;
		};
		static Entry const entries[5] = {
			{0x70616557, 0x79546E6F, 0x6C436570, 0x40737361, true},
			{1, 1, 1, -1, true},
			{3, 2, 3, -1, true},
			{3, 1, 3, 1, false},
			{1, -1, -1, -1, true},
		};
		Entry const & e = zGradient < -1 || zGradient > 3 ? entries[1] : entries[zGradient + 1];
		if (e.FromTop) {
			int const top = static_cast<unsigned short>(0x8000 - y);
			return (top + zAdjust) / e.Snap * e.Snap;
		}
		int const perChange = e.Period / e.Step;
		int const bottom = static_cast<unsigned short>(0x8000 - rows - y + 1);
		int depth = (bottom + zAdjust) / perChange * perChange - rows / perChange;
		if (e.Period - rows % perChange == e.Period) {
			depth += e.Change;
		}
		return depth;
	}

	BSurface Screen;
	ZBuffer Depth;
	std::vector<Sprite *> Sprites;
	Surface * SavedTemp = nullptr;
	ZBuffer * SavedDepth = nullptr;
	ABuffer * SavedAlpha = nullptr;
};

inline Sprite::~Sprite()
{
	for (Spy * spy : Spies()) {
		spy->Unwatch(*this);
	}
}

} // namespace ShapeSpy
