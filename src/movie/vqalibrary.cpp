// The VQA movie library's converted functions (see movie/vqalibrary.h),
// wave 15b, middle range.

#include "movie/vqalibrary.h"

#include "runtime/pending.h"

#include <cstdint>
#include <new>

unsigned short * VQA::ColorTable = nullptr; // 0xB1D14C

// gamemd 0x7BE640 VQA::DefaultConfig(VQAConfig *) (?)
void VQA::DefaultConfig(VQAConfig * config)
{
	*config = VQAConfig{}; // the 0x22 ints at 0x84E738 (rep movsd)
}

// gamemd 0x7BE660 VQA::ClearMark(VQAHandle *) (?)
void VQA::ClearMark(VQAHandle * handle)
{
	handle->Mark6D0 = -1; // +0x6D0
}

// gamemd 0x7C3230 VQA::SetDrawers(VQAHandle *, VQADrawer, VQADrawer) (?)
int VQA::SetDrawers(VQAHandle * handle, VQADrawer drawer1, VQADrawer drawer2)
{
	handle->Drawer1 = drawer1 != nullptr ? drawer1 : &NoDrawer; // +0x784; 0x7BF220
	handle->Drawer2 = drawer2 != nullptr ? drawer2 : &NoDrawer; // +0x788
	return -1;
}

void VQA::NoDrawer()
{
}

// gamemd 0x7C3270 VQA::SetDrawBuffer(VQAHandle *, void *, unsigned, unsigned, int, int) (?)
int VQA::SetDrawBuffer(VQAHandle * handle, void * buffer, unsigned width, unsigned height, int x, int y)
{
	unsigned const flags = handle->Config.DrawFlags; // +0x80
	unsigned const mirror = flags & 0x30;
	if (width == 0) {
		width = handle->ImageWidth; // +0xEE
	}
	if (height == 0) {
		height = handle->ImageHeight; // +0xF0
	}
	if (x < 0 && y < 0) {
		// The place the header gives, or centered; the unsigned shifts of
		// the original (a picture wider than the buffer wraps to a huge
		// place, which the check below refuses). No mirroring here.
		if ((flags & 0x8) != 0) {
			if ((flags & 0x40) != 0) {
				handle->DrawX = static_cast<int>(static_cast<unsigned>(handle->X) >> 1); // +0xFA
				handle->DrawY = static_cast<int>(static_cast<unsigned>(handle->Y) >> 1); // +0xFC
			} else {
				handle->DrawX = handle->X;
				handle->DrawY = handle->Y;
			}
		} else if ((flags & 0x40) != 0) {
			handle->DrawX = static_cast<int>((width - (static_cast<unsigned>(handle->ImageWidth) >> 1)) >> 1);
			handle->DrawY = static_cast<int>((height - (static_cast<unsigned>(handle->ImageHeight) >> 1)) >> 1);
		} else {
			handle->DrawX = static_cast<int>((width - handle->ImageWidth) >> 1);
			handle->DrawY = static_cast<int>((height - handle->ImageHeight) >> 1);
		}
	} else {
		if ((flags & 0x40) != 0) {
			x /= 2; // signed, toward zero
			y /= 2;
		}
		if (mirror == 0x20) {
			handle->DrawX = static_cast<int>(width - static_cast<unsigned>(x));
			handle->DrawY = static_cast<int>(height - static_cast<unsigned>(y));
		} else if (mirror == 0x30) {
			handle->DrawX = x;
			handle->DrawY = static_cast<int>(height - static_cast<unsigned>(y));
		} else {
			handle->DrawX = x;
			handle->DrawY = y;
		}
	}
	int drawX = handle->DrawX; // +0x1B4
	int drawY = handle->DrawY; // +0x1B8
	if (drawX < 0 || drawY < 0 || static_cast<unsigned>(drawX) >= width || static_cast<unsigned>(drawY) >= height) {
		return -0x18;
	}
	if (handle->HeaderColorMode == 1 || handle->HeaderColorMode == 4) { // +0x108: two bytes a pixel
		drawX *= 2;
		drawY *= 2;
	}
	handle->DrawWidth = width; // +0x1AC
	handle->DrawOffset = static_cast<int>(static_cast<unsigned>(drawY) * width + static_cast<unsigned>(drawX)); // +0x1BC
	handle->DrawHeight = height; // +0x1B0
	if (buffer != nullptr) {
		handle->DrawBuffer = buffer; // +0x1A8
		handle->Buffer = buffer;     // +0x08
	}
	handle->Flags |= 0x10; // +0x150
	return -1;
}

