#include "library/delta3.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "super/chronoscreeneffect.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/alpha6.h"
#include "library/beta4.h"
#include "library/library.h"
#include "runtime/fixes.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include "anim/animclass.h"
#include "capture/capturemanagerclass.h"
#include "ionblast/ionblastclass.h"
#include "map/cellspread.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "drawing/drawing.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "pending/seams_middle.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
#include "trigger/triggerimage.h"
#include "types/objecttypeclass.h"

// All of these globals start zeroed in the executable.
bool LightningStorm::Active = false;
int LightningStorm::Deferment = 0;
bool LightningStorm::TimeToEnd = false;
HouseClass * LightningStorm::Owner = nullptr;
// From the zero cell 0xA9F9F8 at startup (initializer 0x539560).
CellStruct LightningStorm::Coords{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa};
// Both start at -1 in the executable's data.
int LightningStorm::Duration = -1;
int LightningStorm::StartTime = -1;
DynamicVectorClass<AnimClass const *> & LightningStorm::CloudsManifesting = InitialValues::LightningStorm_CloudsManifesting;
DynamicVectorClass<AnimClass const *> & LightningStorm::CloudsPresent = InitialValues::LightningStorm_CloudsPresent;
DynamicVectorClass<AnimClass const *> & LightningStorm::BoltsPresent = InitialValues::LightningStorm_BoltsPresent;
unsigned NukeFlash::Status = 0;
// Both start at -1 in the executable's data.
int NukeFlash::StartTime = -1;
int NukeFlash::Duration = -1;
unsigned PsyDom::Status = 0;
// From the zero cell 0xA9F9F8 at startup (initializer 0x539570).
CellStruct PsyDom::Coords{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa};
AnimClass * PsyDom::Anim = nullptr;
HouseClass * PsyDom::Owner = nullptr;
int ChronoScreenEffect::Status = 0;
int ChronoScreenEffect::Duration = 0;          // 0xA9FA98
Surface * ChronoScreenEffect::Snapshot = nullptr; // 0xA9FA9C
float ChronoScreenEffect::TwistAngle = 0.0f;   // 0xA9FAA0
float ChronoScreenEffect::TwistSpeed = 0.0f;   // 0xA9FAA4
int ChronoScreenEffect::FullDuration = 0;      // 0xA9FAA8
bool ChronoScreenEffect::InputWasLocked = false; // 0xA9FAD1
AudioController ChronoScreenEffect::Sound;     // 0xA9F9B8
bool ChronoScreenEffect::DrawingSnapshot = false; // 0xA9FA94
Surface * ChronoScreenEffect::SavedComposite = nullptr; // 0xA9FAAC
int ChronoScreenEffect::TopStripHeight = 32; // 0x7F5BFC, initialized data

// gamemd 0x53A090 LightningStorm::RequestStop()
void LightningStorm::RequestStop()
{
	if (Active) {
		TimeToEnd = true;
	}
}

// gamemd 0x539760 LightningStorm::Clear() (?)
void LightningStorm::Clear()
{
	// Both cells from the zero cell (read at run time from 0xA9F9F8, which
	// nothing writes).
	CellStruct const zero{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa};
	PsyDom::Coords = zero; // 0xA9FA48
	Coords = zero;         // 0xA9F9CC
	Active = false;        // 0xA9FAB4
	NukeFlash::Status = 0; // 0xA9FABC
	StartTime = -1;            // 0x827FC0
	Duration = -1;             // 0x827FC4
	NukeFlash::StartTime = -1; // 0x827FC8
	NukeFlash::Duration = -1;  // 0x827FCC
	PsyDom::Status = 0;        // 0xA9FAC0
	PsyDom::Anim = nullptr;    // 0xA9FAC4
	PsyDom::Owner = nullptr;   // 0xA9FAC8
	Deferment = 0;             // 0xA9FAB8
	Owner = nullptr;           // 0xA9FACC
	// TimeToEnd (0xA9FAD0) is left as it is.
	CloudsManifesting.Clear(); // DynamicVectorClass::Clear in line
	CloudsPresent.Clear();
	BoltsPresent.Clear();
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	scenario->AmbientTarget = scenario->AmbientOriginal;     // +0x3530 from +0x3528
	if (ChronoScreenEffect::Snapshot != nullptr) {
		delete ChronoScreenEffect::Snapshot; // slot 0 with 1
	}
	ChronoScreenEffect::Duration = 0;         // 0xA9FA98
	ChronoScreenEffect::Snapshot = nullptr;   // 0xA9FA9C
	ChronoScreenEffect::Status = 0;           // 0xA9FAB0
	ScenarioClass::RecalcLighting(-1, -1, -1, false); // 0x53AD00
}

// gamemd 0x53B3F0 PsyDom::Empty() (?)
void PsyDom::Empty()
{
}

// gamemd 0x539EA0 LightningStorm::Set_Active(bool) (?)
void LightningStorm::Set_Active(bool active)
{
	Active = active; // 0xA9FAB4
}

// gamemd 0x53A0B0 LightningStorm::Stop_Now() (?)
void LightningStorm::Stop_Now()
{
	if (!Active) {
		return;
	}
	Active = false; // 0xA9FAB4
	Owner = nullptr; // 0xA9FACC
	Coords = CellStruct{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa}; // the zero cell, one dword
	ScenarioClass::UpdateLighting(); // 0x53C280, a tail jump
}

// gamemd 0x53A0E0 LightningStorm::HasDeferment()
bool LightningStorm::HasDeferment()
{
	if (!Active && Deferment < 1) {
		return false;
	}
	return true;
}

// gamemd 0x53A100 LightningStorm::IsActive() (?)
bool LightningStorm::IsActive()
{
	return Active;
}

// gamemd 0x53A110 NukeFlash::IsFadingIn()
bool NukeFlash::IsFadingIn()
{
	return Status == 1;
}

// gamemd 0x53A120 NukeFlash::IsFadingOut()
bool NukeFlash::IsFadingOut()
{
	return Status == 2;
}

// gamemd 0x53B400 PsyDom::Active()
bool PsyDom::Active()
{
	return Status != 0;
}

// gamemd 0x53B780 ChronoScreenEffect::Whiten(Surface *) (?)
void ChronoScreenEffect::Whiten(Surface * surface)
{
	if (Status != 3) { // 0xA9FAB0
		return;
	}
	int const width = surface->GetWidth();                     // slot 31
	int rows = surface->GetHeight() - TopStripHeight;          // slot 32; 0x7F5BFC
	int const skip = (surface->GetPitch() - 2 * width) / 2;    // slot 29; cdq, sub, sar: toward zero
	auto * pixel = static_cast<unsigned short *>(surface->Lock(0, 0)); // slot 23, unchecked
	int const ratio = Duration * 255 / FullDuration;           // 0xA9FA98, 0xA9FAA8; idiv
	unsigned const amount = static_cast<unsigned>(ratio) & 0xFFFFu;
	int const mode = Drawing::GetColorMode(); // 0x4BBC90
	// One channel brightened: c plus (full - c) * amount / 256, in the
	// word's arithmetic.
	auto const lift = [amount](unsigned c, unsigned full) {
		return static_cast<unsigned short>(static_cast<unsigned short>(((full - c) * amount) >> 8) + c);
	};
	for (; rows > 0; --rows) {
		for (int x = 0; x < width; ++x) {
			unsigned const c = *pixel;
			unsigned short out;
			if (mode == 1) {
				out = static_cast<unsigned short>((lift(c >> 11, 0x1F) << 11) | (lift((c & 0x7C0) >> 6, 0x1F) << 6)
					| lift(c & 0x3F, 0x3F));
			} else if (mode == 2) {
				out = static_cast<unsigned short>((lift(c >> 11, 0x1F) << 11) | (lift((c & 0x7E0) >> 5, 0x3F) << 5)
					| lift(c & 0x1F, 0x1F));
			} else {
				out = static_cast<unsigned short>((lift((c & 0x7C00) >> 10, 0x1F) << 10)
					| (lift((c & 0x3E0) >> 5, 0x1F) << 5) | lift(c & 0x1F, 0x1F));
			}
			*pixel++ = out;
		}
		pixel += skip;
	}
	surface->Unlock(); // slot 24
}

