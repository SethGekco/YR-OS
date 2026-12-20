// InfantryClass::DrawFrame (0x518D80) and DrawIt (slot 69, 0x518F90)
// (wave 20b, lower range), run by their qualified names on the wave 10a
// world. Expected values by hand from the disassembly: a frame is
// StartFrame + stage % CountFrames + eighth x FacingMultiplier, the eighth
// read by hand from the table at 0x7EAEFC (index ((raw >> 10) + 1) >> 1);
// the brightness is the cell's Intensity_Normal (300 here), less 500
// under DrawDarkenIfInAir, or plus height / 208 x the ambient level when
// raised, plus ExtraInfantryLight (20); the shadow's rise is AdjustForZ
// at a height factor of 1/16 (int(h / 16 + 0.5)); the berzerk tint is the
// [ColorAdd] packing worked by hand for (1, 1, 2). Slot 323 (Draw_A_SHP)
// is a recorder. The CC_Draw_Shape draws (the shadows) go through the
// converted CC_Draw_Shape onto a byte surface with recorder blitters;
// each frame of the test shapes is one pixel at its own place in the
// shape's data, so a run's source names the shape and frame and its
// destination the point (their depths are not seen: there is no depth
// buffer). POD.SHP and INFSHDW.SHP are found in the mix cache, seeded
// with the test shapes under their names' CRCs.
// VERIFIES 0x518D80
// VERIFIES 0x518F90
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "convert/convertclass.h"
#include "drawing/drawing.h"
#include "game/initialvalues.h"
#include "graphics/blitters.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/delta4.h"
#include "library/library.h"
#include "mix/mixfileclass.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "tube/tubeclass.h"
#include "ui/shapebuttonclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

constexpr int Side = 128;
constexpr int Frames = 8;
constexpr int PixelBase = 0x100;

ClassID const JumpjetClass{0x92612C46u, 0xF71F, 0x11D1, {0xAC, 0x9F, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
ClassID const DropPodClass{0x4A582745u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};
ClassID const OtherClass{0x51C8B0u, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}};

// A shape of 8 one-pixel frames, each frame's pixel at its own offset.
struct TestShape
{
	TestShape()
	{
		SHPStruct * const shape = Shape();
		shape->Type = 0;
		shape->Width = 1;
		shape->Height = 1;
		shape->Frames = Frames;
		for (int i = 0; i < Frames; ++i) {
			SHPFrame * const frame = SHPStruct::FrameHeader(shape, i);
			frame->Left = 0;
			frame->Top = 0;
			frame->Width = 1;
			frame->Height = 1;
			frame->Flags = 0;
			frame->Offset = PixelBase + i;
			Bytes[PixelBase + i] = static_cast<unsigned char>(i + 1);
		}
	}
	SHPStruct * Shape() { return reinterpret_cast<SHPStruct *>(Bytes); }
	alignas(8) unsigned char Bytes[PixelBase + Frames] = {};
};

TestShape shadowShape; // INFSHDW.SHP
TestShape podShape;    // POD.SHP
TestShape bodyShape;   // the soldier's image (only its address is seen)
BSurface * screen = nullptr;

// One blitted run: the shape (0 INFSHDW, 1 POD), frame, point,
// brightness and tint (0 through the untinted slots).
struct Blit
{
	int Shape;
	int Frame;
	int X;
	int Y;
	int Brightness;
	int Tint;
};

std::vector<Blit> blits;

struct Recorder final : Blitter
{
	void Note(void * dst, unsigned char * src, int alvl, int tint)
	{
		unsigned char * const base = static_cast<unsigned char *>(screen->Buffer.Block);
		int const at = static_cast<int>(static_cast<unsigned char *>(dst) - base);
		int shape = 0;
		int frame = static_cast<int>(src - shadowShape.Bytes) - PixelBase;
		if (frame < 0 || frame >= Frames) {
			shape = 1;
			frame = static_cast<int>(src - podShape.Bytes) - PixelBase;
		}
		blits.push_back(Blit{shape, frame, at % Side, at / Side, alvl, tint});
	}
	void Blit_Copy(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int) override
	{
		Note(dst, src, alvl, 0);
	}
	void Blit_Copy_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl, int,
		unsigned short tint) override
	{
		Note(dst, src, alvl, tint);
	}
	void Blit_Move(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl) override
	{
		Note(dst, src, alvl, 0);
	}
	void Blit_Move_Tinted(void * dst, unsigned char * src, int, int, unsigned short *, unsigned short *, int alvl,
		unsigned short tint) override
	{
		Note(dst, src, alvl, tint);
	}
};

