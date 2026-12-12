// The weather super weapons' running state: the lightning storm's bolts and
// its frame, the nuke flash's fades, the psychic dominator's start and frame,
// and their screen lines (wave 11b, middle range).
// VERIFIES 0x53A300 (LightningStorm::Strike2)
// VERIFIES 0x53A6C0 (LightningStorm::Update)
// VERIFIES 0x53AB50 (LightningStorm::Init)
// VERIFIES 0x53AB70 (NukeFlash::FadeIn)
// VERIFIES 0x53AC50 (NukeFlash::FadeOut)
// VERIFIES 0x53AE00 (LightningStorm::PrintMessage)
// VERIFIES 0x53AE50 (PsyDom::Start)
// VERIFIES 0x53AF40 (PsyDom::Update)
// VERIFIES 0x53B410 (PsyDom::PrintMessage)
//
// Expected values by hand from the disassembly; the case where rounding
// toward zero decides the dominator's firing (4 percent, frame 1 of 25)
// was found with a Python model of the x87 (exact rationals rounded toward
// zero, against the nearest rounding a C++ compiler uses). The
// chronosphere effect's frame (0x53B560, separately verified) runs in its
// twisting phase, whose drawing (0x53BBA0, separately verified) has no
// snapshot to draw; the dominator's blast (PsyDom::Fire 0x53B080, separately
// verified) is counted by the ion blast each makes. The scenario's lighting
// (ScenarioClass::UpdateLighting 0x53C280, separately verified) and the
// tinted relighting (ScenarioClass::RecalcLighting 0x53AD00) are
// converted: a light converter of the list records the light it hands on,
// and the cells' lighting it then asks for (0x4AE4C0, a walk over the
// map's cells) is counted through a probe cell of the walk
// (tests/w12u_relit.h) as the sign of a relighting. The random numbers are drawn from a
// copy of the scenario's generator, whose state afterwards must equal the
// game's. The converted callees (the AnimClass constructor, DamageArea,
// SelectDamageAnimation, Strike, Start, CoordinatesLegal, AddMessage) are
// separately verified.
#include "w11y_common.h"
#include "w12u_relit.h"

#include "anim/animclass.h"
#include "ionblast/ionblastclass.h"
#include "animtype/animtypeclass.h"
#include "bitfont/bitfont.h"
#include "convert/bytepalette.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "library/alpha2.h"
#include "library/library.h"
#include "lighting/lightconvertclass.h"
#include "messagelist/messagelistclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "super/superweapontypeclass.h"
#include "text/stringtable.h"
#include "trigger/destroyedobjects.h"
#include "types/warheadtypeclass.h"
#include "ui/textlabelclass.h"
#include "w15a_ownedfont.h"

#include <cstring>
#include <string>
#include <vector>

using namespace W11y;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

// --- shared -----------------------------------------------------------------

bool SameText(WideChar const * left, WideChar const * right)
{
	while (*left != 0 && *left == *right) {
		++left;
		++right;
	}
	return *left == *right;
}

bool SameState(Randomizer const & a, Randomizer const & b)
{
	return a.Next1 == b.Next1 && a.Next2 == b.Next2 && std::memcmp(a.Table, b.Table, sizeof(a.Table)) == 0;
}

bool At(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

// Whether `object` is still alive: ObjectClass's destructor takes it off
// the object listeners.
bool Alive(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & listeners = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < listeners.Count; ++i) {
		if (listeners.Items[i] == object) {
			return true;
		}
	}
	return false;
}

// The animations made after construction are deleted again at the end of
// the scope, and the storm's lists emptied.
struct Cleanup
{
	Cleanup() : Anims(AnimClass::Array.Count), Destroyed(DestroyedObjects.Count) {}
	~Cleanup()
	{
		while (AnimClass::Array.Count > Anims) {
			AnimClass * const anim = AnimClass::Array.Items[AnimClass::Array.Count - 1];
			--AnimClass::Array.Count;
			if (Alive(anim)) {
				// Off the display's layers first: a later animation is
				// sorted against what they hold.
				if (anim->LastLayer != Layer::None) {
					DisplayClass::Instance.Remove(anim);
				}
				delete anim;
			}
		}
		DestroyedObjects.Count = Destroyed;
		LightningStorm::BoltsPresent.Count = 0;
		LightningStorm::CloudsManifesting.Count = 0;
		LightningStorm::CloudsPresent.Count = 0;
		Game::IsActive = false;
	}
	AnimClass * Made(int i) const
	{
		return AnimClass::Array.Count > Anims + i ? AnimClass::Array.Items[Anims + i] : nullptr;
	}
	int Count() const { return AnimClass::Array.Count - Anims; }
	int Anims;
	int Destroyed;
};

// Animation types that play on their own (10 frames, a loop to 8).
void Plain(AnimTypeClass & type)
{
	type.End = 10;
	type.LoopEnd = 8;
	type.Rate = 3;
}

// What the blast hit.
struct Blast
{
	ObjectClass * Who;
	int Distance;
	int Damage;
	WarheadTypeClass * Warhead;
	ObjectClass * Attacker;
	HouseClass * House;
};
std::vector<Blast> blasts;

// A techno that records its hits; one that `leaves` goes off its cell when
// hit. Put() places it as the first object of the cell under `where`.
struct Witness : FakeTechno
{
	explicit Witness(AbstractType kind = AbstractType::Unit, bool leaves = false) : FakeTechno(kind), Leaves(leaves) {}

	DamageState ReceiveDamage(int * damage, int distance, WarheadTypeClass * warhead, ObjectClass * attacker,
		bool, bool, HouseClass * attackingHouse) override
	{
		blasts.push_back(Blast{this, distance, *damage, warhead, attacker, attackingHouse});
		if (Leaves && Cell != nullptr && Cell->FirstObject == this) {
			Cell->FirstObject = NextObject;
		}
		return DamageState::Unaffected;
	}