// gamemd 0x53BAD0 ChronoScreenEffect::Active()
bool ChronoScreenEffect::Active()
{
	return Status != 0;
}

// gamemd 0x53BAE0 ChronoScreenEffect::IsActive() (?)
bool ChronoScreenEffect::IsActive()
{
	return Status != 0;
}

namespace {

// The ambient light's countdown restarts with one frame left
// (ScenarioClass::AmbientTimer). The executable assigns a whole timer
// whose clock word (+0x124C) is uninitialised stack; that word carries no
// data (CDTimerClass::Clock) and is left as it is.
void RestartAmbientTimer(ScenarioClass * scenario)
{
	scenario->AmbientTimer.StartTime = Unsorted::CurrentFrame; // +0x1248
	scenario->AmbientTimer.TimeLeft = 1;                       // +0x1250
}

// The frame count of an animation's picture: its type (slot 34) and the
// type's picture (slot 39), Frames (+0x6).
int FramesOf(AnimClass const * anim)
{
	return anim->GetType()->GetImage()->Frames;
}

// A fade or storm timer (start frame, length; length -1 for none) that
// ran out before this frame.
bool Over(int startTime, int duration)
{
	return duration != -1 && startTime + duration < Unsorted::CurrentFrame; // 0xA8ED84
}

// The colour of the current player's lines: its colour scheme, 3 without a
// player.
int PlayerColor()
{
	return HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // 0xA83D4C; +0x16054
}

} // namespace

// gamemd 0x539EB0 LightningStorm::Start(int, int, CellStruct, HouseClass*)
void LightningStorm::Start(int duration, int deferment, CellStruct cell, HouseClass * owner)
{
	// The zero cell (0xA9F9F8) asks for a random place: kept as given when
	// it is legal itself, else drawn (the row first, then the column) until
	// a legal cell comes up.
	if (cell.X == InitialValues::g_a9f9f8 && cell.Y == InitialValues::g_a9f9fa) {
		while (!MapClass::Instance.CoordinatesLegal(cell)) { // 0x568300
			short const y = static_cast<short>(ScenarioClass::Instance->Random.RandomRanged(0, MapClass::Instance.MapCoordBounds.Bottom)); // +0x218; 0x87F918
			short const x = static_cast<short>(ScenarioClass::Instance->Random.RandomRanged(0, MapClass::Instance.MapCoordBounds.Right)); // 0x87F914
			cell = CellStruct{x, y};
		}
	}
	// Quirk kept: the place and the owner are taken before the test, so a
	// second call during a storm moves Coords and Owner of the running one.
	Coords = cell;
	Owner = owner;
	if (Active) {
		return;
	}
	if (deferment != 0) {
		// Only booked: the sooner start wins.
		if (Deferment == 0 || deferment <= Deferment) {
			Deferment = deferment;
		}
		Duration = duration;
		return;
	}
	RadarEventClass::Create(13, cell); // 0x65FA70; SuperweaponActivated
	Duration = duration;
	StartTime = Unsorted::CurrentFrame; // 0xA8ED84
	Active = true;
	bool jammed = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Lightning.RadarOutage=, .RadarOutageAffects=
		// (Ares 0.2).
		jammed = Library::Alpha5::Storm_Outage(Owner);
	}
	if (jammed) {
	} else {
		for (int i = 0; i < HouseClass::ArrayCount; ++i) { // 0xA80238
			HouseClass * const house = HouseClass::ArrayItems[i]; // 0xA8022C
			if (Owner != nullptr && Owner->IsAlliedWith(house)) { // 0x4F9A50
				continue;
			}
			if (house->Defeated || HouseClass::MuteSWLaunches != 0) { // +0x1F5; 0xA8B538
				continue;
			}
			house->CreateRadarOutage(duration); // 0x50BCD0
		}
	}
	if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
		HouseClass::CurrentPlayer->RecheckRadar = true; // +0x5779
	}
	ScenarioClass::UpdateLighting(); // 0x53C280
	if (RulesClass::Instance->LightningPrintText) { // +0x17B0
		int const color = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // +0x16054
		VocClass::PlayGlobal(RulesClass::Instance->StormSound, 0x2000, 1.0f, nullptr); // +0x730; 0x750920
		WideChar const * text;
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's
			// LightningText=.
			text = StringTable::LoadString(Library::Alpha5::Storm_Text("TXT_LIGHTNING_STORM"), nullptr,
				"D:\\ra2mdpost\\Ion.cpp", 0x213);
		} else {
			text = StringTable::LoadString("TXT_LIGHTNING_STORM", nullptr, "D:\\ra2mdpost\\Ion.cpp", 0x213); // 0x734E60
		}
		MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x4046, 0x96, false); // 0x5D3BA0 on 0xA8BC60
	}
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x53A140 LightningStorm::Strike(CellStruct)
void LightningStorm::Strike(CellStruct cell)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Lightning.Clouds= (Ares 0.2): none, no storm.
		if (Library::Alpha5::Storm_Without_Clouds()) {
			return;
		}
	}
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	// The cloud floats half the first bolt picture's height (toward zero)
	// above the ground, converted to leptons, plus a bridge's height on a
	// bridge cell (0xA9FA84) and the cell's level (0xA9FA90 a level).
	int z;
	bool placed = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Lightning.CloudHeight= (Ares 0.2).
		placed = Library::Alpha5::Storm_Cloud_Z(&z);
	}
	if (placed) {
	} else {
		SHPStruct const * const bolt = RulesClass::Instance->WeatherConBolts.Items[0]->GetImage(); // +0x2DC; slot 39
		z = TacticalClass::HeightFromPixels(bolt->Height / 2); // +0x4; 0x6D2120
	}
	if ((target->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
		z += InitialValues::g_a9fa84;
	}
	z += target->Level * InitialValues::g_a9fa90; // +0x11B, signed
	CoordStruct const where{cell.X * 256 + 128, cell.Y * 256 + 128, z};
	// Never true: X is a whole cell plus 128 leptons. Kept as written.
	if (where.X == InitialValues::g_a9fa30 && where.Y == InitialValues::g_a9fa34 && where.Z == InitialValues::g_a9fa38) {
		return;
	}
	// The cloud type by an unsigned remainder; an empty WeatherConClouds
	// divides by zero in the executable (a crash) and here.
	unsigned const pick = static_cast<unsigned>(ScenarioClass::Instance->Random.Random()) // 0x65C780
		% static_cast<unsigned>(RulesClass::Instance->WeatherConClouds.Count); // +0x2CC
	AnimTypeClass * const type = RulesClass::Instance->WeatherConClouds.Items[pick]; // +0x2C0
	// The executable adds a null pointer when the allocation fails; the
	// allocation does not fail here.
	AnimClass * const cloud = GameNew<AnimClass>(type, where, 0, 1, 0x600u, 0, false); // 0x421EA0
	CloudsManifesting.AddItem(cloud); // 0xA9FA60, inline AddItem
	CloudsPresent.AddItem(cloud);     // 0xA9F9D0
}