struct Palette
{
	explicit Palette(Blitter * blitter) : Convert(BytePalette{}, BytePalette{}, &Screen, 1, true)
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = blitter;
		}
		for (RLEBlitter *& entry : Convert.RLEBlitters) {
			entry = nullptr;
		}
	}
	~Palette()
	{
		for (Blitter *& entry : Convert.Blitters) {
			entry = nullptr;
		}
	}
	BSurface Screen{1, 1, 1, nullptr};
	ConvertClass Convert;
};

// One call of slot 323.
struct Shp
{
	SHPStruct * Shape;
	int Frame;
	Point2D Where;
	RectangleStruct Bounds;
	int Unknown5;
	int Unknown6;
	int ZAdjust;
	int ZGradient;
	bool ZWrite;
	int Brightness;
	int Tint;
	SHPStruct * ZShape;
	int ZFrame;
	int ZX;
	int ZY;
	unsigned Remove;
};

// A soldier whose image, visibility to the player and disguise the test
// sets; slot 323 records its draws.
struct Soldier : FakeInfantry
{
	SHPStruct * GetImage() const override
	{
		++ImageAsks;
		return Image;
	}
	bool IsClearlyVisibleTo(HouseClass * house) const override
	{
		VisibleAskedOf = house;
		return Visible;
	}
	ObjectTypeClass * GetDisguise(bool againstAllies) const override
	{
		DisguiseAsked = againstAllies ? 1 : 0;
		return Disguise;
	}
	// Slot 26: Visual when set (5: hidden), else TechnoClass's.
	int VisualCharacter(short specificOwner, HouseClass * whoIsAsking) const override
	{
		return Visual >= 0 ? Visual : FakeInfantry::VisualCharacter(specificOwner, whoIsAsking);
	}
	int Visual = -1;
	void Draw_A_SHP(SHPStruct * shape, int frame, Point2D const * location, RectangleStruct const * bounds,
		int unknown5, int unknown6, int zAdjust, int zGradient, bool zWrite, int brightness, int tint,
		SHPStruct * zShape, int zFrame, int zOffsetX, int zOffsetY, unsigned removeFlags) override
	{
		Draws.push_back(Shp{shape, frame, *location, *bounds, unknown5, unknown6, zAdjust, zGradient, zWrite,
			brightness, tint, zShape, zFrame, zOffsetX, zOffsetY, removeFlags});
	}
	SHPStruct * Image = nullptr;
	bool Visible = true;
	ObjectTypeClass * Disguise = nullptr;
	mutable int ImageAsks = 0;
	mutable HouseClass * VisibleAskedOf = nullptr;
	mutable int DisguiseAsked = -1;
	std::vector<Shp> Draws;
};

// A locomotor whose class id, shadow point and drawing frame the test
// sets; Drawing_Code counts.
struct Legs : FakeLocomotion
{
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override
	{
		*id = Class;
		return 0;
	}
	Point2D OPENYR_SYSTEM_CALL Shadow_Point() override { return ShadowAt; }
	// Heading for the soldier's own cell (FootClass::GetDestination, under
	// slot 112, asks it).
	CoordStruct OPENYR_SYSTEM_CALL Head_To_Coord() override { return Centre(5, 5); }
	int OPENYR_SYSTEM_CALL Drawing_Code() override
	{
		++Codes;
		return Code;
	}
	ClassID Class = OtherClass;
	Point2D ShadowAt{5, 7};
	int Code = 3;
	int Codes = 0;
};

