// Library Delta 3 (Phobos 0.3 and 0.3.0.1), batch b, third part: 0.3's
// drawing fixes (src/library/delta3draw.cpp). Translucent run-length copies
// over the depth buffer blended per channel and rounded, off again with
// [General] FixTransparencyBlitters=no (ConvertClass::SelectRLEBlitter); a
// vehicle drawn through its type's Palette= in the owner's colour
// (UnitClass::DrawObject's convert); the mind-control ring made again over
// a controlled techno after an uncloak; garrison muzzle flashes past the
// tenth read from the art. The laser thickness and XDrawOffset= are checked
// in w20a_laser_test and w18w_animdraw_test. Delta 2 keeps gamemd's ways.
#include "w12n_common.h"
#include "fakes.h"
#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "convert/bytepalette.h"
#include "convert/colorscheme.h"
#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "graphics/rleblitters.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta3.h"
#include "library/library.h"
#include "unittype/unittypeclass.h"
#include <cstdint>
#include <cstdio>
#include <memory>

using namespace W10a;
using namespace W12n;

namespace {

// A surface of which only the pixel size matters.
class FakeSurface : public Surface
{
public:
	explicit FakeSurface(int bytesPerPixel) : BytesPerPixel(bytesPerPixel) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return BytesPerPixel; }
	int BytesPerPixel;
};

void Set565()
{
	Drawing::RedShiftLeft = 11;
	Drawing::RedShiftRight = 3;
	Drawing::GreenShiftLeft = 5;
	Drawing::GreenShiftRight = 2;
	Drawing::BlueShiftLeft = 0;
	Drawing::BlueShiftRight = 3;
	Drawing::HalfbrightMask = 0x7BEF;
	Drawing::QuarterbrightMask = 0x39E7;
}

// One pixel of palette entry 5 copied over `under`, in front of the depth
// buffer.
unsigned short Blit(RLEBlitter * blitter, unsigned short under)
{
	unsigned short out = under;
	unsigned char source[1] = {5};
	unsigned short ring[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
	unsigned char adjust[2] = {0, 0};
	ZBuffer depth{};
	depth.BufferTail = ring + 4;
	depth.BufferSize = sizeof(ring);
	ZBuffer * const saved = ZBuffer::Instance;
	ZBuffer::Instance = &depth;
	blitter->Blit_Copy(&out, source, 1, 0, 0, ring, nullptr, 0, 0, adjust);
	ZBuffer::Instance = saved;
	return out;
}

void TestLucent()
{
	BytePalette const palette{};
	FakeSurface surface(2);
	Set565();
	ConvertClass convert(palette, palette, &surface, 2, true);
	unsigned short * const table = static_cast<unsigned short *>(convert.PaletteData);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	// The depth test (0x3000) with 50 (4), 75 (6) and 25 (2) per cent.
	RLEBlitter * const half = convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3004));
	RLEBlitter * const most = convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3006));
	RLEBlitter * const least = convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3002));
	Check("delta3: copies of its own for the depth-reading 50, 75 and 25 per cent",
		half != nullptr && most != nullptr && least != nullptr && half != convert.RLEBlitters[10]
			&& most != convert.RLEBlitters[9] && least != convert.RLEBlitters[11] && half != most && most != least);
	Check("delta3: the same copy asked again", convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3004)) == half);
	Check("delta3: not without the depth test (0x4)",
		convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x4)) == convert.RLEBlitters[4]);
	Check("delta3: not with the depth written (0x4004)",
		convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x4004)) == convert.RLEBlitters[19]);
	// White over white at 50: the executable's halves lose each channel's
	// low bit (0xF7DE); the mean keeps white.
	table[5] = 0xFFFF;
	CheckIs("50, white over white: the executable's", Blit(convert.RLEBlitters[10], 0xFFFF), 0xF7DE);
	CheckIs("50, white over white: delta3's", Blit(half, 0xFFFF), 0xFFFF);
	// The faintest colour over itself: lost to the masks, kept by the mean.
	table[5] = 0x0821;
	CheckIs("50, (1, 1, 1) over itself: the executable's black", Blit(convert.RLEBlitters[10], 0x0821), 0x0000);
	CheckIs("50, (1, 1, 1) over itself: delta3's", Blit(half, 0x0821), 0x0821);
	// Full red over black: a quarter (75 per cent translucent) 31 / 4 = 7.75
	// rounds to 8, the executable's 7; three quarters 23.25 to 23, the
	// executable's 21.
	table[5] = 0xF800;
	CheckIs("75, red over black: the executable's 7", Blit(convert.RLEBlitters[9], 0x0000), 7 << 11);
	CheckIs("75, red over black: delta3's 8", Blit(most, 0x0000), 8 << 11);
	CheckIs("25, red over black: the executable's 21", Blit(convert.RLEBlitters[11], 0x0000), 21 << 11);
	CheckIs("25, red over black: delta3's 23", Blit(least, 0x0000), 23 << 11);
	// Green and blue alike: 63 and 31 halved with black, 31.5 and 15.5
	// rounded up.
	table[5] = 0x07FF;
	CheckIs("50, cyan over black: delta3's (0, 32, 16)", Blit(half, 0x0000), (32 << 5) | 16);

	CCINIClass ini;
	ini.WriteString("General", "FixTransparencyBlitters", "no");
	Library::Read_General(&ini);
	Check("FixTransparencyBlitters=no: the executable's copy",
		convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3004)) == convert.RLEBlitters[10]);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("delta2: the executable's copies", convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3004))
			== convert.RLEBlitters[10]
		&& convert.SelectRLEBlitter(static_cast<BlitterFlags>(0x3006)) == convert.RLEBlitters[9]);

	// An 8-bit convert keeps its own entries.
	FakeSurface bytes(1);
	ConvertClass small(palette, palette, &bytes, 1, true);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3, 8-bit: the executable's entry", small.SelectRLEBlitter(static_cast<BlitterFlags>(0x3004))
		== small.RLEBlitters[10]);
	Library::Clear();
}

