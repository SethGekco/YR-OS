#include "spotlight/spotlightclass.h"

#include "drawing/drawing.h"
#include "game/game.h"
#include "graphics/surface.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"

#include <new>

// gamemd 0x5FF1D0 SpotlightClass::Array initializer (?)
// gamemd 0x5FF210 SpotlightClass::Array exit routine (?)
DynamicVectorClass<SpotlightClass *> SpotlightClass::Array; // 0xAC1678
// The exit routine (atexit from the initializer) is the vector's
// destructor in line: its vtable put back, the items freed when the
// vector owns them (+0x0D) and the pointer, the owner flag and the
// capacity cleared.
Surface * SpotlightClass::SurfaceCache[74] = {};
bool SpotlightClass::CacheBuilt = false;
void * SpotlightClass::DrawBuffer = nullptr;

// gamemd 0x5FF250 SpotlightClass::SpotlightClass(CoordStruct, int)
SpotlightClass::SpotlightClass(CoordStruct coords, int size)
{
	Coords = coords;
	MovementRadius = 0;
	DisableFlags = 0;
	Size = size;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x5FF2D0 SpotlightClass::~SpotlightClass()
SpotlightClass::~SpotlightClass()
{
	// The removal is inlined (FindItemIndex through the vtable).
	int const index = Array.FindItemIndex(this);
	if (index != -1 && index < Array.Count) {
		--Array.Count;
		for (int k = index; k < Array.Count; ++k) {
			Array.Items[k] = Array.Items[k + 1];
		}
	}
}

// gamemd 0x5FF320 SpotlightClass::Update()
void SpotlightClass::Update()
{
	MovementRadius += 8;
	if (MovementRadius >= 80) {
		// The destructor is inlined in the original, followed by the
		// release of the storage.
		delete this;
	}
}

// gamemd 0x5FF390 SpotlightClass::UpdateAll() (?)
void SpotlightClass::UpdateAll()
{
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xAC1688, read once
		SpotlightClass * const spotlight = Array.Items[i]; // 0xAC167C
		if constexpr (Fixes::Enabled) {
			// FIX SpotlightUpdateAllNullEntry: the executable (Update in
			// line) reads and writes a null entry's radius before its null
			// test (a fault); this passes the entry over.
			if (spotlight == nullptr) {
				continue;
			}
		}
		spotlight->Update(); // the null test only before the delete
	}
}