// gamemd 0x53A300 LightningStorm::Strike2(CoordStruct)
void LightningStorm::Strike2(CoordStruct coords)
{
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	CellClass * const cell = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730
	CoordStruct boltAt;
	cell->GetCellCoords(&boltAt); // 0x480A30
	bool unseen = false;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Lightning.Bolts= (Ares 0.2): none, the damage
		// without a bolt.
		unseen = Library::Alpha5::Storm_Without_Bolts();
	}
	if (unseen) {
	} else {
		// The bolt's type by an unsigned remainder; an empty WeatherConBolts
		// divides by zero in the executable (a crash) and here.
		unsigned const pick = static_cast<unsigned>(ScenarioClass::Instance->Random.Random()) // +0x218; 0x65C780
			% static_cast<unsigned>(rules->WeatherConBolts.Count); // +0x2E8
		AnimTypeClass * const boltType = rules->WeatherConBolts.Items[pick]; // +0x2DC
		// The executable lists a null bolt when the allocation fails; the
		// allocation does not fail here.
		AnimClass * const bolt = GameNew<AnimClass>(boltType, boltAt, 0, 1, 0x600u, 0, false); // 0x421EA0
		BoltsPresent.AddItem(bolt); // 0xA9FA18, inline AddItem
	}

	// The strike lands on the ground at the cell's centre: a bridge's
	// height (0xA9FA84) on a bridge head, plus the level's (0xA9FA90 each).
	int const level = cell->Level; // +0x11B, signed
	int z = level * InitialValues::g_a9fa90;
	if ((cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0) { // +0x140, 0x100
		z += InitialValues::g_a9fa84;
	}
	CoordStruct const where{cell->MapCoords.X * 256 + 128, cell->MapCoords.Y * 256 + 128, z}; // +0x24
	// Never true: X is a whole cell plus 128 leptons. Kept as written.
	if (where.X == InitialValues::g_a9fa30 && where.Y == InitialValues::g_a9fa34 && where.Z == InitialValues::g_a9fa38) {
		return;
	}
	if (rules->LightningSounds.Count > 0) { // +0x744
		unsigned const sound = static_cast<unsigned>(ScenarioClass::Instance->Random.Random())
			% static_cast<unsigned>(rules->LightningSounds.Count);
		VocClass::PlayAt(rules->LightningSounds.Items[sound], where, nullptr); // +0x738; 0x7509E0
	}
	int const damage = rules->LightningDamage; // +0x1798
	AnimTypeClass * const blast = MapClass::SelectDamageAnimation(damage, rules->LightningWarhead, cell->Land, where); // +0x17B4; +0xEC; 0x48A4F0
	// Made even without a type, as in the executable (whose Z adjustment
	// is asked once the allocation has succeeded).
	GameNew<AnimClass>(blast, where, 0, 1, 0x2600u, Game::GetExplosionZAdjust(where), false); // 0x48ACE0

	// What stood in the cell before the strike.
	ObjectClass * const building = cell->GetBuilding(); // 0x47C520
	ObjectClass * const techno = cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
	bool const onInfantry = techno != nullptr && techno->WhatAmI() == AbstractType::Infantry; // slot 11
	// An empty cell of road, rock, wall or weeds counts as hit (the
	// executable's table at 0x53A6A8).
	bool bareGround = false;
	if (building == nullptr && techno == nullptr) {
		switch (cell->Land) {
		case LandType::Road:
		case LandType::Rock:
		case LandType::Wall:
		case LandType::Weeds:
			bareGround = true;
			break;
		default:
			break;
		}
	}
	MapClass::FlashbangWarheadAt(damage, rules->LightningWarhead, where, false, 0u); // 0x48A620
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 LightningRod.Modifier= (Ares 0.2): a rod's damage.
		Library::Gamma2::Lightning_Damage(true);
	}
	MapClass::DamageArea(where, damage, nullptr, rules->LightningWarhead, true, Owner); // 0x489280; 0xA9FACC
	if constexpr (Library::Points) {
		Library::Gamma2::Lightning_Damage(false);
		// LIBRARY Beta4 (NPatch Extended): the warhead's shake.
		Library::Beta4::Warhead_Shake(rules->LightningWarhead, where);
	}
	// The strike changed the cell when its building, its nearest techno
	// or its level is another now; otherwise bare ground decides.
	bool const changed = cell->GetBuilding() != building
		|| cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) != techno
		|| cell->Level != level
		|| bareGround;
	if (onInfantry || !changed) {
		return;
	}
	int fewest = 2;
	int most = 4;
	TypeList<AnimTypeClass *> const * debris = &rules->MetallicDebris; // +0x13C
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Lightning.DebrisMin=, .DebrisMax=, .Debris=
		// (Ares 0.2).
		Library::Alpha5::Storm_Debris_Range(&fewest, &most);
		debris = Library::Alpha5::Storm_Debris(debris);
	}
	int const pieces = ScenarioClass::Instance->Random.RandomRanged(fewest, most); // 0x65C7E0
	for (int i = 0; i < pieces; ++i) {
		// The executable draws the type only once the allocation has
		// succeeded, which it always does here.
		int const index = ScenarioClass::Instance->Random.RandomRanged(0, debris->Count - 1); // +0x14C
		GameNew<AnimClass>(debris->Items[index], where, 0, 1, 0x600u, 0, false); // +0x140
	}
}

// gamemd 0x53A6C0 LightningStorm::Update()
void LightningStorm::Update()
{
	// The nuke flash's fades end on their timers: fading in turns to
	// fading out (FadeOut's body, inline), fading out to nothing.
	if (NukeFlash::Status == 1) { // 0xA9FABC
		if (Over(NukeFlash::StartTime, NukeFlash::Duration)) { // 0x827FC8, 0x827FCC
			NukeFlash::FadeOut();
		}
	} else if (NukeFlash::Status == 2) {
		if (Over(NukeFlash::StartTime, NukeFlash::Duration)) {
			NukeFlash::Status = 0;
		}
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha2 NewDominator (1.05): a clone's values in the
		// rules' place while its run steps.
		Library::Alpha2::Swap_Dominator_Rules(true);
	}
	PsyDom::Update();             // 0x53AF40
	if constexpr (Library::Points) {
		Library::Alpha2::Swap_Dominator_Rules(false);
	}
	ChronoScreenEffect::Update(); // 0x53B560

	// A bolt from the middle of its animation on is no longer present.
	for (int i = BoltsPresent.Count - 1; i >= 0; --i) { // 0xA9FA28
		AnimClass const * const bolt = BoltsPresent.Items[i];
		if (bolt->Animation.Value >= FramesOf(bolt) / 2) { // +0xAC
			BoltsPresent.RemoveItem(i); // inline
		}
	}
	// A forming cloud past the middle of its animation strikes where it is.
	for (int i = CloudsManifesting.Count - 1; i >= 0; --i) { // 0xA9FA70
		AnimClass const * const cloud = CloudsManifesting.Items[i];
		if (cloud->Animation.Value > FramesOf(cloud) / 2) {
			CoordStruct at;
			Strike2(*cloud->GetCoords(&at)); // slot 18
			CloudsManifesting.RemoveItem(i);
		}
	}
	if (CloudsPresent.Count > 0) { // 0xA9F9E0
		// A cloud on its last frame is gone.
		for (int i = CloudsPresent.Count - 1; i >= 0; --i) {
			AnimClass const * const cloud = CloudsPresent.Items[i];
			if (cloud->Animation.Value >= FramesOf(cloud) - 1) {
				CloudsPresent.RemoveItem(i);
			}
		}
	} else if (TimeToEnd) {
		// The last cloud has gone: a storm asked to end is over.
		if (Active) {
			Active = false;
			Owner = nullptr;
			Coords = CellStruct{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa}; // the zero cell
			ScenarioClass::UpdateLighting(); // 0x53C280
		}
		TimeToEnd = false;
	}

	if (Active && !TimeToEnd) {
		if (Over(StartTime, Duration)) { // 0x827FC0, 0x827FC4
			TimeToEnd = true;
			return;
		}
		// The divisions are signed; a delay of 0 divides by zero in the
		// executable (a crash) and here.
		if (Unsorted::CurrentFrame % RulesClass::Instance->LightningHitDelay == 0) { // +0x17A0
			Strike(Coords);
		}
		if (Unsorted::CurrentFrame % RulesClass::Instance->LightningScatterDelay != 0) { // +0x17A4
			return;
		}
		// Three tries for a cell up to half the spread away (an arithmetic
		// shift) on either axis, X drawn first; each X and Y wraps as a
		// short. The cell must be legal and at least LightningSeparation
		// cells (the sum of both distances) from every cloud present, the
		// cloud's cell its position divided by 256 toward zero.
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Lightning.ScatterCount= (Ares 0.2): the clouds
			// past this one.
			Library::Alpha5::Storm_Scatter_More();
		}
		int const spread = RulesClass::Instance->LightningCellSpread >> 1; // +0x17A8
		for (int tries = 3; tries > 0; --tries) {
			CellStruct cell = Coords;
			cell.X = static_cast<short>(cell.X + ScenarioClass::Instance->Random.RandomRanged(-spread, spread));
			cell.Y = static_cast<short>(cell.Y + ScenarioClass::Instance->Random.RandomRanged(-spread, spread));
			bool tooClose = false;
			for (int j = 0; j < CloudsPresent.Count; ++j) {
				CoordStruct at;
				CloudsPresent.Items[j]->GetCoords(&at); // slot 18
				int const dx = cell.X - static_cast<short>(at.X / 256);
				int const dy = cell.Y - static_cast<short>(at.Y / 256);
				if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < RulesClass::Instance->LightningSeparation) { // +0x17AC
					tooClose = true;
					break;
				}
			}
			if (MapClass::Instance.CoordinatesLegal(cell) && !tooClose) { // 0x568300
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 LightningRod= (Ares 0.2): a rod close by
					// draws the cloud.
					cell = Library::Gamma2::Rod_Cell(cell);
				}
				Strike(cell);
				return;
			}
		}
		return;
	}

	// A booked storm counts down; it starts at 0 and warns every 225
	// frames before.
	if (Deferment <= 0) { // 0xA9FAB8
		return;
	}
	--Deferment;
	if (Deferment == 0) {
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Message.Activate= (Ares 0.2): the storm strikes.
			Library::Gamma2::Storm_Activated();
		}
		Start(Duration, 0, Coords, Owner); // 0x539EB0
		return;
	}
	if (Deferment % 225 != 0 || !RulesClass::Instance->LightningPrintText) { // +0x17B0
		return;
	}
	int const color = PlayerColor();
	VoxClass::Play("EVA_LightningStormCreated", -1, -1); // 0x752700
	WideChar const * text;
	if constexpr (Library::Points) {
		// LIBRARY Alpha7 LStormText2 (CE): a clone's own.
		text = StringTable::LoadString(Library::Alpha5::Storm_Text2("TXT_LIGHTNING_STORM_APPROACHING"), nullptr,
			"D:\\ra2mdpost\\Ion.cpp", 0x3CE);
	} else {
		text = StringTable::LoadString("TXT_LIGHTNING_STORM_APPROACHING", nullptr,
			"D:\\ra2mdpost\\Ion.cpp", 0x3CE); // 0x734E60
	}
	MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x46, 0x96, false); // 0x5D3BA0 on 0xA8BC60
}