bool SameRect(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

HouseClass * player = nullptr;
InfantryTypeClass * art = nullptr;  // the soldiers' type
InfantryTypeClass * mask = nullptr; // a disguise
SubSequenceStruct & Part(InfantryTypeClass * type, Sequence sequence)
{
	return type->Sequence->Sequences[static_cast<int>(sequence)];
}

void ResetArt()
{
	Part(art, Sequence::Ready) = SubSequenceStruct{};
	Part(art, Sequence::Ready).StartFrame = 100;
	Part(art, Sequence::Ready).CountFrames = 6;
	Part(art, Sequence::Tread).StartFrame = 200;
	Part(art, Sequence::Tread).CountFrames = 4;
	Part(art, Sequence::Tread).FacingMultiplier = 10;
	Part(mask, Sequence::Ready).StartFrame = 500;
	Part(mask, Sequence::Ready).CountFrames = 5;
	art->JumpJet = false;
	art->JumpJetTurn = false;
}

// A soldier at the centre of cell (5, 5) on the ground, playing Ready at
// stage 2, its body facing south (0x8000: eighth 3).
Soldier * Trooper()
{
	Soldier * const soldier = new Soldier; // never deleted
	soldier->Type = art;
	soldier->Location = Centre(5, 5);
	soldier->Height = 0;
	soldier->SequenceAnim = Sequence::Ready;
	soldier->Animation.Value = 2;
	soldier->PrimaryFacing.SetCurrent(Dir(0x8000));
	soldier->Image = bodyShape.Shape();
	// DrawIt asks the locomotor's class (the drop pod's) unchecked: a COM
	// error without one in the executable. A test locomotor of another
	// class stands under every soldier (never released).
	Legs * const legs = new Legs;
	legs->AddRef();
	soldier->Locomotor = legs;
	return soldier;
}

// Every cell bare, mapped (not shrouded) and lit 300.
void Ground()
{
	world->Reset();
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			world->At(x, y).AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);
			world->At(x, y).Intensity_Normal = 300;
		}
	}
}

