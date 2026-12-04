// VERIFIES 0x539EA0 (LightningStorm::Set_Active)
// VERIFIES 0x53A0B0 (LightningStorm::Stop_Now)
// VERIFIES 0x53B3F0 (PsyDom::Empty)
// VERIFIES 0x53BAF0 (ChronoScreenEffect::Take_Snapshot)
// VERIFIES 0x53BB80 (ChronoScreenEffect::Free_Snapshot)
// VERIFIES 0x53D9F0 (IonBlastClass::Init_Pixel_Offsets)
//
// The superweapon effects' code found between the functions (wave 25b,
// middle range), on the wave 10a world. Expected values by hand from the
// disassembly. The light (ScenarioClass::UpdateLighting, 0x53C280) runs
// for real and is seen by the scenario's AmbientTarget. The snapshot is a
// DSurface made through a fake DirectDraw object (as in
// w12a_chronoscreen_test.cpp); the ring points come from RingOffset
// (0x53D8E0, verified in w16m_ionblast_test.cpp), the table checked against
// it and against hand-worked entries.
#include "w10a_world.h"

#include "graphics/surface.h"
#include "ionblast/ionblastclass.h"
#include "platform/ddraw.h"
#include "scenario/scenarioclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/psydom.h"

#include <string>
#include <vector>

using namespace W10a;

namespace {

int deleted = 0;
std::string order;

// A surface that notes the size questions and the copy it is asked for.
struct Picture : Surface
{
	Picture(int width, int height) : Surface(width, height) {}
	~Picture() override { ++deleted; }
	int GetWidth() const override
	{
		order += 'W';
		return Surface::GetWidth();
	}
	int GetHeight() const override
	{
		order += 'H';
		return Surface::GetHeight();
	}
	void * Lock(int, int) override { return Pixels.empty() ? nullptr : Pixels.data(); }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return Surface::GetWidth() * 2; }
	std::vector<unsigned short> Pixels;
};

// A DirectDraw surface whose pixels are kept (16 bits).
struct Video : Platform::IDirectDrawSurface
{
	Video(Platform::DDSurfaceDesc const & asked)
		: Width(asked.Width), Height(asked.Height), Caps(asked.Caps), Pixels(asked.Width * asked.Height, 0x5555)
	{
	}
	unsigned Release() override { return static_cast<unsigned>(++Releases); }
	int Blt(Platform::DDRect *, Platform::IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override
	{
		return Platform::DD_OK;
	}
	int GetBltStatus(unsigned) override { return Platform::DD_OK; }
	int GetSurfaceDesc(Platform::DDSurfaceDesc * desc) override
	{
		Describe(*desc);
		return Platform::DD_OK;
	}
	int IsLost() override { return Platform::DD_OK; }
	int Lock(Platform::DDRect *, Platform::DDSurfaceDesc * desc, unsigned, void *) override
	{
		Describe(*desc);
		desc->Surface = Pixels.data();
		return Platform::DD_OK;
	}
	int Restore() override { return Platform::DD_OK; }
	int SetClipper(Platform::IDirectDrawClipper *) override { return Platform::DD_OK; }
	int Unlock(void *) override { return Platform::DD_OK; }
	void Describe(Platform::DDSurfaceDesc & desc) const
	{
		desc.Width = Width;
		desc.Height = Height;
		desc.Pitch = static_cast<int>(Width * 2);
		desc.PixelFormat.RGBBitCount = 16;
		desc.Caps = Caps;
	}
	unsigned Width;
	unsigned Height;
	unsigned Caps;
	std::vector<unsigned short> Pixels;
	int Releases = 0;
};

struct Draw : Platform::IDirectDraw
{
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void *) override
	{
		Asked.push_back(*desc);
		Made.push_back(new Video(*desc));
		*surface = Made.back();
		return Platform::DD_OK;
	}
	std::vector<Platform::DDSurfaceDesc> Asked;
	std::vector<Video *> Made;
};

void TestStorm(World & world)
{
	LightningStorm::Set_Active(true);
	Check("set active: on", LightningStorm::Active);
	LightningStorm::Set_Active(false);
	Check("set active: off", !LightningStorm::Active);

	// Nothing runs: nothing changes, not even the light.
	CellStruct const somewhere{12, 34};
	HouseClass * const owner = reinterpret_cast<HouseClass *>(&world);
	LightningStorm::Coords = somewhere;
	LightningStorm::Owner = owner;
	world.Scenario.AmbientOriginal = 7;
	world.Scenario.AmbientTarget = 99;
	LightningStorm::Stop_Now();
	Check("stop now, no storm: nothing", LightningStorm::Coords == somewhere && LightningStorm::Owner == owner
		&& world.Scenario.AmbientTarget == 99);

	// A running storm stops at once; the light goes back to the original
	// ambient (nothing else is running). The deferment and the request
	// stay.
	LightningStorm::Active = true;
	LightningStorm::Deferment = 5;
	LightningStorm::TimeToEnd = true;
	LightningStorm::Stop_Now();
	Check("stop now: off, no owner, the zero cell", !LightningStorm::Active && LightningStorm::Owner == nullptr
		&& LightningStorm::Coords == CellStruct{0, 0});
	Check("stop now: the light", world.Scenario.AmbientTarget == 7);
	Check("stop now: deferment and request kept", LightningStorm::Deferment == 5 && LightningStorm::TimeToEnd);
	LightningStorm::Deferment = 0;
	LightningStorm::TimeToEnd = false;

	unsigned const status = PsyDom::Status;
	PsyDom::Empty();
	Check("psydom empty: nothing", PsyDom::Status == status);
}

