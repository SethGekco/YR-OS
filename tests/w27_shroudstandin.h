// A stand-in SHROUD.SHP and FOG.SHP for tests that render the tactical
// view without the game's archives. CellClass::BlitShroud (0x47EFE0) asks
// the picture for its frame and reads its pixels unchecked, a fault
// without them (the guards are FIX ShroudNoPicture and ShroudNoPixels).
// Every frame here is one 0xFE pixel, which the blit leaves as it is.
// Installed only while no picture has been fetched; the destructor puts
// back what was there.
#pragma once

#include "cell/cellclass.h"
#include "graphics/shpstruct.h"

#include <cstddef>
#include <cstring>
#include <vector>

class W27ShroudStandIn
{
public:
	static constexpr int Frames = 64;

	W27ShroudStandIn()
		: Bytes(8 + Frames * sizeof(SHPFrame) + Frames, 0)
	{
		auto * const shape = reinterpret_cast<SHPStruct *>(Bytes.data());
		shape->Type = 0;
		shape->Width = 60;
		shape->Height = 30;
		shape->Frames = Frames;
		auto * const frames = reinterpret_cast<SHPFrame *>(Bytes.data() + 8);
		std::size_t const pixels = 8 + Frames * sizeof(SHPFrame);
		for (int i = 0; i < Frames; ++i) {
			frames[i].Width = 1;
			frames[i].Height = 1;
			frames[i].Offset = static_cast<int>(pixels) + i;
			Bytes[pixels + static_cast<std::size_t>(i)] = 0xFE;
		}
		SavedFetched = CellClass::ShroudShapesFetched;
		SavedShroud = CellClass::ShroudShape;
		SavedFog = CellClass::ShroudFogShape;
		if (!CellClass::ShroudShapesFetched) {
			CellClass::ShroudShapesFetched = true;
			CellClass::ShroudShape = shape;
			CellClass::ShroudFogShape = shape;
			Installed = true;
		}
	}

	W27ShroudStandIn(W27ShroudStandIn const &) = delete;
	W27ShroudStandIn & operator=(W27ShroudStandIn const &) = delete;

	~W27ShroudStandIn()
	{
		if (Installed) {
			CellClass::ShroudShapesFetched = SavedFetched;
			CellClass::ShroudShape = SavedShroud;
			CellClass::ShroudFogShape = SavedFog;
		}
	}

private:
	std::vector<unsigned char> Bytes;
	bool SavedFetched = false;
	SHPStruct * SavedShroud = nullptr;
	SHPStruct * SavedFog = nullptr;
	bool Installed = false;
};
