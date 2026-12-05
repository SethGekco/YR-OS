// The VQA library's small queries no caller reaches (wave 26, w26b14),
// on a handle made here: the marker count (the LINH word), the cache's
// frames and marker forgotten (-1 each, -1 answered), the two version
// texts, the picture's size (the CLIP chunk's two words when the first is
// not 0, else Width and Height; -1), the key frames counted (bit
// 0x40000000 of each of Frames offsets, other bits ignored) and the
// header's place (X, Y; -1). Expected values by hand from the
// disassembly.
// VERIFIES 0x7C35B0
// VERIFIES 0x7C3670
// VERIFIES 0x7C36C0
// VERIFIES 0x7C36D0
// VERIFIES 0x7C3740
// VERIFIES 0x7C3820
// VERIFIES 0x7C3840
#include "movie/vqalibrary.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	auto handle = std::make_unique<VQAHandle>();
	VQAHandle & h = *handle;

	h.MarkerCount = 0xFFFE;
	Check("marker count: the word zero-extended", VQA::GetMarkerCount(&h) == 0xFFFE);

	h.Unknown708 = 3;
	h.Unknown70C = 9;
	h.Unknown710 = 2;
	h.CacheFill = 77;
	Check("cache forgotten: -1", VQA::ForgetCache(&h) == -1);
	Check("cache forgotten: the frames and the marker -1",
		h.Unknown708 == -1 && h.Unknown70C == -1 && h.Unknown710 == -1 && h.CacheFill == 77);

	Check("version", std::strcmp(VQA::Version(), "5.0") == 0);
	Check("version text", std::strcmp(VQA::VersionText(), "VQA playback 5.0 (Oct 30 2001 17:30:47)") == 0);

	h.Width = 640;
	h.Height = 400;
	int width = 0;
	int height = 0;
	Check("size, no clip: -1", VQA::GetImageSize(&h, &width, &height) == -1);
	Check("size, no clip: Width and Height", width == 640 && height == 400);
	unsigned const clip[2] = {0x12345u, 200u};
	std::memcpy(h.ClipData, clip, sizeof clip);
	width = height = 0;
	Check("size, clipped: -1", VQA::GetImageSize(&h, &width, &height) == -1);
	Check("size, clipped: the CLIP words", width == 0x12345 && height == 200);
	// The first word 0: Width and Height even with a second word.
	unsigned const half[2] = {0u, 99u};
	std::memcpy(h.ClipData, half, sizeof half);
	Check("size, first word 0: Width and Height", VQA::GetImageSize(&h, &width, &height) == -1
		&& width == 640 && height == 400);

	unsigned offsets[5] = {0x40000000u, 0x00000010u, 0xC0000020u, 0x3FFFFFFFu, 0x40000001u};
	h.FrameOffsets = offsets;
	h.Frames = 5;
	Check("key frames: three of five", VQA::GetKeyFrameCount(&h) == 3);
	h.Frames = 2;
	Check("key frames: only Frames read", VQA::GetKeyFrameCount(&h) == 1);
	h.Frames = 0;
	Check("key frames: none", VQA::GetKeyFrameCount(&h) == 0);
	h.Frames = -3;
	Check("key frames: a negative count reads nothing", VQA::GetKeyFrameCount(&h) == 0);
	h.FrameOffsets = nullptr;

	h.X = 0xFFFF;
	h.Y = 17;
	int x = 0;
	int y = 0;
	Check("position: -1", VQA::GetPosition(&h, &x, &y) == -1);
	Check("position: the words zero-extended", x == 0xFFFF && y == 17);

	if (failures == 0) {
		std::printf("w26b14_vqa: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