// gamemd 0x5FF420 SpotlightClass::Build_Cache() (?)
void SpotlightClass::Build_Cache()
{
	if (!CacheBuilt) { // 0xAC1834
		RectangleStruct const clip{0, 0, 0xFF, 0xFF};
		// Each picture: a BSurface of 256 x 128, one byte a pixel, made
		// when missing (0x7C8E17 of 0x20; `new` throws here where the
		// executable stores null and then calls through it) and filled
		// with 0 (slot 6). A 256 x 256 one on the stack, filled
		// with 0 (XSurface::Fill called directly), gets the circles; its
		// even rows are then copied to the picture's rows (slot 2, the row
		// 0, 2i, 255 x 1 to 0, i, 255 x 1, flags false and true). The stack
		// surface's buffer is freed at the end of each round (0x43AE50).
		auto const make = [](Surface *& picture) {
			if (picture == nullptr) {
				picture = new BSurface(0x100, 0x80, 1, nullptr); // 0x4AEC60, 0x43AD00
			}
			picture->Fill(0); // slot 6
		};
		auto const squash = [](Surface * picture, BSurface & circles) {
			for (int row = 0; row < 0x80; ++row) {
				RectangleStruct const to{0, row, 0xFF, 1};
				RectangleStruct const from{0, row * 2, 0xFF, 1};
				picture->CopyFromPart(&to, &circles, &from, false, true); // slot 2
			}
		};
		// The first 64: sizes 1, 3, ... 127, each a pile of circles from
		// its size down by 2 to above 0, the colour from 12 up by 4 (held
		// to 255).
		Surface ** picture = &SurfaceCache[0]; // 0xAC1698
		for (int size = 1; size < 0x81; size += 2, ++picture) {
			make(*picture);
			BSurface circles(0x100, 0x100, 1, nullptr);
			circles.XSurface::Fill(0); // 0x7BBAB0
			int color = 0xC;
			for (int radius = size; radius > 0; radius -= 2, color += 4) {
				circles.FillCircle(0x80, 0x80, radius, clip, color > 0xFF ? 0xFF : color); // 0x7BB920
			}
			squash(*picture, circles);
		}
		// The next ten (0xAC1798): one circle each, its radius the index
		// less SpotlightRadius x 60 x the constant at 0x7EF6F8 (-5/1792;
		// fild, fmul, _ftol), its colour from 0x80 down by 6 while above
		// 0x44.
		picture = &SurfaceCache[64];
		int index = 0;
		for (int color = 0x80; color > 0x44; color -= 6, ++index, ++picture) {
			make(*picture);
			BSurface circles(0x100, 0x100, 1, nullptr);
			circles.XSurface::Fill(0);
			int const scaled = RulesClass::Instance->SpotlightRadius * 60; // 0x8871E0 +0x7A8
			int const radius = index - FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(scaled), -0.0027901785714285715)); // 0x7C5F00
			circles.FillCircle(0x80, 0x80, radius, clip, static_cast<unsigned>(color));
			squash(*picture, circles);
		}
		CacheBuilt = true;
	}
	PixelLayout = Drawing::GetColorMode(); // 0x4BBC90; 0x833588
	int family = 5;
	bool mmx = false;
	Game::IdentifyProcessor(&family, &mmx, nullptr, 0); // 0x4E6150
	if (mmx && DrawBuffer == nullptr) { // 0xAC1838
		// The table of Draw's blitters: for each 16-bit pixel value its
		// three channels, each the value shifted right (a 16-bit shift) and
		// the low byte shifted left (an 8-bit shift) by the Drawing
		// shifts, packed as 0x00RRGGBB.
		unsigned * const table = static_cast<unsigned *>(::operator new(0x40000)); // 0x7C8E17
		DrawBuffer = table;
		for (unsigned value = 0; value < 0x10000; ++value) {
			auto const channel = [value](int right, int left) {
				unsigned char const low = static_cast<unsigned char>(value >> (right & 0x1F));
				return static_cast<unsigned char>(static_cast<unsigned>(low) << (left & 0x1F));
			};
			unsigned const red = channel(Drawing::RedShiftLeft, Drawing::RedShiftRight);       // 0x8A0DD0, 0x8A0DD4
			unsigned const green = channel(Drawing::GreenShiftLeft, Drawing::GreenShiftRight); // 0x8A0DE0, 0x8A0DE4
			unsigned const blue = channel(Drawing::BlueShiftLeft, Drawing::BlueShiftRight);    // 0x8A0DD8, 0x8A0DDC
			table[value] = (red << 16) | (green << 8) | blue;
		}
	}
}

// gamemd 0x5FF800 SpotlightClass::FreeCache() (?)
void SpotlightClass::FreeCache()
{
	if (DrawBuffer != nullptr) {
		::operator delete(DrawBuffer); // 0x7C8B3D
		DrawBuffer = nullptr;
	}
	for (Surface *& surface : SurfaceCache) { // 0xAC1698 up to 0xAC17C0
		if (surface != nullptr) {
			delete surface; // slot 0 with 1
		}
		surface = nullptr;
	}
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to SpotlightClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x5FFFC0 DynamicVectorClass<SpotlightClass *>::Clear()
template void DynamicVectorClass<SpotlightClass *>::Clear();

#include "runtime/vectorclass.h"

// The vector functions the executable holds for SpotlightClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x600280 VectorClass<SpotlightClass *>::~VectorClass() (deleting)
// gamemd 0x6002D0 DynamicVectorClass<SpotlightClass *>::~DynamicVectorClass() (deleting)
template VectorClass<SpotlightClass *>::~VectorClass();
// gamemd 0x600020 VectorClass<SpotlightClass *>::operator==(VectorClass<SpotlightClass *> const &) const
template bool VectorClass<SpotlightClass *>::operator==(VectorClass<SpotlightClass *> const &) const;
// gamemd 0x600060 VectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *)
template bool VectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *);
// gamemd 0x6001A0 DynamicVectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *)
template bool DynamicVectorClass<SpotlightClass *>::SetCapacity(int, SpotlightClass * *);
// gamemd 0x600110 VectorClass<SpotlightClass *>::Clear()
template void VectorClass<SpotlightClass *>::Clear();
// gamemd 0x600140 VectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const
template int VectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const;
// gamemd 0x600250 DynamicVectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const
template int DynamicVectorClass<SpotlightClass *>::FindItemIndex(SpotlightClass * const &) const;
// gamemd 0x600180 VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const
// gamemd 0x5FFFF0 VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<SpotlightClass *>::GetItemIndex(SpotlightClass * const *) const;
// gamemd 0x600010 VectorClass<SpotlightClass *>::GetItem(int) const
template SpotlightClass * VectorClass<SpotlightClass *>::GetItem(int) const;