void TestFrame()
{
	Ground();
	ResetArt();
	Soldier * const s = Trooper();

	// Ready: 100 + 2 % 6; the player was asked about.
	Check("frame: Ready at stage 2", s->InfantryClass::DrawFrame() == 102);
	Check("frame: visibility asked of the player", s->VisibleAskedOf == player);
	Check("frame: no disguise asked while clearly visible", s->DisguiseAsked == -1);
	s->Animation.Value = 13;
	Check("frame: stage 13 of 6 is 1", s->InfantryClass::DrawFrame() == 101);
	s->Animation.Value = -7;
	Check("frame: stage -7 of 6 is -1 (signed)", s->InfantryClass::DrawFrame() == 99);
	s->Animation.Value = 2;
	Part(art, Sequence::Ready).CountFrames = 0;
	Check("frame: no frames count as one", s->InfantryClass::DrawFrame() == 100);
	Part(art, Sequence::Ready).CountFrames = 1;
	Check("frame: one frame", s->InfantryClass::DrawFrame() == 100);
	Part(art, Sequence::Ready).CountFrames = 6;

	// No sequence: Ready on land, Tread in the water (200 + 2 % 4 + 3 x
	// 10), Ready on a bridge over it.
	s->SequenceAnim = Sequence::Nothing;
	Check("frame: no sequence on land is Ready", s->InfantryClass::DrawFrame() == 102);
	world->At(5, 5).Land = LandType::Water;
	Check("frame: no sequence in the water is Tread", s->InfantryClass::DrawFrame() == 232);
	s->OnBridge = true;
	Check("frame: no sequence on a bridge over water is Ready", s->InfantryClass::DrawFrame() == 102);
	s->OnBridge = false;
	world->At(5, 5).Land = LandType::Clear;
	s->SequenceAnim = Sequence::Ready;

	// The facing's eighth from the table, multiplier 1.
	Part(art, Sequence::Ready).FacingMultiplier = 1;
	struct
	{
		unsigned short Raw;
		int Eighth;
	} const eighths[] = {{0x0000, 7}, {0x0400, 7}, {0x0C00, 6}, {0x4000, 5}, {0x8000, 3}, {0xC000, 1},
		{0xE400, 0}, {0xEC00, 7}, {0xF400, 7}, {0xFC00, 7}};
	for (auto const & entry : eighths) {
		s->PrimaryFacing.SetCurrent(Dir(entry.Raw));
		Check("frame: the body's eighth", s->InfantryClass::DrawFrame() == 102 + entry.Eighth);
	}
	s->PrimaryFacing.SetCurrent(Dir(0x8000));
	Part(art, Sequence::Ready).FacingMultiplier = 0;

	// Not clearly visible to the player: the disguise's sequences (500 +
	// 2 % 5), asked against allies. None, or one that is no infantry type,
	// is read as an infantry type in the executable; FIX
	// InfantryDisguiseNotInfantry keeps the own type.
	s->Visible = false;
	s->Disguise = mask;
	Check("frame: the disguise's sequence", s->InfantryClass::DrawFrame() == 502);
	Check("frame: the disguise asked against allies", s->DisguiseAsked == 1);
	if constexpr (Fixes::Enabled) {
		s->Disguise = nullptr;
		Check("frame: no disguise keeps the own type (fix)", s->InfantryClass::DrawFrame() == 102);
		UnitTypeClass * const tank = new UnitTypeClass; // never deleted
		s->Disguise = tank;
		Check("frame: a vehicle disguise keeps the own type (fix)", s->InfantryClass::DrawFrame() == 102);
	}
	s->Visible = true;
	s->Disguise = nullptr;

	// A jumpjet soldier with a target to the east (eighth 5) faces it,
	// multiplier 10: 102 + 50; otherwise the body (south, 3): 132.
	Part(art, Sequence::Ready).FacingMultiplier = 10;
	Vehicle * const target = new Vehicle; // never deleted
	target->Location = Centre(8, 5);
	Legs * const legs = new Legs;
	legs->AddRef();
	legs->Class = JumpjetClass;
	s->Locomotor = legs;
	s->Target = target;
	art->JumpJet = true;
	Check("frame: jumpjet toward its target", s->InfantryClass::DrawFrame() == 152);
	art->JumpJetTurn = true;
	Check("frame: jumpjet that turns: the body", s->InfantryClass::DrawFrame() == 132);
	art->JumpJetTurn = false;
	s->Target = nullptr;
	Check("frame: jumpjet without a target: the body", s->InfantryClass::DrawFrame() == 132);
	s->Target = target;
	legs->Class = OtherClass;
	Check("frame: another locomotor: the body", s->InfantryClass::DrawFrame() == 132);
	legs->Class = JumpjetClass;
	if constexpr (Fixes::Enabled) { // E_POINTER in the executable
		s->Locomotor = nullptr;
		Check("frame: no locomotor: the body (fix)", s->InfantryClass::DrawFrame() == 132);
		s->Locomotor = legs;
	}
	art->JumpJet = false;
	Check("frame: not a jumpjet type: the body", s->InfantryClass::DrawFrame() == 132);
	art->JumpJet = true;
	Part(art, Sequence::Ready).FacingMultiplier = 0;
	Check("frame: jumpjet without a multiplier", s->InfantryClass::DrawFrame() == 102);
	Check("frame: the locomotor reference released", legs->RefCount == 1);
	art->JumpJet = false;
	s->Target = nullptr;
	s->Locomotor = nullptr;
	legs->Release(); // the last reference: deleted
}

Point2D const at{30, 40};
RectangleStruct const bounds{0, 0, Side, Side};

void Draw(Soldier & s)
{
	blits.clear();
	s.Draws.clear();
	TacticalClass::Instance->SelectableCount = 0;
	s.InfantryClass::DrawIt(&at, &bounds);
}

// One draw of the soldier's image (frame 102) at `where` with
// `brightness` and `tint`, the rest as the executable passes it.
bool Body(Soldier const & s, Point2D const & where, int brightness, int tint)
{
	if (s.Draws.size() != 1) {
		return false;
	}
	Shp const & d = s.Draws[0];
	return d.Shape == bodyShape.Shape() && d.Frame == 102 && d.Where == where && SameRect(d.Bounds, bounds)
		&& d.Unknown5 == 0 && d.Unknown6 == 0x100 && d.ZAdjust == -10 && d.ZGradient == 2 && !d.ZWrite
		&& d.Brightness == brightness && d.Tint == tint && d.ZShape == nullptr && d.ZFrame == 0 && d.ZX == 0
		&& d.ZY == 0 && d.Remove == 0;
}

