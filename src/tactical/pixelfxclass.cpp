#include "tactical/pixelfxclass.h"

#include "runtime/crtrand.h"

// The executable's table at 0x8367C8.
PixelFXClass::Kind const PixelFXClass::Kinds[2] = {
	{{158, 158, 224}, {40, 40, 80}, 5, 4095, 12, 3},
	{{255, 255, 240}, {176, 144, 0}, 0, 4095, 30, 15},
};

// gamemd 0x631E10 PixelFXClass::PixelFXClass() (?)
PixelFXClass::PixelFXClass()
{
	Reset(0); // 0x631D40; the vtable 0x7EFDA4 is the language's part
}

// gamemd 0x631E30 PixelFXClass::PixelFXClass(int) (?)
PixelFXClass::PixelFXClass(int kind)
{
	Reset(kind);
}

// gamemd 0x631D40 PixelFXClass::Reset(int) (?)
void PixelFXClass::Reset(int kind)
{
	Kind const & from = Kinds[kind]; // 0x8367C8 + 0x28 kind
	unsigned const place = static_cast<unsigned>(CRT_rand()); // 0x7CB4AA
	OffsetX = static_cast<int>((place & 0x3F) - 0x1F);        // +0x30
	OffsetY = static_cast<int>((place >> 5 & 0x1F) - 0xF);    // +0x34
	Peak[0] = from.Peak[0]; // +0x18
	Peak[1] = from.Peak[1]; // +0x1C
	Peak[2] = from.Peak[2]; // +0x20
	if (from.PeakJitter != 0) {
		unsigned const bits = static_cast<unsigned>(from.PeakJitter) & 0x1F; // shl / shr by CL
		unsigned const mask = (1u << bits) - 1;
		unsigned jitter = static_cast<unsigned>(CRT_rand());
		Peak[0] -= static_cast<int>(mask & jitter);
		jitter >>= bits;
		Peak[1] -= static_cast<int>(mask & jitter);
		jitter >>= bits;
		Peak[2] -= static_cast<int>(jitter & mask);
	}
	Base[0] = Color[0] = from.Base[0]; // +0x24, +0x04
	Base[1] = Color[1] = from.Base[1]; // +0x28, +0x08
	Phase = 0;                         // +0x10
	Base[2] = Color[2] = from.Base[2]; // +0x2C, +0x0C
	unsigned const range = static_cast<unsigned>(from.RateMax - from.RateMin + 1);
	Rate = static_cast<int>(static_cast<unsigned>(CRT_rand()) % range + static_cast<unsigned>(from.RateMin)); // +0x14
	Delay = static_cast<int>(static_cast<unsigned>(CRT_rand()) & static_cast<unsigned>(from.WaitMask)); // +0x38
}

// gamemd 0x631E50 PixelFXClass::Update(int) (?)
void PixelFXClass::Update(int elapsed)
{
	// The 32-bit products and sums wrap as the executable's do.
	Phase = static_cast<int>(static_cast<unsigned>(Phase) + static_cast<unsigned>(Rate) * static_cast<unsigned>(elapsed));
	if (Phase > 0x2000) {
		Phase = 0x2000;
	}
	int share = Phase & 0xFFF;
	if ((Phase & 0x1000) != 0) {
		share = 0x1000 - share;
	}
	int const rest = 0x1000 - share;
	for (int i = 0; i < 3; ++i) {
		Color[i] = static_cast<int>(static_cast<unsigned>(Peak[i]) * static_cast<unsigned>(share)
			+ static_cast<unsigned>(Base[i]) * static_cast<unsigned>(rest)) >> 12; // sar 12
	}
}

// gamemd 0x631EE0 PixelFXClass::Wait(int) (?)
bool PixelFXClass::Wait(int elapsed)
{
	Delay = static_cast<int>(static_cast<unsigned>(Delay) - static_cast<unsigned>(elapsed));
	if (Delay > 0) {
		return false;
	}
	Delay = 0;
	return true;
}

// gamemd 0x631F10 PixelFXClass::SetOffset(int, int) (?)
void PixelFXClass::SetOffset(int x, int y)
{
	OffsetX = x; // +0x30
	OffsetY = y; // +0x34
}