// gamemd 0x7C3430 VQA::PlayMarker(VQAHandle *, int, int, int) (?)
int VQA::PlayMarker(VQAHandle * handle, int marker, int count, int mode)
{
	int const markers = handle->MarkerCount; // +0x714
	if (marker >= markers || marker < 0) {
		return -0x17;
	}
	// The original also refuses when OptionFlags has bit 1 and there are no
	// markers, which the test above already covers.
	if ((handle->Config.OptionFlags & 1) != 0 && markers == 0) { // +0x84
		return -0x17;
	}
	VQAMarker const & entry = handle->Markers[marker]; // +0x71C
	handle->Marker = marker; // +0x120
	int const result = PlayRange(handle, entry.Start, entry.End, count, mode);
	if (result == -1) {
		handle->Marker = marker;
	}
	return result;
}

// gamemd 0x7C34B0 VQA::PlayRange(VQAHandle *, int, int, int, int) (?)
int VQA::PlayRange(VQAHandle * handle, int start, int end, int count, int mode)
{
	int const frames = handle->Frames; // +0x10
	if (start >= frames || end >= frames || start >= end || mode < 0 || mode >= 3) {
		return -0x17;
	}
	if (count < 0) {
		count = -1;
	}
	if (handle->LoopCount == 0 && mode == 1) { // +0x124
		mode = 2; // nothing plays to queue behind: seek now
	} else if (mode != 2) {
		if ((handle->Flags & 0x80) != 0) { // +0x150
			handle->Unknown13C = start;
			if (mode == 0) {
				handle->Unknown138 = end;
				end = handle->RangeEnd; // +0x12C
			} else {
				handle->Unknown138 = handle->RangeEnd;
				start = handle->RangeStart; // +0x128
			}
		} else {
			handle->Unknown144 = start;
			handle->Unknown140 = end;
		}
	}
	handle->RangeStart = start; // +0x128
	if (mode == 1) {
		handle->QueuedEnd = end;     // +0x130
		handle->QueuedCount = count; // +0x134
		return -1;
	}
	handle->LoopCount = count; // +0x124
	if (mode == 2) {
		handle->RangeEnd = end;  // +0x12C
		handle->StopFrame = end; // +0x11C
		return SeekFrame(handle, start, 0) < 0 ? -0x17 : -1; // 0x7C30D0
	}
	return -1;
}

// gamemd 0x7C35C0 VQA::Reset(VQAHandle *) (?)
int VQA::Reset(VQAHandle * handle)
{
	int const last = handle->HeaderFrames - 1; // +0xEC
	handle->Unknown14 = 0;
	handle->Unknown18 = 0;
	handle->StopFrame = last;  // +0x11C
	handle->RangeEnd = last;   // +0x12C
	handle->Unknown140 = last;
	handle->Unknown7BC &= 0xFFFFF87F;
	handle->Unknown20 = 0;
	handle->Unknown24 = 0;
	handle->Flags = 0;         // +0x150
	handle->LoopCount = 0;     // +0x124
	handle->Marker = -1;       // +0x120
	handle->RangeStart = -1;   // +0x128
	handle->QueuedEnd = -1;    // +0x130
	handle->QueuedCount = -1;  // +0x134
	handle->Unknown13C = -1;
	handle->Unknown138 = -1;
	handle->Unknown144 = -1;
	handle->Unknown28 = -1;
	handle->Unknown2C = 0;
	handle->Unknown7A0 = 0;
	handle->Unknown7A4 = -1;
	handle->Unknown7C4 = 0;
	handle->Unknown38 = 0;
	handle->Unknown710 = -1;
	handle->Unknown708 = -1;
	handle->Unknown70C = -1;
	return -1;
}

// gamemd 0x7C3690 VQA::SetStop(VQAHandle *, int) (?)
int VQA::SetStop(VQAHandle * handle, int frame)
{
	if (frame <= 0 || handle->HeaderFrames < frame) { // +0xEC
		return -1;
	}
	int const old = handle->StopFrame; // +0x11C
	handle->StopFrame = frame & 0xFFFF;
	return old;
}

// gamemd 0x7C3710 VQA::GetBlockInfo(VQAHandle *, int *, int *, int *) (?)
int VQA::GetBlockInfo(VQAHandle * handle, int * blockWidth, int * blockHeight, int * colorMode)
{
	*blockWidth = handle->BlockWidth;       // +0xF2
	*blockHeight = handle->BlockHeight;     // +0xF3
	*colorMode = handle->HeaderColorMode;   // +0x108
	return -1;
}

// gamemd 0x7C3860 VQA::LargestMarkerSpan(VQAHandle const *, int) (?)
int VQA::LargestMarkerSpan(VQAHandle const * handle, int streamEnd)
{
	int largest = 0;
	int const markers = handle->MarkerCount; // +0x714
	int const last = handle->Frames - 1;     // +0x10
	auto const place = [handle](unsigned frame) {
		return static_cast<int>((handle->FrameOffsets[frame] & 0xFFFFFFF) << 1); // +0x764, words to bytes
	};
	for (int i = 0; i < markers; ++i) {
		VQAMarker const & entry = handle->Markers[i]; // +0x71C
		int span;
		if (entry.End != last) {
			span = place(entry.End + 1u) - place(entry.Start);
		} else if (streamEnd > 0) {
			span = streamEnd - place(entry.Start);
		} else {
			span = place(entry.End) - place(entry.Start);
		}
		if (span > largest) {
			largest = span;
		}
	}
	return largest;
}