// The shadow alone: INFSHDW frame 1 at (30, y), brightness 1000, untinted.
bool Shadow(int y)
{
	return blits.size() == 1 && blits[0].Shape == 0 && blits[0].Frame == 1 && blits[0].X == 30 && blits[0].Y == y
		&& blits[0].Brightness == 1000 && blits[0].Tint == 0;
}

// The selectable entry for the soldier at (30, 40).
bool Selectable(Soldier const & s)
{
	TacticalClass const & tactical = *TacticalClass::Instance;
	TacticalSelectableStruct const & entry = TacticalClass::TacticalSelectables[0];
	return tactical.SelectableCount == 1 && entry.Object == &s && entry.X == 30 && entry.Y == 40;
}

void Raise(Soldier & s, int height)
{
	s.Height = height;
	s.Location.Z = height;
}

void TestDraw()
{
	Ground();
	ResetArt();
	Soldier * const s = Trooper();
	CellClass & cell = world->At(5, 5);
	unsigned const darken = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);
	unsigned const head = static_cast<unsigned>(CellFlag::BridgeHead);
	unsigned const dir = static_cast<unsigned>(CellFlag::BridgeDir);

	// On the ground: the image at the point, 300 + 20, no shadow; the
	// soldier selectable there.
	Draw(*s);
	Check("draw: on the ground", Body(*s, at, 320, 0) && blits.empty() && Selectable(*s));

	// Under a DrawDarkenIfInAir cell: 500 darker while not more than 208
	// over the ground; the shadow 100 / 16 rounded (6) lower.
	cell.Flags = darken;
	Raise(*s, 100);
	Draw(*s);
	Check("draw: low under a darkening cell", Body(*s, at, -180, 0) && Shadow(46));
	// Higher than 208: 300 + 300 / 208 x 3 + 20; the shadow 19 lower.
	Raise(*s, 300);
	Draw(*s);
	Check("draw: high over a darkening cell", Body(*s, at, 323, 0) && Shadow(59));
	Raise(*s, 208);
	Draw(*s);
	Check("draw: exactly 208 over a darkening cell is low", Body(*s, at, -180, 0) && Shadow(53));

	// On a bridge: raised wherever; the ambient level of the storm, the
	// dominator, the nuke flash or the normal lighting (5, 6, 4, 3),
	// times 500 / 208 = 2. At a bridge head whose west neighbour is a
	// bridge head the shadow is 500 - 416 = 84 high (5 lower).
	cell.Flags = head;
	world->At(4, 5).Flags = head;
	s->OnBridge = true;
	Raise(*s, 500);
	Draw(*s);
	Check("draw: on a bridge, normal light", Body(*s, at, 326, 0) && Shadow(45));
	LightningStorm::Active = true;
	PsyDom::Status = 1;
	NukeFlash::Status = 1;
	Draw(*s);
	Check("draw: on a bridge, storm", Body(*s, at, 330, 0));
	LightningStorm::Active = false;
	Draw(*s);
	Check("draw: on a bridge, dominator", Body(*s, at, 332, 0));
	PsyDom::Status = 0;
	Draw(*s);
	Check("draw: on a bridge, nuke flash", Body(*s, at, 328, 0));
	NukeFlash::Status = 2;
	Draw(*s);
	Check("draw: on a bridge, nuke fading out: normal", Body(*s, at, 326, 0));
	NukeFlash::Status = 0;
	// The neighbour along the bridge: north with BridgeDir, else west.
	cell.Flags = head | dir;
	Draw(*s);
	Check("draw: BridgeDir, north neighbour no head: 500 (31 lower)", Shadow(71));
	world->At(5, 4).Flags = head;
	Draw(*s);
	Check("draw: BridgeDir, north neighbour a head", Shadow(45));
	cell.Flags = head;
	world->At(4, 5).Flags = 0;
	Draw(*s);
	Check("draw: west neighbour no head", Shadow(71));
	world->At(4, 5).Flags = head;
	// Below a bridge's height nothing is taken off (400: 25 lower; 400 /
	// 208 = 1); exactly a bridge's height leaves no shadow.
	Raise(*s, 400);
	Draw(*s);
	Check("draw: under a bridge's height", Body(*s, at, 323, 0) && Shadow(65));
	Raise(*s, 416);
	Draw(*s);
	Check("draw: a bridge's height over a head: no shadow", Body(*s, at, 326, 0) && blits.empty());
	s->OnBridge = false;
	cell.Flags = 0;
	world->At(4, 5).Flags = 0;
	world->At(5, 4).Flags = 0;

	// Library Delta 4: JumpjetLevelLightMultiplier=2.0, a jumpjet 300 in
	// the air: 300 / 208 x 3 x 2 = 6 more; not a jumpjet, or out of the
	// series: nothing more.
	{
		CCINIClass rules;
		rules.WriteString("AudioVisual", "JumpjetLevelLightMultiplier", "2.0");
		Library::Clear();
		Library::Select(Library::Id::Delta4);
		Library::Delta4::Read_Looks_Rules(&rules);
		bool const onMap = s->IsOnMap;
		s->IsOnMap = true; // in the air asks it
		Raise(*s, 300);
		Draw(*s);
		Check("delta4: not a jumpjet: no share", Body(*s, at, 320, 0));
		art->JumpJet = true;
		Draw(*s);
		Check("delta4 JumpjetLevelLightMultiplier=2.0: a jumpjet in the air", Body(*s, at, 326, 0));
		Raise(*s, 0);
		Draw(*s);
		Check("delta4: a jumpjet on the ground: no share", Body(*s, at, 320, 0));
		Raise(*s, 300);
		Library::Clear();
		Draw(*s);
		Check("out of the series: no share", Body(*s, at, 320, 0));
		art->JumpJet = false;
		s->IsOnMap = onMap;
		Raise(*s, 0);
	}

	// The ripple's pixels at +0x6B4 (a signed byte): that much higher,
	// the shadow too.
	Raise(*s, 100);
	s->IonRippleBump = 1;
	Draw(*s);
	Check("draw: the +0x6B4 ripple, 1", Body(*s, Point2D{30, 39}, 320, 0) && Shadow(45));
	s->IonRippleBump = 6;
	Draw(*s);
	Check("draw: the +0x6B4 ripple, 6", Body(*s, Point2D{30, 34}, 320, 0) && Shadow(40));
	s->IonRippleBump = -3;
	Draw(*s);
	Check("draw: the +0x6B4 ripple, -3", Body(*s, Point2D{30, 43}, 320, 0) && Shadow(49));
	s->IonRippleBump = 0;

	// Hidden (cloaked to the player): the body is not drawn (Draw_A_SHP's
	// own test, not this stand-in's), the shadow is in gamemd. LIBRARY
	// Delta6 (Phobos 0.5's fix): no shadow either.
	s->Visual = 5;
	Draw(*s);
	Check("draw: hidden, the shadow drawn (gamemd)", Shadow(46));
	Library::Select(Library::Id::Delta6);
	Draw(*s);
	Check("draw, delta6: hidden, no shadow", blits.empty());
	s->Visual = 3;
	Draw(*s);
	Check("draw, delta6: shadowy, the shadow", Shadow(46));
	Library::Clear();
	s->Visual = -1;
	Raise(*s, 0);

	// Berzerk: [ColorAdd] 3 = (1, 1, 2) packed by the colour mode: 0x402
	// (5-5-5), with 0x802 or'd in for mode 1, and 0x822 too for mode 2.
	world->Rules.BerserkColor = 3;
	world->Rules.ColorAdd[3] = ColorStruct{1, 1, 2};
	s->Berzerk = true;
	Drawing::ColorMode = 0;
	Draw(*s);
	Check("draw: berzerk, mode 0", Body(*s, at, 320, 0x402));
	Drawing::ColorMode = 1;
	Draw(*s);
	Check("draw: berzerk, mode 1", Body(*s, at, 320, 0xC02));
	Drawing::ColorMode = 2;
	Draw(*s);
	Check("draw: berzerk, mode 2", Body(*s, at, 320, 0xC22));
	Drawing::ColorMode = -1;
	Draw(*s);
	Check("draw: berzerk, another mode", Body(*s, at, 320, 0x402));
	Drawing::ColorMode = 0;
	cell.AltFlags &= ~static_cast<unsigned>(AltCellFlag::Mapped);
	Draw(*s);
	Check("draw: berzerk over a shrouded cell: no tint", Body(*s, at, 320, 0));
	cell.AltFlags |= static_cast<unsigned>(AltCellFlag::Mapped);

	// Under the Iron Curtain: gamemd no tint; Library Delta 4 (Phobos 0.4)
	// IronCurtainColor, and ForceShieldColor under a force shield.
	s->Berzerk = false;
	world->Rules.IronCurtainColor = 3;
	s->IronCurtainTimer.Start(100);
	Draw(*s);
	Check("draw: iron curtained: no tint", s->Draws.size() == 1 && s->Draws[0].Tint == 0);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Draw(*s);
	Check("delta4 draw: iron curtained: IronCurtainColor", s->Draws.size() == 1 && s->Draws[0].Tint == 0x402);
	world->Rules.IronCurtainColor = 0;
	world->Rules.ForceShieldColor = 3;
	s->ForceShielded = 1;
	Draw(*s);
	Check("delta4 draw: force shielded: ForceShieldColor", s->Draws.size() == 1 && s->Draws[0].Tint == 0x402);
	Library::Clear();
	s->ForceShielded = 0;
	world->Rules.ForceShieldColor = 0;
	s->IronCurtainTimer.Start(0);
	Draw(*s);
	Check("draw: the curtain over: no tint", Body(*s, at, 320, 0));
	s->Berzerk = true;

	// In a tunnel (a tube at the zero cell; the map coordinates asked
	// first are its exit's): only selectable, the image not asked for.
	CellStruct const zero{0, 0};
	TubeClass * const tube = new TubeClass(&zero, 0); // never deleted
	tube->ExitCell = CellStruct{6, 5};
	s->TubeIndex = static_cast<signed char>(TubeClass::Array.Count - 1);
	s->ImageAsks = 0;
	Draw(*s);
	Check("draw: in a tunnel", s->Draws.empty() && blits.empty() && Selectable(*s) && s->ImageAsks == 0);
	s->TubeIndex = -1;
	// No image: nothing, not even selectable.
	s->Image = nullptr;
	Draw(*s);
	Check("draw: no image", s->Draws.empty() && blits.empty() && TacticalClass::Instance->SelectableCount == 0);
	s->Image = bodyShape.Shape();

	// A drop pod above the ground: the pod's shadow (frame 3, tinted) at
	// the point plus the shadow point (5, 7), then the pod at the point,
	// frame 3 asked again; not selectable.
	Legs * const legs = new Legs;
	legs->AddRef();
	legs->Class = DropPodClass;
	s->Locomotor = legs;
	Raise(*s, 200);
	Draw(*s);
	bool const pod = s->Draws.size() == 1 && s->Draws[0].Shape == podShape.Shape() && s->Draws[0].Frame == 3
		&& s->Draws[0].Where == at && SameRect(s->Draws[0].Bounds, bounds) && s->Draws[0].Unknown5 == 0
		&& s->Draws[0].Unknown6 == 0x100 && s->Draws[0].ZAdjust == 0 && s->Draws[0].ZGradient == 2
		&& !s->Draws[0].ZWrite && s->Draws[0].Brightness == 1000 && s->Draws[0].Tint == 0
		&& s->Draws[0].ZShape == nullptr && s->Draws[0].Remove == 0;
	Check("draw: drop pod: the pod", pod);
	Check("draw: drop pod: its shadow, tinted", blits.size() == 1 && blits[0].Shape == 1 && blits[0].Frame == 3
		&& blits[0].X == 35 && blits[0].Y == 47 && blits[0].Brightness == 1000 && blits[0].Tint == 0x402);
	Check("draw: drop pod: two drawing codes, not selectable",
		legs->Codes == 2 && TacticalClass::Instance->SelectableCount == 0);
	Raise(*s, 0);
	Draw(*s);
	Check("draw: drop pod on the ground: the soldier", Body(*s, at, 320, 0x402) && Selectable(*s));
	Raise(*s, 200);
	legs->Class = OtherClass;
	Draw(*s);
	Check("draw: another locomotor above the ground: the soldier", Body(*s, at, 320, 0x402) && blits.size() == 1
		&& blits[0].Shape == 0);
	Check("draw: the locomotor reference released", legs->RefCount == 1);
	s->Locomotor = nullptr;
	legs->Release(); // the last reference: deleted
	s->Berzerk = false;
	Raise(*s, 0);
}

