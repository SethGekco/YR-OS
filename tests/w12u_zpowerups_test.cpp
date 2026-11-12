// The rules' [Powerups] reader and the depth buffer's scroll and rectangle
// clear (wave 12b, upper range).
// VERIFIES 0x673E80
// VERIFIES 0x7BCB50
// VERIFIES 0x7BCFB0
//
// Expected values by hand from the disassembly. The depth buffer is 8 x 4
// words (a ring of 64 bytes); its words are read straight from the ring
// (BufferHead), which is the surface's memory. ZBuffer::Blitter's quirk
// (an odd last word written only after a dword pair) is avoided by the
// counts chosen, except where named.
#include "w10a_world.h"

#include "animtype/animtypeclass.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "ini/cciniclass.h"
#include "rules/powerups.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>

using namespace W10a;

namespace {

// --- RulesClass::Read_Powerups ---

void TestPowerups()
{
	RulesClass & rules = *RulesClass::Instance;
	static AnimTypeClass sparks;
	static AnimTypeClass money;
	std::strcpy(sparks.ID, "SPARKS");
	std::strcpy(money.ID, "DOLLAR");
	AnimTypeClass * items[2] = {&sparks, &money};
	AnimTypeClass ** const oldItems = AnimTypeClass::ArrayItems;
	int const oldCount = AnimTypeClass::ArrayCount;
	AnimTypeClass::ArrayItems = items;
	AnimTypeClass::ArrayCount = 2;
	int savedWeights[Powerups::Count];
	int savedAnims[Powerups::Count];
	std::memcpy(savedWeights, Powerups::Weights, sizeof savedWeights);
	std::memcpy(savedAnims, Powerups::Anims, sizeof savedAnims);

	Check("powerups: the names", std::strcmp(Powerups::Effects[0], "Money") == 0
		&& std::strcmp(Powerups::Effects[12], "ICBM") == 0 && std::strcmp(Powerups::Effects[18], "Pod") == 0);
	Check("powerups: the weights as built", Powerups::Weights[0] == 50 && Powerups::Weights[1] == 20
		&& Powerups::Weights[9] == 10 && Powerups::Weights[13] == 3 && Powerups::Weights[18] == 1);
	Check("powerups: no animations as built", Powerups::Anims[0] == -1 && Powerups::Anims[18] == -1);

	CCINIClass none;
	Check("powerups: no section, false", !rules.Read_Powerups(&none));

	Powerups::Naval[1] = true;
	Powerups::Naval[3] = true;
	Powerups::Arguments[4] = 9.0;
	CCINIClass ini;
	ini.WriteString("Powerups", "Money", " 40 , DOLLAR , yes , 2000 ");
	ini.WriteString("Powerups", "Unit", "15,sparks,no,25%");
	ini.WriteString("Powerups", "Cloak", "7,NONE,maybe");
	ini.WriteString("Powerups", "Speed", "3");
	Check("powerups: true", rules.Read_Powerups(&ini));
	Check("powerups: money read, trimmed", Powerups::Weights[0] == 40 && Powerups::Anims[0] == 1 && Powerups::Naval[0]
		&& Powerups::Arguments[0] == 2000.0);
	Check("powerups: unit: the animation by name, naval cleared, a percentage", Powerups::Weights[1] == 15
		&& Powerups::Anims[1] == 0 && !Powerups::Naval[1] && Powerups::Arguments[1] == 25.0 * 0.01);
	Check("powerups: cloak: NONE is no animation, another word leaves naval, no argument", Powerups::Weights[3] == 7
		&& Powerups::Anims[3] == -1 && Powerups::Naval[3] && Powerups::Arguments[3] == 0.0);
	Check("powerups: speed: the weight alone", Powerups::Weights[10] == 3 && Powerups::Anims[10] == -1);
	// A missing key reads the default "0,NONE": the weight 0, no
	// animation; the rest left.
	Check("powerups: explosion missing: 0,NONE", Powerups::Weights[4] == 0 && Powerups::Anims[4] == -1
		&& Powerups::Arguments[4] == 9.0);
	Check("powerups: pod missing: 0", Powerups::Weights[18] == 0);

	std::memcpy(Powerups::Weights, savedWeights, sizeof savedWeights);
	std::memcpy(Powerups::Anims, savedAnims, sizeof savedAnims);
	for (int i = 0; i < Powerups::Count; ++i) {
		Powerups::Naval[i] = false;
		Powerups::Arguments[i] = 0.0;
	}
	AnimTypeClass::ArrayItems = oldItems;
	AnimTypeClass::ArrayCount = oldCount;
}

// --- ZBuffer::BlitAt / BlitRect ---

unsigned short WordAt(ZBuffer & buffer, int index)
{
	return static_cast<unsigned short *>(buffer.BufferHead)[index];
}

// Whether the ring's 32 words are `value` exactly at `marked` and 0
// elsewhere.
bool Marked(ZBuffer & buffer, std::initializer_list<int> marked, unsigned short value)
{
	for (int i = 0; i < 32; ++i) {
		bool expected = false;
		for (int m : marked) {
			expected = expected || m == i;
		}
		if (WordAt(buffer, i) != (expected ? value : 0)) {
			return false;
		}
	}
	return true;
}

void TestBlitRect()
{
	ZBuffer buffer(RectangleStruct{0, 0, 8, 4});
	buffer.Fill(0);
	buffer.BlitRect(RectangleStruct{2, 1, 3, 2});
	Check("blit rect: rows 1 and 2, columns 2 to 4, the farthest depth",
		Marked(buffer, {10, 11, 12, 18, 19, 20}, 0xFFFF));
	// The ring started two words before its end: the first row wraps.
	buffer.Fill(0);
	buffer.BufferOffset = 60;
	buffer.BlitRect(RectangleStruct{0, 0, 4, 1});
	Check("blit rect: a row across the ring's end", Marked(buffer, {30, 31, 0, 1}, 0xFFFF));
	// The second row starts past the end: wrapped back to the start.
	buffer.Fill(0);
	buffer.BufferOffset = 52;
	buffer.BlitRect(RectangleStruct{0, 0, 2, 2});
	Check("blit rect: the next row wrapped", Marked(buffer, {26, 27, 2, 3}, 0xFFFF));
	// One word alone (no pair) is not written: the fill's quirk.
	buffer.Fill(0);
	buffer.BufferOffset = 0;
	buffer.BlitRect(RectangleStruct{0, 0, 1, 1});
	Check("blit rect: a single aligned word is lost", Marked(buffer, {}, 0xFFFF));
	buffer.ReleaseSurface();
}

void TestBlitAt()
{
	ZBuffer buffer(RectangleStruct{0, 0, 8, 4});
	// Too far: the whole surface, Unknown24 back to 0x8000.
	buffer.Fill(0);
	buffer.Unknown24 = 5;
	buffer.BlitAt(9, 0, 0x12345);
	Check("blit at: too far, all filled", WordAt(buffer, 0) == 0x2345 && WordAt(buffer, 31) == 0x2345
		&& buffer.Unknown24 == 0x8000 && buffer.BufferOffset == 0);
	buffer.Fill(0);
	buffer.BlitAt(0, -5, 0x77);
	Check("blit at: too far up, all filled", WordAt(buffer, 17) == 0x77 && buffer.Unknown24 == 0x8000);

	// Two columns right: they come in at the old start column (0).
	buffer.Fill(0);
	buffer.Unknown24 = 0x8000;
	buffer.BlitAt(2, 0, 0x55);
	Check("blit at: two columns right", buffer.BufferOffset == 4
		&& Marked(buffer, {0, 1, 8, 9, 16, 17, 24, 25}, 0x55) && buffer.Unknown24 == 0x8000);
	// Then a row down: the eight words after the start.
	buffer.Fill(0);
	buffer.BlitAt(0, 1, 0x66);
	Check("blit at: a row down", buffer.BufferOffset == 20 && Marked(buffer, {2, 3, 4, 5, 6, 7, 8, 9}, 0x66)
		&& buffer.Unknown24 == 0x8000 - 1);

	// Three columns left from the start: the ring's start goes back to
	// the end, the columns 5 to 7 fill.
	ZBuffer left(RectangleStruct{0, 0, 8, 4});
	left.Fill(0);
	left.BlitAt(-3, 0, 0x44);
	Check("blit at: three columns left", left.BufferOffset == 58
		&& Marked(left, {5, 6, 7, 13, 14, 15, 21, 22, 23, 29, 30, 31}, 0x44));
	left.ReleaseSurface();

	// A row up from the start: the last row of the ring.
	ZBuffer up(RectangleStruct{0, 0, 8, 4});
	up.Fill(0);
	up.Unknown24 = 0x8000;
	up.BlitAt(0, -1, 0x33);
	Check("blit at: a row up", up.BufferOffset == 48 && Marked(up, {24, 25, 26, 27, 28, 29, 30, 31}, 0x33)
		&& up.Unknown24 == 0x8001);
	up.ReleaseSurface();

	// Two rows down from the third row: past the ring's end, the rest
	// of the ring and its start.
	buffer.Fill(0);
	buffer.BufferOffset = 32;
	buffer.BlitAt(0, 3, 0x22);
	Check("blit at: rows down across the end", buffer.BufferOffset == 16
		&& Marked(buffer, {16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 0, 1, 2, 3, 4, 5, 6, 7}, 0x22));
	buffer.ReleaseSurface();
}

} // namespace

int main()
{
	static World world;
	TestPowerups();
	TestBlitRect();
	TestBlitAt();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