// gamemd 0x53AB50 LightningStorm::Init()
void LightningStorm::Init()
{
	ScenarioClass::UpdateLighting(); // 0x53C280
	// Unchecked: without a player the executable writes through null (a
	// crash), and so does this.
	HouseClass::CurrentPlayer->RecheckRadar = true; // 0xA83D4C; +0x5779
}

// gamemd 0x53AB70 NukeFlash::FadeIn()
void NukeFlash::FadeIn()
{
	Status = 1;
	Duration = 30;
	StartTime = Unsorted::CurrentFrame;
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	RestartAmbientTimer(scenario); // +0x1248
	scenario->AmbientTarget = scenario->NukeAmbient; // +0x3530 = +0x3560
	LightingTint const * tintAt = &scenario->NukeLighting.Tint; // +0x3564
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Light.* (Ares 0.2): the nuke's own lighting.
		scenario->AmbientTarget = Library::Gamma2::Super_Ambient(0, scenario->NukeAmbient);
		if (LightingStruct const * const own = Library::Gamma2::Super_Lighting(0)) {
			tintAt = &own->Tint;
		}
	}
	// Each tint component times ten, as value * 1000 / 100 in 32-bit
	// arithmetic (the product wraps, the division is signed).
	auto const tenfold = [](int value) {
		return static_cast<int>(static_cast<unsigned>(value) * 1000u) / 100;
	};
	LightingTint const & tint = *tintAt;
	ScenarioClass::RecalcLighting(tenfold(tint.Red), tenfold(tint.Green), tenfold(tint.Blue), true); // 0x53AD00
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x53AC50 NukeFlash::FadeOut()
void NukeFlash::FadeOut()
{
	Status = 2;
	Duration = 15;
	StartTime = Unsorted::CurrentFrame;
	ScenarioClass::UpdateLighting(); // 0x53C280
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x53AE00 LightningStorm::PrintMessage()
void LightningStorm::PrintMessage()
{
	WideChar const * const text = StringTable::LoadString("Msg:LightningStormActive", nullptr,
		"D:\\ra2mdpost\\Ion.cpp", 0x463); // 0x734E60
	MessageListClass::Instance.AddMessage(nullptr, 0, text, PlayerColor(), 0x4046, 0x96, false); // 0x5D3BA0 on 0xA8BC60
}

// gamemd 0x53AE50 PsyDom::Start(HouseClass*, CellStruct)
void PsyDom::Start(HouseClass * owner, CellStruct coords)
{
	RulesClass const * const rules = RulesClass::Instance;
	if (rules->DominatorFirstAnim == nullptr || rules->DominatorSecondAnim == nullptr) { // +0x2FC, +0x300
		return;
	}
	Owner = owner;   // 0xA9FAC8
	Coords = coords; // 0xA9FA48
	CoordStruct centre;
	MapClass::Instance.GetCellAt(Coords)->GetCoords(&centre); // 0x5657A0; slot 18
	int height = 750;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Dominator.FirstAnimHeight= (Ares 0.2).
		height = Library::Alpha2::Dominator_Anim_Height(false, height);
	}
	CoordStruct const where{centre.X, centre.Y, centre.Z + height};
	// The executable keeps null when the allocation fails; it does not
	// fail here.
	Anim = GameNew<AnimClass>(rules->DominatorFirstAnim, where, 0, 1, 0x600u, 0, false); // 0x421EA0
	Status = 1;
	// The timer's clock word gets whatever the stack holds there (the
	// centre's Y); it carries no data and is not written here.
	RestartAmbientTimer(ScenarioClass::Instance); // +0x1248
	ScenarioClass::UpdateLighting(); // 0x53C280
}

// gamemd 0x53AF40 PsyDom::Update()
void PsyDom::Update()
{
	// The animation is read without a null test in states 2 to 4: a
	// failed allocation would fault in the executable; it cannot fail
	// here.
	switch (Status) {
	case 1:
		Status = 2;
		return;
	case 2: {
		// Fires once frame / frames reaches DominatorFireAtPercentage *
		// 0.01, both on the x87 (fild / fidiv, fild / fmul, fcompp): the
		// test is "not above", so an unordered result fires too. With no
		// frames the quotient is +inf (fires), -inf for a negative frame
		// (does not) or NaN for frame 0 (fires).
		int const frame = Anim->Animation.Value; // +0xAC
		int const frames = Anim->Type->GetImage()->Frames; // +0xC8; slot 39; +0x6
		double const share = FPU::Chop_Multiply(RulesClass::Instance->DominatorFireAtPercentage, 0.01); // +0x304; 0x7E3808
		bool fire;
		if (frames == 0) {
			fire = frame >= 0;
		} else {
			fire = !(share > FPU::Chop_Divide(frame, frames));
		}
		if (fire) {
			Status = 3;
			Fire(); // 0x53B080
		}
		return;
	}
	case 3:
		if (Anim->Type->GetImage()->Frames - Anim->Animation.Value <= 10) {
			Status = 4;
		}
		return;
	case 4:
		if (Anim->Type->GetImage()->Frames - Anim->Animation.Value <= 1) {
			Status = 5;
			Coords = CellStruct{InitialValues::g_a9f9f8, InitialValues::g_a9f9fa}; // the zero cell
			Anim = nullptr;
			ScenarioClass::UpdateLighting(); // 0x53C280
		}
		return;
	case 5:
		if (ScenarioClass::Instance->AmbientTarget == ScenarioClass::Instance->AmbientCurrent) { // +0x3530, +0x352C
			Status = 0;
		}
		return;
	default:
		return;
	}
}

