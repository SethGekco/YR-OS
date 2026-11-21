#pragma once

// Not a test: how the tests of the passes that draw tiles see the tile
// type's cell picture (IsometricTileTypeClass::DrawCell, 0x547CF0, real
// since wave 19b) at work.
//
// - Canvas stands in for the work surface (DSurface::Temp) for its life:
//   16-bit words, room for points from -256 to 767 each way. Each lock
//   notes a Draw (where, and the first word the draw wrote around that
//   corner, read back when the next lock or the unlock comes; Empty when
//   it wrote none), so a test sees where each draw began (the picture's
//   corner, or the clip's where the clip cuts it) and what it drew. A
//   draw the clip leaves nothing of locks nothing.
// - Buffers lends, for its life, the alpha buffer (ABuffer::Instance) a
//   ring as large as the canvas holding 0x7F, and the depth buffer
//   (ZBuffer::Instance) an all-zero one without a surface: a cell picture
//   without depth bytes reads only its top.
// - Light is a LightConvertClass of 256 shades whose colours tell what
//   was drawn: colour k is (k & 0xFF00) | mark << 4 | (k & 0xF). A pixel
//   of picture byte b at alpha 0x7F is colour (alpha table word) | b, so
//   it reads back as Word(LevelOf(intensity), mark, b).
// - Picture is a tile file of `cells` cells across, every cell a plain
//   picture (no depth bytes) whose 900 bytes are all `first` plus the
//   cell's index; with `extra` each cell also has a 2 x 2 extra picture
//   of bytes 0xF four rows above its corner.

#include "convert/bytepalette.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "lighting/lightconvertclass.h"

#include <cstring>
#include <vector>

namespace CellProbe {

constexpr int Size = 1024;
constexpr int Origin = 256;
constexpr unsigned short Empty = 0xDEAD;

struct Draw
{
	int X;
	int Y;
	unsigned short Mark;
};

// What a Light of `mark` draws for picture byte `byte` at `level`.
constexpr unsigned short Word(int level, int mark, int byte)
{
	return static_cast<unsigned short>((level << 8) | ((mark & 0xF) << 4) | (byte & 0xF));
}

// The alpha table's level for an intensity, by hand: the light's row is
// the intensity (none below 1) times 261 shifted right by 11, at most
// 254; the table's word for alpha 0x7F with 256 shades is row * 127 * 255
// / 32258, at most 255.
inline int LevelOf(int intensity)
{
	int row = static_cast<int>(static_cast<unsigned>(intensity < 1 ? 0 : intensity) * 261u) >> 11;
	if (row > 254) {
		row = 254;
	}
	int const level = row * 127 * 255 / 32258;
	return level > 255 ? 255 : level;
}

class Canvas : public Surface
{
public:
	Canvas() : Surface(Size, Size), Words(static_cast<std::size_t>(Size * Size), Empty), Saved(DSurface::Temp)
	{
		DSurface::Temp = this;
	}
	~Canvas() override { DSurface::Temp = Saved; }

	Canvas(Canvas const &) = delete;
	Canvas & operator=(Canvas const &) = delete;

	void * Lock(int x, int y) override
	{
		Close();
		Draws.push_back(Draw{x, y, Empty});
		Open = true;
		return &Words[Index(x, y)];
	}
	bool Unlock() override
	{
		Close();
		return true;
	}
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Size * 2; }

	std::vector<Draw> Draws;

private:
	static std::size_t Index(int x, int y) { return static_cast<std::size_t>((y + Origin) * Size + x + Origin); }

	// The last lock's draw: the first word written around its corner; the
	// words are emptied again.
	void Close()
	{
		if (!Open) {
			return;
		}
		Open = false;
		Draw & draw = Draws.back();
		for (int y = draw.Y; y < draw.Y + 64; ++y) {
			for (int x = draw.X - 64; x < draw.X + 128; ++x) {
				if (y + Origin < 0 || y + Origin >= Size || x + Origin < 0 || x + Origin >= Size) {
					continue;
				}
				unsigned short & word = Words[Index(x, y)];
				if (word != Empty) {
					if (draw.Mark == Empty) {
						draw.Mark = word;
					}
					word = Empty;
				}
			}
		}
	}

