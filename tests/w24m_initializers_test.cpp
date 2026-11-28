// Wave 24b middle: the static initializers of GameOptionsClass::Instance,
// SessionClass::Instance and the unread number at 0xA8F7F8 (read first
// thing in main, before anything writes them), and the two XMP helpers no
// code calls (the DER length and the dword move). Expected values by hand
// from the disassembly of each initializer (the constructor's values) and
// of 0x5C6230 / 0x5C69C0.
// VERIFIES 0x4E7E20
// VERIFIES 0x4E8030
// VERIFIES 0x538C10
// VERIFIES 0x5C6230
// VERIFIES 0x5C69C0
#include "game/gameoptionsclass.h"
#include "runtime/xmp.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <initializer_list>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

void TestStatics()
{
	GameOptionsClass const & options = GameOptionsClass::Instance;
	Check("GameOptionsClass::Instance: as constructed", options.GameSpeed == 3 && options.Difficulty == 1
		&& options.ScrollRate == 3 && options.AutoScroll && options.DetailLevel == 2 && options.SidebarMode
		&& options.ScreenWidth == -1 && options.ScreenHeight == -1 && options.ShellWidth == 800
		&& options.ShellHeight == 600 && options.SoundVolume == 0.7f && options.MovieVolume == 0.4f
		&& options.SoundLatency == 9 && options.KeyForceMove1 == 0x12 && options.KeyQueueMove1 == 0x51
		&& options.LastUnlockedSovMovie == -1 && options.NetID[0] == '\0');

	SessionClass const & session = SessionClass::Instance;
	Check("SessionClass::Instance: as constructed", session.GameMode == 0 && session.CommProtocol == 2
		&& session.MPGameMode == nullptr && session.Skirmish.GameSpeed == 1 && session.Skirmish.Credits == 10000
		&& session.LAN.UnitCount == 10 && session.WOL.ShortGame && session.Config.AIDifficulty == 1
		&& session.Config.ScenarioIndex == 0 && session.Config.Bases && !session.Config.Crates);

	bool zero = true;
	for (unsigned int word : XMP::Unused_A8F7F8) {
		zero = zero && word == 0;
	}
	Check("0xA8F7F8: zero", zero);
}

void TestEncodeLength()
{
	unsigned char out[8];
	auto bytes = [&](unsigned int length, int count, std::initializer_list<unsigned char> expected) {
		for (unsigned char & b : out) {
			b = 0xAB;
		}
		if (XMP::EncodeLength(out, length) != count) {
			return false;
		}
		int i = 0;
		for (unsigned char b : expected) {
			if (out[i++] != b) {
				return false;
			}
		}
		return out[count] == 0xAB;
	};
	Check("length 0", bytes(0, 1, {0x00}));
	Check("length 0x7F", bytes(0x7F, 1, {0x7F}));
	Check("length 0x80", bytes(0x80, 2, {0x81, 0x80}));
	Check("length 0xFF", bytes(0xFF, 2, {0x81, 0xFF}));
	Check("length 0x100", bytes(0x100, 3, {0x82, 0x01, 0x00}));
	Check("length 0x12345", bytes(0x12345, 4, {0x83, 0x01, 0x23, 0x45}));
	Check("length 0x80000001", bytes(0x80000001u, 5, {0x84, 0x80, 0x00, 0x00, 0x01}));
}

void TestMove()
{
	unsigned int const source[4] = {1, 2, 0xFFFFFFFFu, 4};
	unsigned int dest[5] = {9, 9, 9, 9, 9};
	XMP::Move(dest, source, 3);
	Check("move: three dwords", dest[0] == 1 && dest[1] == 2 && dest[2] == 0xFFFFFFFFu && dest[3] == 9);
	XMP::Move(dest, source + 3, 0);
	Check("move: none", dest[0] == 1);
}

} // namespace

int main()
{
	TestStatics();
	TestEncodeLength();
	TestMove();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