// gamemd 0x53B080 PsyDom::Fire()
void PsyDom::Fire()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	RulesClass * const rules = RulesClass::Instance; // 0x8871E0
	// An ion blast that shows only the impact, at the cell's centre (slot
	// 18 of the cell).
	CoordStruct centre;
	map.GetCellAt(Coords)->GetCoords(&centre); // 0xA9FA48
	bool ripple = true;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Dominator.Ripple= (Ares 0.2).
		ripple = Library::Alpha2::Dominator_Ripple();
	}
	if (ripple) {
		IonBlastClass * const blast = new (std::nothrow) IonBlastClass(centre); // 0x14 bytes, 0x53CB10
		bool made = true;
		if constexpr (Fixes::Enabled) {
			// FIX PsyDomBlastAllocNull: when the blast's allocation fails the
			// executable writes its flag through null (a fault); this makes
			// nothing then.
			made = blast != nullptr;
		}
		if (made) {
			blast->DisableIonBeam = 1; // +0x10
		}
	}
	map.GetCellAt(Coords)->GetCoords(&centre);
	int lift = 0;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 Dominator.SecondAnimHeight= (Ares 0.2).
		lift = Library::Alpha2::Dominator_Anim_Height(true, 0);
		centre.Z += lift;
	}
	Anim = GameNew<AnimClass>(rules->DominatorSecondAnim, centre, 0, 1, 0x600u, 0, false); // +0x300; 0x421EA0; 0xA9FAC4
	if constexpr (Library::Points) {
		centre.Z -= lift;
	}
	bool hurt = true;
	if constexpr (Library::Points) {
		// LIBRARY Gamma2 SW.Damage= (Ares 0.2): 0 or lower deals none.
		hurt = Library::Alpha2::Dominator_Damages();
	}
	if (hurt) {
		// Quirk kept: the damage is dealt in the name of the lightning storm's
		// house (0xA9FACC), not the dominator's (0xA9FAC8).
		// LIBRARY Beta4 fix 80 (NPatch Extended): the dominator's house.
		map.DamageArea(centre, rules->DominatorDamage, nullptr, rules->DominatorWarhead, true,
			Library::Points ? Library::Beta4::Dominator_House(PsyDom::Owner, LightningStorm::Owner)
							: LightningStorm::Owner); // +0x30C, +0x2F8; 0x489280
		if constexpr (Library::Points) {
			// LIBRARY Beta4 (NPatch Extended): the warhead's shake.
			Library::Beta4::Warhead_Shake(rules->DominatorWarhead, centre);
		}
	}

	// The capture: the cells within DominatorCaptureRange (at most 10) of
	// the target cell, ring by ring, the count read from the table
	// unchecked below.
	int range = rules->DominatorCaptureRange; // +0x308
	if (range >= 10) {
		range = 10;
	}
	int cells = 0;
	if constexpr (Fixes::Enabled) {
		// FIX PsyDomRangeBelowZero: for a negative range the executable
		// reads the word before the count table (0x7ED3D0: garbage, a
		// count of cells to walk); this catches nothing then.
		if (range >= 0) {
			cells = CellSpread::NumCells[range];
		}
	} else {
		cells = CellSpread::NumCells[range]; // 0x7ED3D0
	}
	if constexpr (Library::Points) {
		// LIBRARY Alpha3 DomCapture (1.06): a clone's run that captures
		// nothing.
		if (!Library::Alpha2::Dominator_Captures()) {
			cells = 0;
		}
	}
	DynamicVectorClass<TechnoClass *> caught; // grows by 10
	for (int i = 0; i < cells; ++i) {
		CellStruct const & offset = Unsorted::CellSpreadTable[i]; // 0xABD490
		CellStruct const cell{static_cast<short>(offset.X + Coords.X), static_cast<short>(offset.Y + Coords.Y)};
		// From the techno FindTechnoNearestTo picks (nearest the cell's
		// corner), along the chain; quirk kept: the walk stops at the
		// first object that is no techno.
		ObjectClass * object = map.GetCellAt(cell)->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr); // 0x47C3D0
		while (object != nullptr) {
			TechnoClass * const techno = static_cast<TechnoClass *>(object);
			bool catchable = techno->WhatAmI() != AbstractType::Building           // slot 11
				&& !techno->GetTechnoType()->ImmuneToPsionics                        // slot 33; +0xD35
				&& !techno->IsIronCurtained()                                        // slot 88
				&& !techno->GetTechnoType()->BalloonHover                            // +0xD6A
				&& !techno->IsInAir();                                               // slot 21
			if constexpr (Library::Points) {
				// LIBRARY Alpha6 DomCaptureAll, DomCaptureBuildings (1.08 SE):
				// a clone's catch takes the psionic-immune and buildings.
				catchable = Library::Alpha6::Dominator_Catchable(techno, catchable);
				// Gamma2 Dominator.Capture*=, SW.AffectsHouse=,
				// SW.AffectsTarget= (Ares 0.2).
				catchable = Library::Alpha2::Dominator_Catches(techno, catchable);
			}
			if (catchable) {
				// LIBRARY Delta6 (Phobos 0.5's fix): the player's selection
				// survives the release to the first owner and the catch.
				[[maybe_unused]] bool const wasSelected = techno->IsSelected; // +0x83
				if (techno->MindControlledBy != nullptr) { // +0x2C0
					// The controller's capture manager lets it go.
					CaptureManagerClass * const manager = techno->MindControlledBy->CaptureManager; // +0x2BC
					bool free = true;
					if constexpr (Fixes::Enabled) {
						// FIX PsyDomNoCaptureManager: the executable calls
						// the controller's capture manager unchecked
						// (through null for a controller without one: a
						// fault); this lets nothing go then.
						free = manager != nullptr;
					}
					if (free) {
						manager->FreeUnit(techno); // 0x471FF0
					}
				}
				techno->SetOwningHouse(Owner, true); // slot 245; 0xA9FAC8
				if constexpr (Library::Points) {
					Library::Delta6::Keep_Selected(techno, wasSelected);
				}
				bool permanent = true;
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 Dominator.PermanentCapture= (Ares 0.2).
					permanent = Library::Alpha2::Dominator_Permanent();
				}
				techno->MindControlledByAUnit = permanent; // +0x2C4
				CoordStruct where;
				int offsetZ = techno->GetTechnoType()->MindControlRingOffset; // +0x60C
				if constexpr (Library::Points) {
					// LIBRARY Delta6 [AudioVisual] MindControlRingOffset= (Phobos 0.5).
					offsetZ = Library::Delta6::Ring_Offset(techno->GetTechnoType(), offsetZ);
				}
				techno->GetCoords(&where); // slot 18
				where.Z += offsetZ;
				AnimTypeClass * ringType = rules->PermaControlledAnimationType; // +0x324
				if constexpr (Library::Points) {
					// LIBRARY Gamma2 Dominator.ControlAnim= (Ares 0.2).
					ringType = Library::Alpha2::Dominator_Control_Anim(ringType);
				}
				AnimClass * const ring = GameNew<AnimClass>(ringType, where, 0, 1, 0x600u, 0, false);
				techno->MindControlRingAnim = ring; // +0x2C8
				if constexpr (Library::Points) {
					// LIBRARY Delta3 (Phobos 0.3): kept for an uncloak.
					Library::Delta3::Note_Ring(techno, ring, offsetZ, false);
				}
				if (ring != nullptr) {
					ring->SetOwnerObject(techno); // 0x424B50
				}
				caught.AddItem(techno); // inlined; one the vector cannot take is left out
			}
			ObjectClass * const next = object->NextObject; // +0x30
			object = next != nullptr && (next->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0 ? next : nullptr; // +0x14
		}
	}
	// A computer player's catch goes hunting, the last caught first.
	if (!Owner->IsControlledByHuman()) { // 0x50B730
		for (int i = caught.Count - 1; i >= 0; --i) {
			caught.Items[i]->QueueMission(Mission::Hunt, false); // slot 122
		}
	}
}

// gamemd 0x53B410 PsyDom::PrintMessage()
void PsyDom::PrintMessage()
{
	WideChar const * const text = StringTable::LoadString("Msg:DominatorActive", nullptr,
		"D:\\ra2mdpost\\Ion.cpp", 0x53B); // 0x734E60
	MessageListClass::Instance.AddMessage(nullptr, 0, text, PlayerColor(), 0x4046, 0x96, false); // 0x5D3BA0 on 0xA8BC60
}

#include "audio/audiocontroller.h"
#include "graphics/surface.h"

#include <new>