	std::vector<unsigned short> Words;
	Surface * Saved;
	bool Open = false;
};

class Buffers
{
public:
	Buffers() : SavedAlpha(ABuffer::Instance), SavedDepth(ZBuffer::Instance)
	{
		Alpha.Bounds = RectangleStruct{0, 0, Size, Size};
		Alpha.BufferPosition = 0;
		Alpha.Surface = &Store;
		Alpha.BufferHead = Store.Data.data();
		Alpha.BufferTail = Store.Data.data() + Store.Data.size();
		Alpha.BufferSize = static_cast<int>(Store.Data.size() * 2);
		Alpha.MaxValue = 0x8000;
		Alpha.Width = Size;
		Alpha.Height = Size;
		ABuffer::Instance = &Alpha;
		ZBuffer::Instance = &Depth;
	}
	~Buffers()
	{
		ABuffer::Instance = SavedAlpha;
		ZBuffer::Instance = SavedDepth;
	}

	Buffers(Buffers const &) = delete;
	Buffers & operator=(Buffers const &) = delete;

private:
	class AlphaWords : public Surface
	{
	public:
		AlphaWords() : Surface(Size, Size), Data(static_cast<std::size_t>(Size * Size), 0x7F) {}
		void * Lock(int x, int y) override
		{
			return &Data[static_cast<std::size_t>((y + Origin) * Size + x + Origin)];
		}
		bool Unlock() override { return true; }
		int GetBytesPerPixel() const override { return 2; }
		std::vector<unsigned short> Data;
	};

	AlphaWords Store;
	ABuffer Alpha{};
	ZBuffer Depth{};
	ABuffer * SavedAlpha;
	ZBuffer * SavedDepth;
};

class Light
{
public:
	Light(Surface * screen, int mark)
	{
		BytePalette const palette{};
		Convert = new LightConvertClass(&palette, &palette, screen, 1000, 1000, 1000, true, nullptr, 256);
		unsigned short * const colours = static_cast<unsigned short *>(Convert->FullColorData);
		for (int k = 0; k < 0x10000; ++k) {
			colours[k] = static_cast<unsigned short>((k & 0xFF00) | ((mark & 0xF) << 4) | (k & 0xF));
		}
	}
	~Light() { delete Convert; }

	Light(Light const &) = delete;
	Light & operator=(Light const &) = delete;

	LightConvertClass * Convert;
};

class Picture
{
public:
	explicit Picture(int cells, int first, bool extra = false)
	{
		std::size_t const cellSize = 0x34 + 900 + 4;
		Cells.resize(cellSize * static_cast<std::size_t>(cells));
		for (int i = 0; i < cells; ++i) {
			unsigned char * const bytes = Cells.data() + cellSize * static_cast<std::size_t>(i);
			IsoTileCellImage header{};
			if (extra) {
				header.ExtraOffset = 0x34 + 900;
				header.ExtraX = 0;
				header.ExtraY = -4;
				header.ExtraWidth = 2;
				header.ExtraHeight = 2;
				header.Flags = 1;
			}
			std::memcpy(bytes, &header, sizeof header);
			std::memset(bytes + 0x34, first + i, 900);
			std::memset(bytes + 0x34 + 900, 0xF, 4);
		}
		Block.resize(sizeof(IsoTileFile) + sizeof(IsoTileCellImage *) * static_cast<std::size_t>(cells));
		IsoTileFile file{};
		file.CellsAcross = cells;
		file.CellsDown = 1;
		file.CellWidth = 60;
		file.CellHeight = 30;
		std::memcpy(Block.data(), &file, sizeof file);
		for (int i = 0; i < cells; ++i) {
			IsoTileCellImage * const cell = Cell(i);
			std::memcpy(Block.data() + sizeof(IsoTileFile) + sizeof cell * static_cast<std::size_t>(i), &cell, sizeof cell);
		}
	}

	SHPStruct * AsImage() { return reinterpret_cast<SHPStruct *>(Block.data()); }

	IsoTileCellImage * Cell(int i)
	{
		return reinterpret_cast<IsoTileCellImage *>(Cells.data() + (0x34 + 900 + 4) * static_cast<std::size_t>(i));
	}

private:
	std::vector<unsigned char> Cells;
	std::vector<unsigned char> Block;
};

} // namespace CellProbe