namespace {

// The timer's ticks as 60ths of a second (the product wraps in 32 bits,
// the division is unsigned).
unsigned Sixtieths(unsigned ticks, unsigned rate)
{
	return static_cast<unsigned>(static_cast<std::uint32_t>(ticks * 60u) / rate);
}

} // namespace

// gamemd 0x7C3910 VQA::SetTime(VQAHandle *, unsigned) (?)
void VQA::SetTime(VQAHandle * handle, unsigned time)
{
	handle->TimeBase = 0; // +0x148
	unsigned const elapsed = Sixtieths(handle->Config.Timer(handle), static_cast<unsigned>(handle->Config.TimerRate)); // +0x50, +0x78
	handle->TimeBase = time - elapsed - handle->TimeBase; // read again after the timer
}

// gamemd 0x7C3950 VQA::AddTime(VQAHandle *, int) (?)
void VQA::AddTime(VQAHandle * handle, int ticks)
{
	handle->TimeBase += static_cast<unsigned>(ticks); // +0x148
}

// gamemd 0x7C3960 VQA::GetTime(VQAHandle *) (?)
unsigned VQA::GetTime(VQAHandle * handle)
{
	unsigned const ticks = handle->Config.Timer(handle); // +0x50
	return Sixtieths(ticks, static_cast<unsigned>(handle->Config.TimerRate)) + handle->TimeBase; // +0x78, +0x148
}

// gamemd 0x7C3990 VQA::GetPlayTime(VQAHandle *) (?)
unsigned VQA::GetPlayTime(VQAHandle * handle)
{
	unsigned const rate = static_cast<unsigned>(handle->Config.TimerRate); // +0x78, read first
	unsigned const ticks = handle->Config.Timer(handle); // +0x50
	return Sixtieths(ticks, rate) + handle->TimeBase; // +0x148
}

// pending 0x7C2590 VQA::Open(const char *, VQAConfig *, VQAHandle * *)
int VQA::Open(char const * name, VQAConfig * config, VQAHandle ** handle)
{
	return Pending::Call<int>(0x7C2590, name, config, handle);
}

// pending 0x7C2C60 VQA::Close(VQAHandle *)
void VQA::Close(VQAHandle * handle)
{
	Pending::Call<void>(0x7C2C60, handle);
}

// pending 0x7C2D00 VQA::Play(VQAHandle *, int, int)
int VQA::Play(VQAHandle * handle, int mode, int unknown)
{
	return Pending::Call<int>(0x7C2D00, handle, mode, unknown);
}

// pending 0x7C30D0 VQA::SeekFrame(VQAHandle *, int, int)
int VQA::SeekFrame(VQAHandle * handle, int frame, int unknown)
{
	return Pending::Call<int>(0x7C30D0, handle, frame, unknown);
}

// gamemd 0x748220 VQA::BuildColorTable(int) (?)
bool VQA::BuildColorTable(int format)
{
	if (ColorTable != nullptr) {
		::operator delete(ColorTable); // 0x7C8B3D
		ColorTable = nullptr;
	}
	ColorTable = static_cast<unsigned short *>(::operator new(0x1FFFC, std::nothrow)); // 0x7C8E17
	if (ColorTable == nullptr) {
		return false;
	}
	int red;
	int green;
	int blue;
	switch (format) { // the jump table at 0x748350
	case 0:
		red = 10, green = 5, blue = 0;
		break;
	case 1:
		red = 11, green = 6, blue = 1;
		break;
	case 2:
		red = 11, green = 6, blue = 0;
		break;
	case 3:
		red = 11, green = 5, blue = 0;
		break;
	default:
		return false; // the table stays allocated, unfilled
	}
	for (unsigned r = 0; r < 32; ++r) {
		for (unsigned g = 0; g < 32; ++g) {
			for (unsigned b = 0; b < 32; ++b) {
				ColorTable[(r << 10) | (g << 5) | b] = static_cast<unsigned short>((r << red) | (g << green) | (b << blue));
			}
		}
	}
	return true;
}

// gamemd 0x748360 VQA::FreeColorTable() (?)
void VQA::FreeColorTable()
{
	if (ColorTable != nullptr) {
		::operator delete(ColorTable); // 0x7C8B3D
		ColorTable = nullptr;
	}
}

// gamemd 0x748380 VQA::TranslateColors(unsigned short *, int) (?)
void VQA::TranslateColors(unsigned short * pixels, int count)
{
	// Deliberate guard: the original reads the table unchecked; without
	// one the pixels are left as they are.
	if (ColorTable == nullptr) {
		return;
	}
	for (int i = 0; i < count; ++i) {
		pixels[i] = ColorTable[pixels[i]];
	}
}