void TestSnapshot()
{
	static Draw draw;
	Platform::DirectDraw = &draw;
	DSurface::IsFocused = true;
	Picture composite(30, 20);
	composite.Pixels.resize(30 * 20);
	for (std::size_t i = 0; i < composite.Pixels.size(); ++i) {
		composite.Pixels[i] = static_cast<unsigned short>(i * 13 + 1);
	}
	DSurface::Composite = &composite;

	ChronoScreenEffect::Snapshot = new Picture(1, 1);
	ChronoScreenEffect::TwistAngle = 1.5f;
	ChronoScreenEffect::TwistSpeed = 0.25f;
	ChronoScreenEffect::Duration = 44;
	ChronoScreenEffect::Status = 0;
	deleted = 0;
	order.clear();
	ChronoScreenEffect::Take_Snapshot();
	Check("take snapshot: the old one deleted", deleted == 1);
	Check("take snapshot: a surface of the composite's size, height asked first, in system memory",
		draw.Asked.size() == 1 && draw.Asked[0].Width == 30 && draw.Asked[0].Height == 20
		&& draw.Asked[0].Caps == Platform::DDSCAPS_SYSTEMMEMORY && order == "HW");
	auto * const snapshot = dynamic_cast<DSurface *>(ChronoScreenEffect::Snapshot);
	Check("take snapshot: that surface, the composite copied", snapshot != nullptr
		&& snapshot->VideoSurfacePtr == draw.Made[0] && draw.Made[0]->Pixels == composite.Pixels);
	Check("take snapshot: the twist from 0", ChronoScreenEffect::TwistAngle == 0.0f
		&& ChronoScreenEffect::TwistSpeed == 0.0f);
	Check("take snapshot: duration and status untouched", ChronoScreenEffect::Duration == 44
		&& ChronoScreenEffect::Status == 0);

	ChronoScreenEffect::Free_Snapshot();
	Check("free snapshot: deleted and forgotten", ChronoScreenEffect::Snapshot == nullptr && draw.Made[0]->Releases == 1);
	ChronoScreenEffect::Free_Snapshot();
	Check("free snapshot: none, nothing", ChronoScreenEffect::Snapshot == nullptr);

	// Without an old snapshot: nothing deleted, one made.
	deleted = 0;
	ChronoScreenEffect::Take_Snapshot();
	Check("take snapshot, none before: one made", deleted == 0 && draw.Asked.size() == 2
		&& ChronoScreenEffect::Snapshot != nullptr);
	ChronoScreenEffect::Free_Snapshot();
	ChronoScreenEffect::Duration = 0;
	DSurface::Composite = nullptr;
	Platform::DirectDraw = nullptr;
}

void TestPixelOffsets()
{
	IonBlastClass::PixelOffsets[0] = 77;
	IonBlastClass::Init_Pixel_Offsets(640);
	Check("pixel offsets: the pitch and entry 0", IonBlastClass::PixelOffsetsPitch == 640
		&& IonBlastClass::PixelOffsets[0] == 0);
	// By hand: ring 1 starts at (1, -1) and goes down the right side.
	Check("pixel offsets: the first ring", IonBlastClass::PixelOffsets[1] == -640 + 1
		&& IonBlastClass::PixelOffsets[2] == 1 && IonBlastClass::PixelOffsets[3] == 640 + 1);
	bool all = true;
	for (int number = 1; number < 289; ++number) {
		Point2D point;
		IonBlastClass::RingOffset(&point, number);
		all = all && IonBlastClass::PixelOffsets[number] == point.Y * 640 + point.X;
	}
	Check("pixel offsets: every ring point", all);
	IonBlastClass::Init_Pixel_Offsets(-3);
	Point2D last;
	IonBlastClass::RingOffset(&last, 288);
	Check("pixel offsets: another pitch, worked out anew", IonBlastClass::PixelOffsetsPitch == -3
		&& IonBlastClass::PixelOffsets[288] == last.Y * -3 + last.X);
	IonBlastClass::PixelOffsetsPitch = 0;
}

} // namespace

int main()
{
	static World world;
	TestStorm(world);
	TestSnapshot();
	TestPixelOffsets();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