// gamemd 0x53BAF0 ChronoScreenEffect::Take_Snapshot() (?)
void ChronoScreenEffect::Take_Snapshot()
{
	if (Snapshot != nullptr) { // 0xA9FA9C
		delete Snapshot; // slot 0 with 1
		Snapshot = nullptr;
	}
	// As in Start: operator new(0x24) and the DSurface constructor
	// (0x4BA5A0) with the composite surface's size (its height asked
	// first), in system memory.
	int const height = DSurface::Composite->GetHeight(); // 0x88731C; slot 32
	int const width = DSurface::Composite->GetWidth();   // slot 31
	Snapshot = GameNew<DSurface>(width, height, true, false);
	if constexpr (Fixes::Enabled) {
		// FIX ChronoSnapshotAllocNull: the executable copies into the new
		// surface through null when it could not be made (a fault); this
		// copies nothing then.
		if (Snapshot == nullptr) {
			TwistAngle = 0.0f;
			TwistSpeed = 0.0f;
			return;
		}
	}
	Snapshot->CopyFromWhole(DSurface::Composite, false, true); // slot 1
	TwistAngle = 0.0f; // 0xA9FAA0
	TwistSpeed = 0.0f; // 0xA9FAA4
}

// gamemd 0x53BB80 ChronoScreenEffect::Free_Snapshot() (?)
void ChronoScreenEffect::Free_Snapshot()
{
	if (Snapshot != nullptr) { // 0xA9FA9C
		delete Snapshot; // slot 0 with 1
	}
	Snapshot = nullptr;
}

// gamemd 0x53B460 ChronoScreenEffect::Start(int)
void ChronoScreenEffect::Start(int duration)
{
	if (duration <= 0) {
		return;
	}
	if (Snapshot != nullptr) { // 0xA9FA9C
		delete Snapshot; // slot 0 with 1
		Snapshot = nullptr;
	}
	// operator new(0x24) and the DSurface constructor (0x4BA5A0) with the
	// composite surface's size (its height asked first), in system memory.
	int const height = DSurface::Composite->GetHeight(); // 0x88731C; slot 32
	int const width = DSurface::Composite->GetWidth();   // slot 31
	Snapshot = GameNew<DSurface>(width, height, true, false);
	// The original copies into the surface without testing it (null when
	// the allocation failed); nothing is copied here then.
	if (Snapshot != nullptr) {
		Snapshot->CopyFromWhole(DSurface::Composite, false, true); // slot 1
	}
	TwistAngle = 0.0f;   // 0xA9FAA0
	TwistSpeed = 0.0f;   // 0xA9FAA4
	Duration = duration; // 0xA9FA98
	FullDuration = duration; // 0xA9FAA8
	Status = 1;          // 0xA9FAB0
	Audio::StopEffects(); // 0x406E80
	VoxClass::Stop(true); // 0x7529A0
	// The constructor (0x405BE0) over the handle, nothing stopped first.
	// It does not write the last word; the C++ constructor would, so it is
	// kept.
	unsigned const unused = Sound.Unused;
	new (&Sound) AudioController(); // 0xA9F9B8
	Sound.Unused = unused;
	VocClass::PlayGlobal(RulesClass::Instance->LetsDoTheTimeWarpOutAgain, 0x2000, 1.0f, &Sound); // rules +0x284; 0x750920
	VocClass::SetVoicesEnabled(false); // 0x7518C0
	InputWasLocked = ScenarioClass::Instance->UserInputLocked; // 0xA9FAD1; 0xA8B230 +0x35A2
	ScenarioClass::LockUserInput(); // 0x684240
	VoxClass::Disable();            // 0x753570
}

#include "drawing/drawing.h"

#include "graphics/surface.h"

#include <climits>

namespace {

// fistp DWORD under the game's rounding (toward zero); NaN and values out
// of range give the x87's "indefinite" 0x80000000.
int FistpChop(float value)
{
	if (!(value > -2147483648.0f && value < 2147483648.0f)) {
		return INT_MIN;
	}
	return static_cast<int>(value);
}

// The twist's frame: half the width and height (signed halves, as floats)
// and the square of the corner's distance (stored as a float).
struct TwistFrame
{
	TwistFrame(int width, int height)
		: HalfWidth(static_cast<float>(width / 2)), HalfHeight(static_cast<float>(height / 2)),
		  Radius2(FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(HalfHeight, HalfHeight), FPU::Chop_Multiply(HalfWidth, HalfWidth))))
	{
	}
	float HalfWidth;
	float HalfHeight;
	float Radius2;
};

// Where the twist brings the pixel (x, y) from: `yy` is y * y stored as a
// float (once a row). DrawTwist multiplies the angle in last ((t * t) *
// angle), DrawTwist565 first ((angle * t) * t). Every step is an x87
// double operation, chopped; the coordinates are stored as floats, then
// truncated (fistp) and clamped to the rectangle.
void TwistSource(float x, float y, float yy, TwistFrame const & frame, bool angleFirst, int width, int height,
	int & sourceX, int & sourceY)
{
	double t = FPU::Chop_Add(FPU::Chop_Multiply(x, x), yy);
	t = FPU::Chop_Divide(t, frame.Radius2);
	t = FPU::Chop_Subtract(1.0, t); // 0x7E2AC8
	t = FPU::Chop_Multiply(t, 5.0); // 0x7EAA00
	double const angle = angleFirst ? FPU::Chop_Multiply(FPU::Chop_Multiply(ChronoScreenEffect::TwistAngle, t), t)
		: FPU::Chop_Multiply(FPU::Chop_Multiply(t, t), ChronoScreenEffect::TwistAngle); // 0xA9FAA0
	float const a = FPU::Chop_To_Float(angle);
	float const c = Math::cosf(a); // 0x4CB1A0
	float const s = Math::sinf(a); // 0x4CB150
	float const px = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(c, x), FPU::Chop_Multiply(s, y)), frame.HalfWidth));
	int column = FistpChop(px);
	float const py = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Subtract(FPU::Chop_Multiply(c, y), FPU::Chop_Multiply(s, x)), frame.HalfHeight));
	int row = FistpChop(py);
	if (column < 0) {
		column = 0;
	} else if (column >= width) {
		column = width - 1;
	}
	if (row < 0) {
		row = 0;
	} else if (row >= height) {
		row = height - 1;
	}
	sourceX = column;
	sourceY = row;
}

// One channel faded toward its maximum: c + ((max - c) * alpha >> 8)
// (signed products and shifts, as the executable's).
int Fade(int channel, int maximum, int alpha)
{
	return (((maximum - channel) * alpha) >> 8) + channel;
}

enum class TwistLayout
{
	Bits555, // any other colour mode
	Bits556, // mode 1, as the executable reads it
	Bits565, // mode 2 (DrawTwist565)
};

unsigned short FadePixel(unsigned short pixel, int alpha, TwistLayout layout)
{
	int const p = pixel;
	switch (layout) {
	case TwistLayout::Bits556:
		return static_cast<unsigned short>((Fade(p >> 11, 0x1F, alpha) << 11) | (Fade((p >> 6) & 0x1F, 0x1F, alpha) << 6)
			| Fade(p & 0x3F, 0x3F, alpha));
	case TwistLayout::Bits565:
		return static_cast<unsigned short>((Fade(p >> 11, 0x1F, alpha) << 11) | (Fade((p >> 5) & 0x3F, 0x3F, alpha) << 5)
			| Fade(p & 0x1F, 0x1F, alpha));
	case TwistLayout::Bits555:
	default:
		return static_cast<unsigned short>((Fade((p >> 10) & 0x1F, 0x1F, alpha) << 10)
			| (Fade((p >> 5) & 0x1F, 0x1F, alpha) << 5) | Fade(p & 0x1F, 0x1F, alpha));
	}
}

// The pixel walk the three layouts share (DrawTwist's two in line, the
// third in DrawTwist565): rows from -hh, columns from -hw, each a float
// grown by 1.0 (stored as a float).
void TwistPixels(unsigned short * target, unsigned short const * source, int alpha, int width, int height, int targetSkip,
	int sourcePitch, TwistLayout layout)
{
	TwistFrame const frame(width, height);
	float y = -frame.HalfHeight;
	for (int rows = height; rows > 0; --rows) {
		if (width > 0) {
			float const yy = FPU::Chop_To_Float(FPU::Chop_Multiply(y, y));
			float x = -frame.HalfWidth;
			for (int columns = width; columns > 0; --columns) {
				int sourceX = 0;
				int sourceY = 0;
				TwistSource(x, y, yy, frame, layout == TwistLayout::Bits565, width, height, sourceX, sourceY);
				x = FPU::Chop_To_Float(FPU::Chop_Add(x, 1.0));
				*target++ = FadePixel(source[sourceY * sourcePitch + sourceX], alpha, layout);
			}
		}
		y = FPU::Chop_To_Float(FPU::Chop_Add(y, 1.0));
		target += targetSkip;
	}
}

} // namespace