// INFSHDW.SHP is loaded the first time a shadow is drawn; without it no
// shadow.
void TestShadowLoad(MixFileClass::CacheNode * infshdw)
{
	Ground();
	ResetArt();
	Soldier * const s = Trooper();
	Raise(*s, 100);
	InfantryClass::ShadowShape = nullptr;
	Draw(*s);
	Check("shadow: loaded from the cache", InfantryClass::ShadowShape == shadowShape.Shape() && Shadow(46));
	InfantryClass::ShadowShape = nullptr;
	infshdw->Data = nullptr;
	Draw(*s);
	Check("shadow: none found, none drawn", InfantryClass::ShadowShape == nullptr && blits.empty()
		&& Body(*s, at, 320, 0));
	infshdw->Data = shadowShape.Shape();
}

int Crc(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

} // namespace

int main()
{
	RulesToTheEnd(); // infantry and unit types die announcing themselves to the rules
	world = new World;
	static BSurface surface(Side, Side, 1, nullptr);
	screen = &surface;
	Surface * const savedTemp = DSurface::Temp;
	DSurface::Temp = &surface;
	static Recorder recorder;
	static Palette palette(&recorder);
	ShapeButtonClass::PalettePal = &palette.Convert;
	TacticalClass::HeightToPixelFactor = 1.0 / 16.0;
	Check("the level's and the bridge's heights", InitialValues::g_a8f240 == 104 && InitialValues::g_a8f234 == 416);

	// The mix cache: POD.SHP and INFSHDW.SHP, the larger id to the right.
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	static MixFileClass::CacheNode podNode{nullptr, nullptr, Crc("POD.SHP"), podShape.Shape()};
	static MixFileClass::CacheNode shadowNode{nullptr, nullptr, Crc("INFSHDW.SHP"), shadowShape.Shape()};
	if (podNode.ID < shadowNode.ID) {
		podNode.Right = &shadowNode;
	} else {
		podNode.Left = &shadowNode;
	}
	MixFileClass::CacheRoot = &podNode;

	player = new HouseClass; // never deleted
	HouseClass::CurrentPlayer = player;
	art = new InfantryTypeClass;            // never deleted
	art->Sequence = new SequenceStruct;     // never deleted
	mask = new InfantryTypeClass;           // never deleted
	mask->Sequence = new SequenceStruct;    // never deleted
	world->Rules.ExtraInfantryLight = 20;
	world->Scenario.NormalLighting.Level = 3;
	world->Scenario.IonLighting.Level = 5;
	world->Scenario.DominatorLighting.Level = 6;
	world->Scenario.NukeLighting.Level = 4;
	LightningStorm::Active = false;
	PsyDom::Status = 0;
	NukeFlash::Status = 0;
	Drawing::ColorMode = 0;
	InfantryClass::ShadowShape = shadowShape.Shape();

	TestFrame();
	TestDraw();
	TestShadowLoad(&shadowNode);

	InfantryClass::ShadowShape = nullptr;
	HouseClass::CurrentPlayer = nullptr;
	MixFileClass::CacheRoot = savedRoot;
	ShapeButtonClass::PalettePal = nullptr;
	DSurface::Temp = savedTemp;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