	void Put(CoordStruct const & where)
	{
		Health = 1000;
		IsAlive = true;
		IsOnMap = true;
		InLimbo = false;
		Location = where;
		Cell = MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)});
		NextObject = Cell->FirstObject;
		Cell->FirstObject = this;
	}

	bool Leaves;
	CellClass * Cell = nullptr;
};

// An animation double: its type's picture has `frames` frames and it shows
// frame `frame`.
struct Showing
{
	Showing(int frames, int frame, CoordStruct where = CoordStruct{0, 0, 0}) : Picture(30, 40, static_cast<short>(frames))
	{
		Type.Image = Picture.Get();
		Anim.Type = &Type;
		Anim.Animation.Value = frame;
		Anim.Location = where;
	}
	Shape Picture;
	AnimTypeClass Type;
	AnimClass Anim;
};

void ResetEffects()
{
	LightningStorm::Active = false;
	LightningStorm::TimeToEnd = false;
	LightningStorm::Deferment = 0;
	LightningStorm::Duration = -1;
	LightningStorm::StartTime = -1;
	LightningStorm::Owner = nullptr;
	LightningStorm::Coords = CellStruct{0, 0};
	NukeFlash::Status = 0;
	NukeFlash::StartTime = -1;
	NukeFlash::Duration = -1;
	PsyDom::Status = 0;
	PsyDom::Anim = nullptr;
	PsyDom::Owner = nullptr;
	PsyDom::Coords = CellStruct{0, 0};
}

// --- 0x53AB50 ---------------------------------------------------------------

void TestInit()
{
	world.Reset();
	static HouseTypeClass country;
	static HouseClass player;
	player.Type = &country;
	player.RecheckRadar = false;
	HouseClass::CurrentPlayer = &player;
	CellsRelit relit(world.At(5, 5)); // the cells' lighting (0x4AE4C0): a relighting
	world.Scenario.AmbientOriginal = 33;
	world.Scenario.AmbientTarget = 0;
	LightningStorm::Init();
	Check("init: the scenario is relit once, to its own ambient light", relit.Count() == 1 && world.Scenario.AmbientTarget == 33);
	Check("init: the player rechecks the radar", player.RecheckRadar);
	HouseClass::CurrentPlayer = nullptr;
}

// --- 0x53AB70, 0x53AC50 -----------------------------------------------------

struct Relight
{
	int Red, Green, Blue;
	bool Tint;
};

class PlainSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// A light converter that records what slot 1 is given (its own light is
// made by LightConvertClass's body in the constructor, before the override
// is in place).
class RecordingLight : public LightConvertClass
{
public:
	RecordingLight(BytePalette const * palette, Surface * surface)
		: LightConvertClass(palette, palette, surface, 1000, 1000, 1000, true, nullptr, 1)
	{
	}
	void UpdateColors(int red, int green, int blue, bool tinted) override
	{
		Relights.push_back(Relight{red, green, blue, tinted});
	}
	std::vector<Relight> Relights;
};

void TestNukeFlash()
{
	world.Reset();
	ResetEffects();
	int const savedDrawingMode = Drawing::ColorMode;
	int const savedLightMode = LightConvertClass::ColorMode;
	Drawing::ColorMode = -1;
	LightConvertClass::ColorMode = -1;
	static BytePalette const palette(ColorStruct{1, 2, 3});
	PlainSurface surface;
	RecordingLight light(&palette, &surface);
	LightConvertClass::Array.AddItem(&light);
	std::vector<Relight> & relights = light.Relights;
	CellsRelit cellsRelit(world.At(5, 5)); // the cells' lighting, 0x4AE4C0

	// Fading in: 30 frames from now; the ambient light heads for
	// NukeAmbient and the light is recalculated with the tint times ten in
	// 32-bit arithmetic: 5000000 * 1000 wraps to 705032704 (/ 100:
	// 7050327), 2147484 * 1000 to -2147483296 (/ 100 toward zero:
	// -21474832), -3 gives -30.
	world.Scenario.NukeAmbient = 77;
	world.Scenario.AmbientTarget = 5;
	world.Scenario.NukeLighting.Tint = LightingTint{5000000, 2147484, -3};
	MapClass::Instance.RedrawBitfield = 0;
	int const redraws = MapClass::Instance.Redraws;
	Unsorted::CurrentFrame = 140;
	NukeFlash::FadeIn();
	Check("fade in: fading in for 30 frames from now", NukeFlash::Status == 1 && NukeFlash::IsFadingIn()
		&& NukeFlash::Duration == 30 && NukeFlash::StartTime == 140);
	Check("fade in: the ambient light heads for NukeAmbient", world.Scenario.AmbientTarget == 77);
	Check("fade in: one tinted relighting with ten times the tint", relights.size() == 1 && relights[0].Red == 7050327
		&& relights[0].Green == -21474832 && relights[0].Blue == -30 && relights[0].Tint && cellsRelit.Count() == 1);
	// Twice: RecalcLighting redraws it too.
	Check("fade in: the sidebar is redrawn (mode 1)", MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 2)
		&& MapClass::Instance.RedrawBitfield == 1);
	Check("fade in: the ambient timer restarts with 1 frame", world.Scenario.AmbientTimer.StartTime == 140
		&& world.Scenario.AmbientTimer.TimeLeft == 1);

	// Fading out: 15 frames from now, the plain lighting.
	Unsorted::CurrentFrame = 175;
	NukeFlash::FadeOut();
	Check("fade out: fading out for 15 frames from now", NukeFlash::Status == 2 && NukeFlash::IsFadingOut()
		&& NukeFlash::Duration == 15 && NukeFlash::StartTime == 175);
	// UpdateLighting: nothing under way any more, the plain lighting.
	Check("fade out: relit once, no tint", relights.size() == 2 && relights[1].Red == -1 && relights[1].Green == -1
		&& relights[1].Blue == -1 && !relights[1].Tint && cellsRelit.Count() == 2);
	Check("fade out: the ambient light heads for the map's own", world.Scenario.AmbientTarget == world.Scenario.AmbientOriginal);
	// Once by RecalcLighting, once by FadeOut.
	Check("fade out: the sidebar is redrawn", MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 4));
	LightConvertClass::Array.RemoveItem(LightConvertClass::Array.FindItemIndex(&light));
	Drawing::ColorMode = savedDrawingMode;
	LightConvertClass::ColorMode = savedLightMode;
	ResetEffects();
	world.Reset();
}