// gamemd 0x53C0A0 ChronoScreenEffect::DrawTwist565(unsigned short *, unsigned short const *, unsigned, int, int, int, int) (?)
void ChronoScreenEffect::DrawTwist565(unsigned short * target, unsigned short const * source, unsigned alpha, int width,
	int height, int targetSkip, int sourcePitch)
{
	TwistPixels(target, source, static_cast<int>(alpha & 0xFFFFu), width, height, targetSkip, sourcePitch,
		TwistLayout::Bits565);
}

// gamemd 0x53BBA0 ChronoScreenEffect::DrawTwist(bool) (?)
void ChronoScreenEffect::DrawTwist(bool back)
{
	if constexpr (Fixes::Enabled) {
		// FIX ChronoTwistNoSnapshot: the executable reads the snapshot
		// (0xA9FA9C) unchecked, through null when its DSurface could not
		// be made (a fault); this draws nothing then.
		if (Snapshot == nullptr) {
			return;
		}
	}
	Surface * const composite = DSurface::Composite; // 0x88731C
	int const width = Snapshot->GetWidth();          // slot 31
	int const height = Snapshot->GetHeight() - TopStripHeight; // slot 32; 0x7F5BFC
	int const bytes = Snapshot->GetBytesPerPixel();  // slot 28
	// Signed divisions by the bytes per pixel (both are 16-bit surfaces
	// in the game).
	int sourcePitch = 0;
	int targetSkip = 0;
	bool divide = true;
	if constexpr (Fixes::Enabled) {
		// FIX ChronoTwistZeroBytes: the executable divides the pitches by
		// the snapshot's bytes per pixel unchecked (an integer divide by
		// zero for a surface of 0 bytes: a fault); this takes both as 0.
		divide = bytes != 0;
	}
	if (divide) {
		sourcePitch = Snapshot->GetPitch() / bytes; // slot 29
		targetSkip = (composite->GetPitch() - bytes * width) / bytes;
	}
	auto * const target = static_cast<unsigned short *>(composite->Lock(0, 0)); // slot 23
	auto const * const source = static_cast<unsigned short const *>(Snapshot->Lock(0, 0));
	if (target != nullptr && source != nullptr) {
		// The twist from 0, grown frame by frame in the x87 registers.
		double speed = 0.0; // 0x7E1748
		double angle = 0.0;
		TwistSpeed = 0.0f;
		TwistAngle = 0.0f;
		int const steps = back ? Duration : FullDuration - Duration; // 0xA9FA98, 0xA9FAA8
		if (steps > 0) {
			for (int i = steps; i != 0; --i) {
				speed = FPU::Chop_Add(speed, 0.002); // 0x7EC008
				angle = FPU::Chop_Add(angle, speed);
			}
			TwistAngle = FPU::Chop_To_Float(angle);
			TwistSpeed = FPU::Chop_To_Float(speed);
		}
		// FIX ChronoTwistZeroDuration: the executable divides by a
		// FullDuration of 0 (Start never leaves one; an integer divide
		// error); this fades by 0 then.
		int const alpha = Fixes::Enabled && FullDuration == 0 ? 0 : steps * 255 / FullDuration;
		switch (Drawing::GetColorMode()) { // 0x4BBC90
		case 1:
			TwistPixels(target, source, alpha & 0xFFFF, width, height, targetSkip, sourcePitch, TwistLayout::Bits556);
			break;
		case 2:
			DrawTwist565(target, source, static_cast<unsigned>(alpha), width, height, targetSkip, sourcePitch);
			break;
		default:
			TwistPixels(target, source, alpha & 0xFFFF, width, height, targetSkip, sourcePitch, TwistLayout::Bits555);
			break;
		}
	}
	Snapshot->Unlock();  // slot 24
	composite->Unlock();
}

// gamemd 0x53B560 ChronoScreenEffect::Update()
void ChronoScreenEffect::Update()
{
	switch (Status) { // 0xA9FAB0
	case 1:
		DrawTwist(false); // 0x53BBA0
		--Duration;       // 0xA9FA98
		if (Duration == 0) {
			Status = 2;
			Duration = 45;
		}
		return;
	case 2: {
		// White, packed with the display's shifts (blue | green | red, each
		// 0xFF >> right << left; the shift counts taken mod 32 as the CPU
		// does).
		unsigned const white = ((0xFFu >> (Drawing::BlueShiftRight & 31)) << (Drawing::BlueShiftLeft & 31))   // 0x8A0DDC, 0x8A0DD8
			| ((0xFFu >> (Drawing::GreenShiftRight & 31)) << (Drawing::GreenShiftLeft & 31))                    // 0x8A0DE4, 0x8A0DE0
			| ((0xFFu >> (Drawing::RedShiftRight & 31)) << (Drawing::RedShiftLeft & 31));                       // 0x8A0DD4, 0x8A0DD0
		DSurface::Composite->FillRectEx(DSurface::ViewBounds, DSurface::ViewBounds, white); // slot 4; 0x88731C, 0x886FA0
		--Duration;
		if (Duration == 1) {
			ScenarioClass::PauseFor(0); // 0x684060
		}
		if (Duration != 0) {
			return;
		}
		MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
		if constexpr (Fixes::Enabled) {
			// FIX ChronoUpdateNoSnapshot: the executable fills the snapshot
			// here and copies it onto the composite surface in phase 3
			// unchecked (through null when its DSurface could not be made:
			// a fault); this neither fills nor copies it then.
			if (Snapshot != nullptr) {
				Snapshot->Fill(0); // slot 6
			}
		} else {
			Snapshot->Fill(0); // slot 6, unchecked
		}
		SavedComposite = DSurface::Composite; // 0xA9FAAC
		DSurface::Composite = Snapshot;
		Status = 0;
		DrawingSnapshot = true; // 0xA9FA94
		MapClass::Instance.Render(); // 0x4F4480
		Duration = FullDuration; // 0xA9FAA8
		DrawingSnapshot = false;
		DSurface::Composite = SavedComposite;
		Status = 3;
		VocClass::SetVoicesEnabled(true); // 0x7518C0
		Sound.EndLooping();               // 0x406060
		VocClass::PlayGlobal(RulesClass::Instance->LetsDoTheTimeWarpInAgain, 0x2000, 1.0f, &Sound); // rules +0x288; 0x750920
		VocClass::SetVoicesEnabled(false);
		return;
	}
	case 3:
		DrawTwist(true);
		--Duration;
		if (Duration != 0) {
			return;
		}
		ScenarioClass::EndPause();      // 0x684180
		Sound.EndLooping();             // 0x406060
		Sound.SetEvent(nullptr, nullptr); // 0x4060F0
		// The handle's destructor on the static (0x405C00); Start makes it
		// anew in place. A second destruction (at exit) does nothing more.
		Sound.~AudioController();
		VocClass::SetVoicesEnabled(true); // 0x7518C0
		VoxClass::Enable();               // 0x753580
		if (!InputWasLocked) {            // 0xA9FAD1
			ScenarioClass::UnlockUserInput(); // 0x684290
		}
		Status = 0;
		if (!Fixes::Enabled || Snapshot != nullptr) { // FIX ChronoUpdateNoSnapshot (as in phase 2)
			DSurface::Composite->CopyFromWhole(Snapshot, false, true); // slot 1, unchecked
		}
		delete Snapshot; // slot 0 (null-tested by the delete)
		Snapshot = nullptr;
		MapClass::Instance.RedrawSidebar(2); // 0x4F42F0
		return;
	default:
		return;
	}
}