LightConvertClass * Token(unsigned id)
{
	return reinterpret_cast<LightConvertClass *>(static_cast<std::uintptr_t>(id));
}

void TestPalette(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ColorSchemeIndex = 1;
	UnitTypeClass & type = *new UnitTypeClass("D3DTANK"); // kept
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = house.get();
	ColorScheme * const plain = new ColorScheme();
	ColorScheme * const own = new ColorScheme();
	plain->LightConvert = Token(0x10);
	own->LightConvert = Token(0x20);
	DynamicVectorClass<ColorScheme *> palette;
	palette.AddItem(plain);
	palette.AddItem(own);
	LightConvertClass * const stock = Token(0x30);
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Check("delta3, no Palette=: the scheme's", Library::Delta3::Unit_Convert(&unit, stock) == stock);
	type.Palette = &palette;
	Check("delta3, Palette=: its scheme at the owner's colour", Library::Delta3::Unit_Convert(&unit, stock) == Token(0x20));
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Check("delta2, Palette=: the scheme's", Library::Delta3::Unit_Convert(&unit, stock) == stock);
	Library::Clear();
	type.Palette = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
	plain->LightConvert = nullptr;
	own->LightConvert = nullptr;
	delete own;
	delete plain;
}

void TestRing(World & world)
{
	world.Reset();
	HouseTypeClass & country = *new HouseTypeClass; // kept
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	UnitTypeClass & type = *new UnitTypeClass("D3DMIND"); // kept
	AnimTypeClass & ringType = *new AnimTypeClass("D3DRING"); // kept
	FakeUnit controller;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = house.get();
	Place(unit, Centre(5, 5));
	CoordStruct const at = unit.Location;
	for (Library::Id const id : {Library::Id::Delta3, Library::Id::Delta2}) {
		bool const delta3 = id == Library::Id::Delta3;
		Library::Clear();
		Library::Select(id);
		unit.MindControlledBy = &controller;
		AnimClass * const first = new AnimClass(&ringType, at, 0, 1, 0x600u, 0, false);
		Library::Delta3::Note_Ring(&unit, first, 300, false);
		delete first; // gone with the cloak
		unit.MindControlRingAnim = nullptr;
		Library::Delta3::Restore_Ring(&unit);
		AnimClass * const again = unit.MindControlRingAnim;
		if (!delta3) {
			Check("delta2: no ring after the uncloak", again == nullptr);
			delete again;
			unit.MindControlRingAnim = nullptr;
			continue;
		}
		Check("delta3: the ring again, its type, over the techno",
			again != nullptr && again->Type == &ringType && again->OwnerObject == &unit);
		Library::Delta3::Restore_Ring(&unit);
		Check("delta3: one ring", unit.MindControlRingAnim == again);
		delete again;
		unit.MindControlRingAnim = nullptr;
		unit.MindControlledBy = nullptr;
		Library::Delta3::Restore_Ring(&unit);
		Check("delta3: none once free", unit.MindControlRingAnim == nullptr);
		unit.MindControlledBy = &controller;
		Library::Delta3::Forget_Ring(&unit);
		Library::Delta3::Restore_Ring(&unit);
		Check("delta3: none once forgotten (released)", unit.MindControlRingAnim == nullptr);
	}
	Library::Clear();
	unit.MindControlledBy = nullptr;
	unit.Type = nullptr;
	unit.Owner = nullptr;
}

void TestMuzzle()
{
	static BuildingTypeClass type;
	type.MaxNumberOccupants = 12;
	type.MuzzleFlash[3] = Point2D{5, 6};
	CCINIClass art;
	art.WriteString("D3DGARR", "MuzzleFlash10", "40,-20");
	art.WriteString("D3DGARR", "MuzzleFlash12", "1,1"); // past MaxNumberOccupants
	Library::Clear();
	Library::Select(Library::Id::Delta3);
	Library::Delta3::Read_Muzzle_Flashes(&type, &art, "D3DGARR");
	Point2D const * const ten = Library::Delta3::Muzzle_Flash(&type, 10);
	Point2D const * const eleven = Library::Delta3::Muzzle_Flash(&type, 11);
	Point2D const * const twelve = Library::Delta3::Muzzle_Flash(&type, 12);
	Check("delta3: MuzzleFlash10 read", ten->X == 40 && ten->Y == -20);
	Check("delta3: MuzzleFlash11 not given, the corner", eleven->X == 0 && eleven->Y == 0);
	Check("delta3: past MaxNumberOccupants, the corner", twelve->X == 0 && twelve->Y == 0);
	Check("delta3: the first ten the type's own", Library::Delta3::Muzzle_Flash(&type, 3) == &type.MuzzleFlash[3]);
	Library::Clear();
	Library::Select(Library::Id::Delta2);
	Library::Delta3::Read_Muzzle_Flashes(&type, &art, "D3DGARR");
	Check("delta2: the type's own", Library::Delta3::Muzzle_Flash(&type, 3) == &type.MuzzleFlash[3]);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestLucent();
	TestPalette(world);
	TestRing(world);
	TestMuzzle();
	Library::Clear();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