// --- 0x53AE00, 0x53B410 -----------------------------------------------------

void TestPrintMessages()
{
	world.Reset();
	// A font whose every character is glyph 1, 4 pixels wide, and an empty
	// string table: a label comes back as "MISSING:'<label>'".
	static std::vector<unsigned short> symbols(0x10000, 1);
	static unsigned char bitmaps[32] = {4};
	static BitFont::InternalData data{};
	data.SymbolDataSize = 1;
	data.SymbolTable = symbols.data();
	data.Bitmaps = bitmaps;
	static BitFont font;
	// Data of its own: the destructor frees it.
	W15aFont::Own(font, data, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.LineHeight = 10;
	font.TabWidth = 8;
	font.CharSpacing = 1;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	static CSFLabel noLabel{};
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedCount = StringTable::LabelCount;
	StringTable::Labels = &noLabel;
	StringTable::LabelCount = 0;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	MessageListClass & list = MessageListClass::Instance;

	// The player's colour.
	static HouseTypeClass country;
	static HouseClass player;
	player.Type = &country;
	player.ColorSchemeIndex = 7;
	HouseClass::CurrentPlayer = &player;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	LightningStorm::PrintMessage();
	TextLabelClass const * line = list.MessageList;
	Check("storm line: one line of Msg:LightningStormActive", line != nullptr
		&& SameText(line->Text, u"MISSING:'Msg:LightningStormActive'"));
	Check("storm line: the player's colour, style 0x4046, a deadline, typed out", line != nullptr
		&& line->ColorSchemeIndex == 7 && line->Style == (0x4046u | 0x8000u) && line->UserData1 != nullptr && line->Animate);

	// Without a player: colour 3.
	HouseClass::CurrentPlayer = nullptr;
	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	PsyDom::PrintMessage();
	line = list.MessageList;
	Check("dominator line: one line of Msg:DominatorActive", line != nullptr
		&& SameText(line->Text, u"MISSING:'Msg:DominatorActive'"));
	Check("dominator line: colour 3 without a player, style 0x4046, typed out", line != nullptr
		&& line->ColorSchemeIndex == 3 && line->Style == (0x4046u | 0x8000u) && line->UserData1 != nullptr && line->Animate);

	list.Init(10, 20, 3, 100, 0, 5, 5, 0, 0, 0, 400);
	SessionClass::Instance.GameMode = savedMode;
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedCount;
	BitFont::Instance = savedFont;
	world.Reset();
}

// --- 0x53AE50 ---------------------------------------------------------------

void TestPsyDomStart()
{
	world.Reset();
	ResetEffects();
	Cleanup cleanup;
	static AnimTypeClass first;
	static AnimTypeClass second;
	Plain(first);
	Plain(second);
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	CellsRelit relit(world.At(5, 5)); // the cells' lighting (0x4AE4C0): a relighting
	CellClass & cell = world.At(6, 7);
	cell.Level = 2;
	Game::IsActive = true;

	// Either animation missing: nothing at all.
	world.Rules.DominatorFirstAnim = nullptr;
	world.Rules.DominatorSecondAnim = &second;
	PsyDom::Start(&owner, CellStruct{6, 7});
	world.Rules.DominatorFirstAnim = &first;
	world.Rules.DominatorSecondAnim = nullptr;
	PsyDom::Start(&owner, CellStruct{6, 7});
	Check("start: without both animations nothing", PsyDom::Status == 0 && PsyDom::Owner == nullptr
		&& PsyDom::Coords.X == 0 && PsyDom::Anim == nullptr && cleanup.Count() == 0 && relit.Count() == 0);

	// Both: the first animation 750 leptons above the cell's centre.
	world.Rules.DominatorSecondAnim = &second;
	Unsorted::CurrentFrame = 210;
	PsyDom::Start(&owner, CellStruct{6, 7});
	CoordStruct centre;
	cell.GetCoords(&centre);
	AnimClass * const anim = cleanup.Made(0);
	Check("start: the owner and the cell", PsyDom::Owner == &owner && PsyDom::Coords.X == 6 && PsyDom::Coords.Y == 7);
	Check("start: one animation of DominatorFirstAnim, kept", cleanup.Count() == 1 && anim != nullptr
		&& anim->Type == &first && PsyDom::Anim == anim);
	Check("start: 750 leptons above the cell's centre", anim != nullptr
		&& At(anim->Location, CoordStruct{centre.X, centre.Y, centre.Z + 750}));
	Check("start: status 1, relit once", PsyDom::Status == 1 && PsyDom::Active() && relit.Count() == 1);
	Check("start: the ambient timer restarts with 1 frame", world.Scenario.AmbientTimer.StartTime == 210
		&& world.Scenario.AmbientTimer.TimeLeft == 1);

	world.Rules.DominatorFirstAnim = nullptr;
	world.Rules.DominatorSecondAnim = nullptr;
	cell.Level = 0;
	ResetEffects();
	world.Reset();
}

// Library Alpha 2 (RockPatch 1.05): a Psychic Dominator clone's keys
// stand in the rules' and the map's for its run; a key missing takes the
// original's value, DomGround and DomLevel 0.
void TestPsyDomClone()
{
	world.Reset();
	ResetEffects();
	static AnimTypeClass first;
	static AnimTypeClass second;
	Plain(first);
	Plain(second);
	AnimTypeClass * const own = new AnimTypeClass("W11MDOMFIRST");
	Plain(*own);
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	world.Rules.DominatorFirstAnim = &first;
	world.Rules.DominatorSecondAnim = &second;
	world.Rules.DominatorDamage = 50;
	world.Rules.DominatorCaptureRange = 2;
	world.Scenario.DominatorAmbient = 150;
	world.Scenario.DominatorLighting.Tint = LightingTint{10, 20, 30};
	world.Scenario.DominatorLighting.Ground = 3;
	world.Scenario.DominatorAmbientChangeRate = 1;
	SuperWeaponTypeClass * const type = new SuperWeaponTypeClass("W11MDOM");
	CCINIClass ini;
	ini.WriteString("W11MDOM", "Type", "NewDominator");
	ini.WriteString("W11MDOM", "DomFirstAnim", "W11MDOMFIRST");
	ini.WriteString("W11MDOM", "DomDamage", "700");
	ini.WriteString("W11MDOM", "DomAmbient", "120");
	ini.WriteString("W11MDOM", "DomRed", "85");
	ini.WriteString("W11MDOM", "DomLevel", "4");
	Library::Select(Library::Id::Alpha2);
	Library::Alpha2::Read_Super_Weapon_Type(type, &ini);
	Check("clone: read", Library::Alpha2::Is_Dominator_Clone(type));
	{
		Cleanup cleanup;
		CellsRelit relit(world.At(5, 5));
		Game::IsActive = true;
		Library::Alpha2::Start_Dominator(type);
		Library::Alpha2::Swap_Dominator_Rules(true);
		Check("clone: its values in the rules' place", world.Rules.DominatorFirstAnim == own
			&& world.Rules.DominatorSecondAnim == &second && world.Rules.DominatorDamage == 700
			&& world.Rules.DominatorCaptureRange == 2);
		PsyDom::Start(&owner, CellStruct{6, 7});
		Library::Alpha2::Swap_Dominator_Rules(false);
		Check("clone: its first animation", cleanup.Count() == 1 && PsyDom::Anim != nullptr && PsyDom::Anim->Type == own
			&& PsyDom::Status == 1);
		Check("clone: the rules' own back", world.Rules.DominatorFirstAnim == &first && world.Rules.DominatorDamage == 50);
		LightingStruct const * const light = Library::Alpha2::Dominator_Lighting();
		Check("clone: its lighting, the map's where missing, ground 0", light != nullptr && light->Tint.Red == 85
			&& light->Tint.Green == 20 && light->Tint.Blue == 30 && light->Ground == 0 && light->Level == 4);
		Check("clone: its ambient, the map's rate", Library::Alpha2::Dominator_Ambient(150) == 120
			&& Library::Alpha2::Dominator_Change_Rate(9) == 1);
		Check("clone: relit towards its ambient", world.Scenario.AmbientTarget == 120);
		// The run over: the map's again.
		PsyDom::Status = 0;
		PsyDom::Anim = nullptr;
		Library::Alpha2::Swap_Dominator_Rules(false);
		Check("clone: the run over", Library::Alpha2::Dominator_Lighting() == nullptr
			&& Library::Alpha2::Dominator_Ambient(150) == 150);
	}
	// The original keeps the rules' values.
	Library::Alpha2::Start_Dominator(nullptr);
	Library::Alpha2::Swap_Dominator_Rules(true);
	Check("original: the rules' values", world.Rules.DominatorFirstAnim == &first && world.Rules.DominatorDamage == 50);
	Library::Alpha2::Swap_Dominator_Rules(false);
	// Another Type= undoes the clone; Alpha 1 has none.
	Library::Select(Library::Id::Alpha1);
	Check("alpha1: no clone", !Library::Alpha2::Is_Dominator_Clone(type));
	Library::Select(Library::Id::Alpha2);
	CCINIClass undo;
	undo.WriteString("W11MDOM", "Type", "PsychicDominator");
	Library::Alpha2::Read_Super_Weapon_Type(type, &undo);
	Check("another Type: no clone", !Library::Alpha2::Is_Dominator_Clone(type));
	Library::Clear();
	delete own;
	world.Rules.DominatorFirstAnim = nullptr;
	world.Rules.DominatorSecondAnim = nullptr;
	ResetEffects();
	world.Reset();
}

// --- 0x53AF40 ---------------------------------------------------------------

void TestPsyDomUpdate()
{
	world.Reset();
	ResetEffects();
	// PsyDom::Fire (0x53B080, separately verified) makes one ion blast
	// each time: the blasts made are the fires. A computer house fires.
	Cleanup cleanup;
	static HouseTypeClass country;
	static HouseClass computer;
	computer.Type = &country;
	PsyDom::Owner = &computer;
	int const blastsBefore = IonBlastClass::Array.Count;
	int firedOffset = 0;
	auto const fired = [&]() { return IonBlastClass::Array.Count - blastsBefore - firedOffset; };
	CellsRelit relit(world.At(5, 5)); // the cells' lighting (0x4AE4C0): a relighting
	world.Rules.DominatorFireAtPercentage = 50;

	auto step = [](unsigned status, Showing & showing) {
		PsyDom::Anim = &showing.Anim;
		PsyDom::Status = status;
		PsyDom::Update();
		return PsyDom::Status;
	};

	Showing ten(10, 4);
	Check("update: 1 goes to 2", step(1, ten) == 2 && fired() == 0);
	// 50 percent of 10 frames: frame 4 is short, frame 5 fires.
	Check("update: 2 at 4 of 10 frames waits", step(2, ten) == 2 && fired() == 0);
	ten.Anim.Animation.Value = 5;
	Check("update: 2 at 5 of 10 frames fires (status 3)", step(2, ten) == 3 && fired() == 1);
	// No frames: frame 0 (NaN) and above (+inf) fire, below (-inf) not.
	Showing none(0, 0);
	Check("update: no frames, frame 0 fires", step(2, none) == 3 && fired() == 2);
	none.Anim.Animation.Value = -1;
	Check("update: no frames, frame -1 waits", step(2, none) == 2 && fired() == 2);
	// Rounding toward zero: 4 percent is 0.04, 1 / 25 is 0.0399...: no
	// fire (rounded to nearest both are 0.04, and it would fire); 2 / 25
	// fires.
	{
		world.Rules.DominatorFireAtPercentage = 4;
		Showing quarter(25, 1);
		Check("update: 4 percent, 1 of 25 frames waits (chopped)", step(2, quarter) == 2 && fired() == 2);
		quarter.Anim.Animation.Value = 2;
		Check("update: 4 percent, 2 of 25 frames fires", step(2, quarter) == 3 && fired() == 3);
		world.Rules.DominatorFireAtPercentage = 50;
		firedOffset += 1;
	}

	// 3 waits for the last 10 frames, 4 for the last one.
	Showing twenty(20, 9);
	Check("update: 3 with 11 frames left waits", step(3, twenty) == 3);
	twenty.Anim.Animation.Value = 10;
	Check("update: 3 with 10 frames left goes to 4", step(3, twenty) == 4);
	twenty.Anim.Animation.Value = 18;
	PsyDom::Coords = CellStruct{6, 7};
	Check("update: 4 with 2 frames left waits", step(4, twenty) == 4 && PsyDom::Anim == &twenty.Anim && relit.Count() == 0);
	twenty.Anim.Animation.Value = 19;
	Check("update: 4 with 1 frame left goes to 5", step(4, twenty) == 5);
	Check("update: the cell and the animation forgotten, relit", PsyDom::Coords.X == 0 && PsyDom::Coords.Y == 0
		&& PsyDom::Anim == nullptr && relit.Count() == 1);

	// 5 ends once the ambient light has reached its target.
	world.Scenario.AmbientTarget = 10;
	world.Scenario.AmbientCurrent = 9;
	Check("update: 5 while the light moves waits", step(5, twenty) == 5);
	world.Scenario.AmbientCurrent = 10;
	Check("update: 5 with the light there is over", step(5, twenty) == 0 && !PsyDom::Active());
	Check("update: 0 stays", step(0, twenty) == 0);
	Check("update: 6 stays", step(6, twenty) == 6);
	Check("update: only the two fires", fired() == 2 && relit.Count() == 1);
	while (IonBlastClass::Array.Count > blastsBefore) {
		delete IonBlastClass::Array.Items[IonBlastClass::Array.Count - 1];
	}
	ResetEffects();
	world.Reset();
}

// --- 0x53A300 ---------------------------------------------------------------

// The world for bolts: one bolt type, the explosion of the lightning
// warhead, two kinds of debris.
struct BoltWorld
{
	BoltWorld()
		: BoltList(world.Rules.WeatherConBolts, BoltItems, 1),
		  DebrisList(world.Rules.MetallicDebris, DebrisItems, 2),
		  WarheadList(Warhead.AnimList, WarheadItems, 1)
	{
		Plain(Bolt);
		Plain(Explosion);
		Plain(Debris[0]);
		Plain(Debris[1]);
		Plain(Listed);
		Warhead.CellSpread = 1.0f;
		Warhead.Tiberium = false;
		world.Rules.LightningWarhead = &Warhead;
		world.Rules.WeatherConBoltExplosion = &Explosion;
		world.Rules.LightningDamage = 200;
		Owner.Type = &Country;
		LightningStorm::Owner = &Owner;
		blasts.clear();
	}
	~BoltWorld()
	{
		world.Rules.LightningWarhead = nullptr;
		world.Rules.WeatherConBoltExplosion = nullptr;
		LightningStorm::Owner = nullptr;
	}
	AnimTypeClass Bolt;
	AnimTypeClass Explosion;
	AnimTypeClass Debris[2];
	AnimTypeClass Listed;
	AnimTypeClass * BoltItems[1] = {&Bolt};
	AnimTypeClass * DebrisItems[2] = {&Debris[0], &Debris[1]};
	AnimTypeClass * WarheadItems[1] = {&Listed};
	WarheadTypeClass Warhead;
	HouseTypeClass Country;
	HouseClass Owner;
	LentArray<AnimTypeClass *> BoltList;
	LentArray<AnimTypeClass *> DebrisList;
	LentArray<AnimTypeClass *> WarheadList;
};

// One strike under `coords`, with the random numbers expected: the bolt's
// pick, then (with `debris`) the number of pieces and each piece's kind.
// Checks the bolt, the explosion and the debris; answers the pieces.
int Strike(char const * what, BoltWorld & bolts, CoordStruct const & coords, bool debris)
{
	Cleanup cleanup;
	Game::IsActive = true;
	CellClass * const cell = MapClass::Instance.GetCellAt(
		CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
	CoordStruct boltAt;
	cell->GetCellCoords(&boltAt);
	int z = cell->Level * InitialValues::g_a9fa90;
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		z += InitialValues::g_a9fa84;
	}
	CoordStruct const where{cell->MapCoords.X * 256 + 128, cell->MapCoords.Y * 256 + 128, z};
	Randomizer model = world.Scenario.Random;
	model.Random();
	std::vector<int> kinds;
	if (debris) {
		int const pieces = model.RandomRanged(2, 4);
		for (int i = 0; i < pieces; ++i) {
			kinds.push_back(model.RandomRanged(0, 1));
		}
	}
	int const boltsBefore = LightningStorm::BoltsPresent.Count;
	LightningStorm::Strike2(coords);

	std::string const name = what;
	AnimClass * const bolt = cleanup.Made(0);
	AnimClass * const blast = cleanup.Made(1);
	Check((name + ": a bolt at the cell's coordinates, listed").c_str(), bolt != nullptr && bolt->Type == &bolts.Bolt
		&& At(bolt->Location, boltAt) && LightningStorm::BoltsPresent.Count == boltsBefore + 1
		&& LightningStorm::BoltsPresent.Items[boltsBefore] == bolt);
	Check((name + ": the bolt explosion on the ground at the cell's centre").c_str(), blast != nullptr
		&& blast->Type == &bolts.Explosion && At(blast->Location, where));
	CheckIs((name + ": the animations").c_str(), cleanup.Count(), 2 + static_cast<int>(kinds.size()));
	bool sameDebris = cleanup.Count() == 2 + static_cast<int>(kinds.size());
	for (std::size_t i = 0; sameDebris && i < kinds.size(); ++i) {
		AnimClass * const piece = cleanup.Made(2 + static_cast<int>(i));
		sameDebris = piece->Type == &bolts.Debris[kinds[i]] && At(piece->Location, where);
	}
	Check((name + ": the debris of the drawn kinds at the centre").c_str(), sameDebris);
	Check((name + ": no other random numbers").c_str(), SameState(model, world.Scenario.Random));
	return static_cast<int>(kinds.size());
}

void TestStrike2()
{
	world.Reset();
	ResetEffects();
	BoltWorld bolts;
	CellClass & cell = world.At(6, 7);
	CoordStruct const off{6 * 256 + 40, 7 * 256 + 200, 999};

	// A vehicle that stays: hit at the centre with LightningDamage of the
	// warhead for the storm's owner; nothing changed, no debris.
	cell.Level = 1;
	{
		Witness vehicle;
		vehicle.Put(CoordStruct{6 * 256 + 128, 7 * 256 + 128, InitialValues::g_a9fa90});
		Strike("a vehicle stays", bolts, off, false);
		Check("a vehicle stays: hit once from 0 with 200 points of the warhead for the owner", blasts.size() == 1
			&& blasts[0].Who == &vehicle && blasts[0].Distance == 0 && blasts[0].Damage == 200
			&& blasts[0].Warhead == &bolts.Warhead && blasts[0].Attacker == nullptr && blasts[0].House == &bolts.Owner);
		cell.FirstObject = nullptr;
	}
	// A vehicle that goes: the cell changed, debris.
	{
		Witness vehicle(AbstractType::Unit, true);
		vehicle.Put(CoordStruct{6 * 256 + 128, 7 * 256 + 128, InitialValues::g_a9fa90});
		blasts.clear();
		int const pieces = Strike("a vehicle goes", bolts, off, true);
		Check("a vehicle goes: 2 to 4 pieces", pieces >= 2 && pieces <= 4 && blasts.size() == 1);
		cell.FirstObject = nullptr;
	}
	// An infantryman that goes: no debris.
	{
		Witness soldier(AbstractType::Infantry, true);
		soldier.Put(CoordStruct{6 * 256 + 128, 7 * 256 + 128, InitialValues::g_a9fa90});
		blasts.clear();
		Strike("an infantryman goes", bolts, off, false);
		cell.FirstObject = nullptr;
	}
	// Empty cells: road, rock, wall and weeds throw debris; clear ground,
	// water and rough ground do not. A bridge head raises the strike.
	cell.Level = 0;
	blasts.clear();
	struct Ground
	{
		LandType Land;
		bool Debris;
		char const * Name;
	};
	Ground const grounds[] = {
		{LandType::Road, true, "empty road"},
		{LandType::Rock, true, "empty rock"},
		{LandType::Wall, true, "empty wall"},
		{LandType::Weeds, true, "empty weeds"},
		{LandType::Clear, false, "empty clear ground"},
		{LandType::Water, false, "empty water"},
		{LandType::Rough, false, "empty rough ground"},
	};
	for (Ground const & ground : grounds) {
		cell.Land = ground.Land;
		Strike(ground.Name, bolts, off, ground.Debris);
	}
	cell.Land = LandType::Clear;
	cell.Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	cell.Level = 2;
	Strike("a bridge head", bolts, off, false);
	cell.Flags = 0;
	cell.Level = 0;
	Check("no hits without technos", blasts.empty());
	ResetEffects();
	world.Reset();
}

// --- 0x53A6C0 ---------------------------------------------------------------

struct UpdateSeams
{
	UpdateSeams()
		: Relit(world.At(5, 5)) // the cells' lighting (0x4AE4C0): a relighting
	{
	}
	CellsRelit Relit;
};

// A 16-bit surface that never locks: what the twist reads of the
// snapshot and the composite surface the game always has while the
// chronosphere effect runs (its twist draws nothing through it).
struct LockedOut : Surface
{
	LockedOut() : Surface(4, 40) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
	int GetPitch() const override { return 8; }
};

void TestUpdateFlash()
{
	world.Reset();
	ResetEffects();
	UpdateSeams seams;
	int const redraws = MapClass::Instance.Redraws;
	// The chronosphere effect in its first phase, far from its end, with
	// the snapshot and the composite surface it always has in the game
	// (the twist reads both unchecked: FIX ChronoTwistNoSnapshot).
	LockedOut snapshot;
	LockedOut composite;
	Surface * const savedSnapshot = ChronoScreenEffect::Snapshot;
	Surface * const savedComposite = DSurface::Composite;
	ChronoScreenEffect::Snapshot = &snapshot;
	DSurface::Composite = &composite;
	ChronoScreenEffect::Status = 1;
	ChronoScreenEffect::Duration = 100;

	// Fading in for 30 frames from 100: still at 130, out at 131.
	NukeFlash::Status = 1;
	NukeFlash::StartTime = 100;
	NukeFlash::Duration = 30;
	Unsorted::CurrentFrame = 130;
	LightningStorm::Update();
	Check("flash: fading in at the last frame", NukeFlash::Status == 1 && seams.Relit.Count() == 0);
	Unsorted::CurrentFrame = 131;
	LightningStorm::Update();
	Check("flash: then fading out for 15 frames", NukeFlash::Status == 2 && NukeFlash::StartTime == 131
		&& NukeFlash::Duration == 15 && seams.Relit.Count() == 1
		&& MapClass::Instance.Redraws == static_cast<decltype(MapClass::Instance.Redraws)>(redraws + 2)); // RecalcLighting's and FadeOut's
	Unsorted::CurrentFrame = 146;
	LightningStorm::Update();
	Check("flash: fading out at its last frame", NukeFlash::Status == 2);
	Unsorted::CurrentFrame = 147;
	LightningStorm::Update();
	Check("flash: then over", NukeFlash::Status == 0 && seams.Relit.Count() == 1);
	NukeFlash::Status = 1;
	NukeFlash::Duration = -1;
	Unsorted::CurrentFrame = 5000;
	LightningStorm::Update();
	Check("flash: no duration never ends", NukeFlash::Status == 1);
	// (Its twist, converted in wave 12b and verified in w12m_twist_test.cpp,
	// draws nothing through surfaces that do not lock: the frames are its
	// Duration.)
	CheckIs("flash: the chronosphere effect stepped every frame, its phase five frames shorter",
		ChronoScreenEffect::Duration, 95);
	ChronoScreenEffect::Status = 0;
	ChronoScreenEffect::Duration = 0;
	ChronoScreenEffect::Snapshot = savedSnapshot;
	DSurface::Composite = savedComposite;

	// The dominator steps too.
	NukeFlash::Status = 0;
	PsyDom::Status = 1;
	LightningStorm::Update();
	Check("the dominator steps", PsyDom::Status == 2);
	ResetEffects();
	world.Reset();
}

void TestUpdateLists()
{
	world.Reset();
	ResetEffects();
	UpdateSeams seams;
	BoltWorld bolts;
	Cleanup cleanup;
	Game::IsActive = true;

	// Bolts of 9 frames go from frame 4 (9 / 2) on.
	Showing b0(9, 3);
	Showing b1(9, 4);
	Showing b2(9, 8);
	LightningStorm::BoltsPresent.AddItem(&b0.Anim);
	LightningStorm::BoltsPresent.AddItem(&b1.Anim);
	LightningStorm::BoltsPresent.AddItem(&b2.Anim);
	// Clouds of 10 frames go from frame 9 on.
	Showing c0(10, 8);
	Showing c1(10, 9);
	Showing c2(10, 12);
	LightningStorm::CloudsPresent.AddItem(&c0.Anim);
	LightningStorm::CloudsPresent.AddItem(&c1.Anim);
	LightningStorm::CloudsPresent.AddItem(&c2.Anim);
	// Forming clouds of 10 frames strike after frame 5.
	CoordStruct const over{5 * 256 + 100, 6 * 256 + 30, 400};
	Showing m0(10, 5);
	Showing m1(10, 6, over);
	LightningStorm::CloudsManifesting.AddItem(&m0.Anim);
	LightningStorm::CloudsManifesting.AddItem(&m1.Anim);
	CoordStruct boltAt;
	world.At(5, 6).GetCellCoords(&boltAt);

	LightningStorm::Update();
	AnimClass * const bolt = cleanup.Made(0);
	Check("lists: the bolt before the middle stays, the new bolt of the strike joins", LightningStorm::BoltsPresent.Count == 2
		&& LightningStorm::BoltsPresent.Items[0] == &b0.Anim && LightningStorm::BoltsPresent.Items[1] == bolt
		&& bolt != nullptr && bolt->Type == &bolts.Bolt && At(bolt->Location, boltAt));
	Check("lists: the cloud past the middle struck and is no longer forming", LightningStorm::CloudsManifesting.Count == 1
		&& LightningStorm::CloudsManifesting.Items[0] == &m0.Anim);
	Check("lists: the cloud before its last frame stays", LightningStorm::CloudsPresent.Count == 1
		&& LightningStorm::CloudsPresent.Items[0] == &c0.Anim);
	Check("lists: nothing else", seams.Relit.Count() == 0 && !LightningStorm::Active);
	LightningStorm::BoltsPresent.Count = 0;
	LightningStorm::CloudsManifesting.Count = 0;
	LightningStorm::CloudsPresent.Count = 0;

	// A storm asked to end ends when no cloud is left.
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	LightningStorm::Active = true;
	LightningStorm::TimeToEnd = true;
	LightningStorm::Owner = &owner;
	LightningStorm::Coords = CellStruct{6, 7};
	LightningStorm::CloudsPresent.AddItem(&c0.Anim);
	LightningStorm::Update();
	Check("end: not while a cloud is present", LightningStorm::Active && LightningStorm::TimeToEnd && seams.Relit.Count() == 0);
	LightningStorm::CloudsPresent.Count = 0;
	LightningStorm::Update();
	Check("end: over, no owner, the zero cell, relit", !LightningStorm::Active && !LightningStorm::TimeToEnd
		&& LightningStorm::Owner == nullptr && LightningStorm::Coords.X == 0 && LightningStorm::Coords.Y == 0
		&& seams.Relit.Count() == 1);
	LightningStorm::TimeToEnd = true;
	LightningStorm::Update();
	Check("end: without a storm only the request is dropped", !LightningStorm::TimeToEnd && seams.Relit.Count() == 1);
	ResetEffects();
	world.Reset();
}

// The storm's frames: its end, the strikes on its centre and the scattered
// ones.
void TestUpdateStorm()
{
	world.Reset();
	ResetEffects();
	UpdateSeams seams;
	BoltWorld bolts;
	static Shape boltPicture(30, 40, 1);
	bolts.Bolt.Image = boltPicture.Get();
	static AnimTypeClass cloudType;
	static Shape cloudPicture(30, 40, 10);
	Plain(cloudType);
	cloudType.Image = cloudPicture.Get();
	AnimTypeClass * cloudItems[1] = {&cloudType};
	LentArray<AnimTypeClass *> clouds(world.Rules.WeatherConClouds, cloudItems, 1);
	world.Rules.LightningHitDelay = 90;
	world.Rules.LightningScatterDelay = 10;
	world.Rules.LightningCellSpread = 10;
	world.Rules.LightningSeparation = 3;
	Cleanup cleanup;
	Game::IsActive = true;

	// Over after 50 frames from 100: frame 149 is no strike frame, at 151
	// (a scatter frame were the storm not over) it is asked to end and
	// nothing strikes.
	LightningStorm::Active = true;
	LightningStorm::StartTime = 100;
	LightningStorm::Duration = 50;
	LightningStorm::Coords = CellStruct{8, 8};
	Unsorted::CurrentFrame = 149;
	Randomizer const before = world.Scenario.Random;
	LightningStorm::Update();
	Check("storm: frame 149 neither strikes nor ends", !LightningStorm::TimeToEnd && cleanup.Count() == 0);
	Unsorted::CurrentFrame = 160;
	LightningStorm::Update();
	Check("storm: frame 160 is past the end", LightningStorm::TimeToEnd && cleanup.Count() == 0
		&& SameState(before, world.Scenario.Random));
	LightningStorm::TimeToEnd = false;
	Unsorted::CurrentFrame = 151;
	LightningStorm::Update();
	Check("storm: frame 151 is past the end", LightningStorm::TimeToEnd && cleanup.Count() == 0
		&& SameState(before, world.Scenario.Random));

	// Frame 180 (a multiple of 90 and of 10): a cloud over the centre,
	// then a scattered one: up to three tries for a cell up to 5 away
	// (X drawn first) that is legal and at least 3 cells from every cloud
	// (the one just made over the centre among them).
	LightningStorm::TimeToEnd = false;
	LightningStorm::Duration = -1;
	Unsorted::CurrentFrame = 180;
	Randomizer model = world.Scenario.Random;
	model.Random(); // the centre cloud's kind
	CellStruct expected{-1, -1};
	for (int tries = 0; tries < 3; ++tries) {
		short const x = static_cast<short>(8 + model.RandomRanged(-5, 5));
		short const y = static_cast<short>(8 + model.RandomRanged(-5, 5));
		int const distance = (x < 8 ? 8 - x : x - 8) + (y < 8 ? 8 - y : y - 8);
		if (distance >= 3 && MapClass::Instance.CoordinatesLegal(CellStruct{x, y})) {
			expected = CellStruct{x, y};
			model.Random(); // its cloud's kind
			break;
		}
	}
	LightningStorm::Update();
	AnimClass * const centre = cleanup.Made(0);
	AnimClass * const scattered = cleanup.Made(1);
	Check("storm: a cloud over the centre", centre != nullptr && centre->Location.X == 8 * 256 + 128
		&& centre->Location.Y == 8 * 256 + 128);
	if (expected.X >= 0) {
		Check("storm: a scattered cloud over the cell the model chose", cleanup.Count() == 2 && scattered != nullptr
			&& scattered->Location.X == expected.X * 256 + 128 && scattered->Location.Y == expected.Y * 256 + 128);
	} else {
		Check("storm: no scattered cloud after three failed tries", cleanup.Count() == 1);
	}
	Check("storm: the random numbers as the model drew them", SameState(model, world.Scenario.Random));

	// Frame 185: neither delay divides it.
	int const made = cleanup.Count();
	Randomizer const quiet = world.Scenario.Random;
	Unsorted::CurrentFrame = 185;
	LightningStorm::Update();
	Check("storm: frame 185 does nothing", cleanup.Count() == made && SameState(quiet, world.Scenario.Random));

	// Scattering alone (frame 190), with every cell within 5 of a cloud
	// too close: clouds over all of them. Three tries, no strike.
	LightningStorm::CloudsPresent.Count = 0;
	std::vector<Showing *> near;
	for (int y = 3; y <= 13; y += 2) {
		for (int x = 3; x <= 13; x += 2) {
			Showing * const cloud = new Showing(10, 0, CoordStruct{x * 256 + 128, y * 256 + 128, 0});
			near.push_back(cloud);
			LightningStorm::CloudsPresent.AddItem(&cloud->Anim);
		}
	}
	Randomizer tries = world.Scenario.Random;
	for (int i = 0; i < 6; ++i) {
		tries.RandomRanged(-5, 5);
	}
	Unsorted::CurrentFrame = 190;
	LightningStorm::Update();
	Check("storm: every cell too close, three tries and no cloud", cleanup.Count() == made
		&& SameState(tries, world.Scenario.Random));
	LightningStorm::CloudsPresent.Count = 0;
	for (Showing * cloud : near) {
		delete cloud;
	}
	ResetEffects();
	world.Reset();
}

// A booked storm counts down and starts at 0.
void TestUpdateDeferment()
{
	world.Reset();
	ResetEffects();
	UpdateSeams seams;
	LightningStorm::Deferment = 3;
	LightningStorm::Duration = 300;
	LightningStorm::Coords = CellStruct{6, 7};
	Unsorted::CurrentFrame = 400;
	LightningStorm::Update();
	Check("deferment: 3 counts down to 2", LightningStorm::Deferment == 2 && !LightningStorm::Active);
	LightningStorm::Deferment = 226;
	LightningStorm::Update();
	Check("deferment: 226 counts down to 225, no storm", LightningStorm::Deferment == 225 && !LightningStorm::Active);
	LightningStorm::Deferment = 1;
	LightningStorm::Update();
	Check("deferment: at 0 the storm starts now for its duration", LightningStorm::Deferment == 0
		&& LightningStorm::Active && LightningStorm::StartTime == 400 && LightningStorm::Duration == 300
		&& LightningStorm::Coords.X == 6 && LightningStorm::Coords.Y == 7 && seams.Relit.Count() == 1);
	ResetEffects();
	world.Reset();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	TestInit();
	TestNukeFlash();
	TestPrintMessages();
	TestPsyDomStart();
	TestPsyDomClone();
	TestPsyDomUpdate();
	TestStrike2();
	TestUpdateFlash();
	TestUpdateLists();
	TestUpdateStorm();
	TestUpdateDeferment();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