namespace {

// LightningStorm::Save's writes: `size` bytes of `value`; true when it went.
bool Write_Value(IStream * stream, void const * value, unsigned long size)
{
	return static_cast<int>(stream->Write(value, size, nullptr)) >= 0;
}

bool Write_Cell(IStream * stream, CellStruct const & cell)
{
	unsigned char bytes[4];
	TriggerImage::Put16(bytes, 0, static_cast<unsigned short>(cell.X));
	TriggerImage::Put16(bytes, 2, static_cast<unsigned short>(cell.Y));
	return Write_Value(stream, bytes, 4);
}

bool Write_Pointer(IStream * stream, void const * pointer)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(pointer));
	return Write_Value(stream, bytes, 4);
}

// The count (the loop runs to the count written), then each entry's id.
bool Write_Animations(IStream * stream, DynamicVectorClass<AnimClass const *> const & list)
{
	int const count = list.Count;
	if (!Write_Value(stream, &count, 4)) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		if (!Write_Pointer(stream, list.Items[i])) {
			return false;
		}
	}
	return true;
}

} // namespace

// gamemd 0x539890 LightningStorm::Save(IStream *) (?)
void LightningStorm::Save(IStream * stream)
{
	unsigned char const active = Active ? 1 : 0;
	unsigned char const timeToEnd = TimeToEnd ? 1 : 0;
	if (!Write_Value(stream, &active, 1)                          // 0xA9FAB4
		|| !Write_Value(stream, &StartTime, 4)                    // 0x827FC0
		|| !Write_Value(stream, &Duration, 4)                     // 0x827FC4
		|| !Write_Value(stream, &Deferment, 4)                    // 0xA9FAB8
		|| !Write_Value(stream, &timeToEnd, 1)                    // 0xA9FAD0
		|| !Write_Value(stream, &NukeFlash::StartTime, 4)         // 0x827FC8
		|| !Write_Value(stream, &NukeFlash::Duration, 4)          // 0x827FCC
		|| !Write_Value(stream, &NukeFlash::Status, 4)            // 0xA9FABC
		|| !Write_Value(stream, &PsyDom::Status, 4)               // 0xA9FAC0
		|| !Write_Pointer(stream, PsyDom::Anim)                   // 0xA9FAC4
		|| !Write_Cell(stream, Coords)                            // 0xA9F9CC
		|| !Write_Cell(stream, PsyDom::Coords)                    // 0xA9FA48
		|| !Write_Pointer(stream, Owner)                          // 0xA9FACC
		|| !Write_Pointer(stream, PsyDom::Owner)                  // 0xA9FAC8
		|| !Write_Animations(stream, CloudsManifesting)           // 0xA9FA60
		|| !Write_Animations(stream, CloudsPresent)) {            // 0xA9F9D0
		return;
	}
	Write_Animations(stream, BoltsPresent); // 0xA9FA18
}

#include "swizzle/swizzlemanagerclass.h"

namespace {

// LightningStorm::Load's reads: `size` bytes over `bytes` (which hold the
// value as it was, so a failed or short read leaves the rest of it).
long Read_Bytes(IStream * stream, unsigned char * bytes, unsigned long size)
{
	return stream->Read(bytes, size, nullptr); // slot +0x0C
}

bool Failed(long result)
{
	return static_cast<int>(result) < 0;
}

long Read_Int(IStream * stream, int & value)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, static_cast<unsigned>(value));
	long const result = Read_Bytes(stream, bytes, 4);
	value = static_cast<int>(TriggerImage::Get32(bytes, 0));
	return result;
}

long Read_Unsigned(IStream * stream, unsigned & value)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, value);
	long const result = Read_Bytes(stream, bytes, 4);
	value = TriggerImage::Get32(bytes, 0);
	return result;
}

long Read_Bool(IStream * stream, bool & value)
{
	unsigned char byte = value ? 1 : 0;
	long const result = Read_Bytes(stream, &byte, 1);
	value = byte != 0;
	return result;
}

long Read_Cell(IStream * stream, CellStruct & cell)
{
	unsigned char bytes[4];
	TriggerImage::Put16(bytes, 0, static_cast<unsigned short>(cell.X));
	TriggerImage::Put16(bytes, 2, static_cast<unsigned short>(cell.Y));
	long const result = Read_Bytes(stream, bytes, 4);
	cell.X = static_cast<short>(TriggerImage::Get16(bytes, 0));
	cell.Y = static_cast<short>(TriggerImage::Get16(bytes, 2));
	return result;
}

// A pointer read as its 32-bit id; the swizzle manager is handed it only
// when the read worked.
template<class T>
long Read_Pointer(IStream * stream, T *& pointer)
{
	unsigned char bytes[4];
	TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(pointer));
	long const result = Read_Bytes(stream, bytes, 4);
	pointer = TriggerImage::FromId<T>(TriggerImage::Get32(bytes, 0));
	if (!Failed(result)) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&pointer)); // 0x6CF240 on 0xB0C110
	}
	return result;
}

// The count (into a local the loop rereads), each entry appended as it is
// read (AddItem, inline), then entries 0 to the count read swizzled. A
// failed read answers at once (`stopped` set) without the swizzles; the
// answer otherwise is the last read's. The executable hands over words
// past the list's count when an AddItem failed (the fix
// LightningLoadSwizzleBound, noted in Load, stops at the count).
long Read_Animations(IStream * stream, DynamicVectorClass<AnimClass const *> & list, bool & stopped)
{
	stopped = true;
	unsigned char count[4] = {};
	long result = Read_Bytes(stream, count, 4);
	if (Failed(result)) {
		return result;
	}
	int const total = static_cast<int>(TriggerImage::Get32(count, 0));
	for (int i = 0; i < total; ++i) {
		unsigned char entry[4] = {};
		result = Read_Bytes(stream, entry, 4);
		if (Failed(result)) {
			return result;
		}
		list.AddItem(TriggerImage::FromId<AnimClass const>(TriggerImage::Get32(entry, 0)));
	}
	for (int i = 0; i < total && (!Fixes::Enabled || i < list.Count); ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(const_cast<AnimClass **>(&list.Items[i])));
	}
	stopped = false;
	return result;
}

} // namespace

// gamemd 0x539AE0 LightningStorm::Load(IStream *) (?)
long LightningStorm::Load(IStream * stream)
{
	long result = Read_Bool(stream, Active); // 0xA9FAB4, 1 byte
	if (Failed(result)) {
		return result;
	}
	if (Failed(result = Read_Int(stream, StartTime))                  // 0x827FC0
		|| Failed(result = Read_Int(stream, Duration))                // 0x827FC4
		|| Failed(result = Read_Int(stream, Deferment))               // 0xA9FAB8
		|| Failed(result = Read_Bool(stream, TimeToEnd))              // 0xA9FAD0, 1 byte
		|| Failed(result = Read_Int(stream, NukeFlash::StartTime))    // 0x827FC8
		|| Failed(result = Read_Int(stream, NukeFlash::Duration))     // 0x827FCC
		|| Failed(result = Read_Unsigned(stream, NukeFlash::Status))  // 0xA9FABC
		|| Failed(result = Read_Unsigned(stream, PsyDom::Status))     // 0xA9FAC0
		|| Failed(result = Read_Pointer(stream, PsyDom::Anim))        // 0xA9FAC4
		|| Failed(result = Read_Cell(stream, Coords))                 // 0xA9F9CC
		|| Failed(result = Read_Cell(stream, PsyDom::Coords))         // 0xA9FA48
		|| Failed(result = Read_Pointer(stream, Owner))               // 0xA9FACC
		|| Failed(result = Read_Pointer(stream, PsyDom::Owner))) {    // 0xA9FAC8
		return result;
	}
	bool stopped = false;
	// FIX LightningLoadSwizzleBound: the executable swizzles the read
	// count of entries, words past a list's count (out of the array) when
	// an AddItem failed; this stops at the count.
	result = Read_Animations(stream, CloudsManifesting, stopped); // 0xA9FA60
	if (stopped) {
		return result;
	}
	result = Read_Animations(stream, CloudsPresent, stopped); // 0xA9F9D0
	if (stopped) {
		return result;
	}
	result = Read_Animations(stream, BoltsPresent, stopped); // 0xA9FA18
	if (stopped) {
		return result;
	}
	ChronoScreenEffect::Snapshot = nullptr; // 0xA9FA9C, not freed
	return result;
}
