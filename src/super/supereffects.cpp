#include "super/chronoscreeneffect.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"

#include "anim/animclass.h"
#include "animtype/animtypeclass.h"
#include "audio/vocclass.h"
#include "audio/voxclass.h"
#include "cell/cellclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "pending/seams_middle.h"
#include "radar/radareventclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/gamenew.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "text/stringtable.h"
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

// gamemd 0x53A090 LightningStorm::RequestStop()
void LightningStorm::RequestStop()
{
	if (Active) {
		TimeToEnd = true;
	}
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

// MERGE: RulesClass::LightningPrintText (+0x17B0, [General]) and StormSound
// (+0x730, [AudioVisual]; YRpp's names) are not declared in the upper
// range's rules header yet. Nothing can have set a field that does not
// exist, so until then the storm prints nothing and plays no sound; the
// helpers take effect by themselves once the header declares the fields.
template<class Rules>
bool LightningPrintTextOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningPrintText; }) {
		return rules->LightningPrintText;
	} else {
		return false;
	}
}

template<class Rules>
int StormSoundOf(Rules const * rules)
{
	if constexpr (requires { rules->StormSound; }) {
		return rules->StormSound;
	} else {
		return -1;
	}
}

// MERGE: more rules fields the upper range's header does not declare yet,
// all YRpp's names: [General] LightningDamage (+0x1798), LightningHitDelay
// (+0x17A0), LightningScatterDelay (+0x17A4), LightningCellSpread
// (+0x17A8), LightningSeparation (+0x17AC) and DominatorFireAtPercentage
// (+0x304); [AudioVisual] LightningSounds (+0x734, a list of sound
// indices). Until the header declares one, the helper answers what
// RulesClass's constructor (0x665650) puts there, the value of a rules
// nothing has read (200, 90, 10, 10, 3, 50 and an empty list); the delays
// are divisors, so 0 would not do. They take the field by themselves once
// it is declared.
template<class Rules>
int LightningDamageOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningDamage; }) {
		return rules->LightningDamage;
	} else {
		return 200;
	}
}

template<class Rules>
int LightningHitDelayOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningHitDelay; }) {
		return rules->LightningHitDelay;
	} else {
		return 90;
	}
}

template<class Rules>
int LightningScatterDelayOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningScatterDelay; }) {
		return rules->LightningScatterDelay;
	} else {
		return 10;
	}
}

template<class Rules>
int LightningCellSpreadOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningCellSpread; }) {
		return rules->LightningCellSpread;
	} else {
		return 10;
	}
}

template<class Rules>
int LightningSeparationOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningSeparation; }) {
		return rules->LightningSeparation;
	} else {
		return 3;
	}
}

template<class Rules>
int DominatorFireAtPercentageOf(Rules const * rules)
{
	if constexpr (requires { rules->DominatorFireAtPercentage; }) {
		return rules->DominatorFireAtPercentage;
	} else {
		return 50;
	}
}

template<class Rules>
int LightningSoundCountOf(Rules const * rules)
{
	if constexpr (requires { rules->LightningSounds.Count; }) {
		return rules->LightningSounds.Count; // +0x744
	} else {
		return 0;
	}
}

// Asked only when LightningSoundCountOf is above 0.
template<class Rules>
int LightningSoundOf(Rules const * rules, unsigned index)
{
	if constexpr (requires { rules->LightningSounds.Items; }) {
		return rules->LightningSounds.Items[index]; // +0x738
	} else {
		return -1;
	}
}

// MERGE: ScenarioClass::AmbientTimer (+0x1248, YRpp's name; the countdown
// of the ambient light's steps) is not declared in the upper range's
// header yet; until then nothing is written. The executable assigns a
// whole timer whose clock word (+0x124C) is uninitialised stack; that word
// carries no data (CDTimerClass::Clock) and is left as it is.
template<class Scenario>
void RestartAmbientTimer(Scenario * scenario)
{
	if constexpr (requires { scenario->AmbientTimer; }) {
		scenario->AmbientTimer.StartTime = Unsorted::CurrentFrame; // +0x1248
		scenario->AmbientTimer.TimeLeft = 1;                       // +0x1250
	}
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
	if (HouseClass::CurrentPlayer != nullptr) { // 0xA83D4C
		HouseClass::CurrentPlayer->RecheckRadar = true; // +0x5779
	}
	Seam::ScenarioClass_UpdateLighting(); // 0x53C280
	if (LightningPrintTextOf(RulesClass::Instance)) { // +0x17B0
		int const color = HouseClass::CurrentPlayer != nullptr ? HouseClass::CurrentPlayer->ColorSchemeIndex : 3; // +0x16054
		VocClass::PlayGlobal(StormSoundOf(RulesClass::Instance), 0x2000, 1.0f, nullptr); // +0x730; 0x750920
		WideChar const * const text = StringTable::LoadString("TXT_LIGHTNING_STORM", nullptr, "D:\\ra2mdpost\\Ion.cpp", 0x213); // 0x734E60
		MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x4046, 0x96, false); // 0x5D3BA0 on 0xA8BC60
	}
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x53A140 LightningStorm::Strike(CellStruct)
void LightningStorm::Strike(CellStruct cell)
{
	CellClass * const target = MapClass::Instance.GetCellAt(cell); // 0x5657A0
	// The cloud floats half the first bolt picture's height (toward zero)
	// above the ground, converted to leptons, plus a bridge's height on a
	// bridge cell (0xA9FA84) and the cell's level (0xA9FA90 a level).
	SHPStruct const * const bolt = RulesClass::Instance->WeatherConBolts.Items[0]->GetImage(); // +0x2DC; slot 39
	int z = TacticalClass::HeightFromPixels(bolt->Height / 2); // +0x4; 0x6D2120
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
	// The bolt's type by an unsigned remainder; an empty WeatherConBolts
	// divides by zero in the executable (a crash) and here.
	unsigned const pick = static_cast<unsigned>(ScenarioClass::Instance->Random.Random()) // +0x218; 0x65C780
		% static_cast<unsigned>(rules->WeatherConBolts.Count); // +0x2E8
	AnimTypeClass * const boltType = rules->WeatherConBolts.Items[pick]; // +0x2DC
	// The executable lists a null bolt when the allocation fails; the
	// allocation does not fail here.
	AnimClass * const bolt = GameNew<AnimClass>(boltType, boltAt, 0, 1, 0x600u, 0, false); // 0x421EA0
	BoltsPresent.AddItem(bolt); // 0xA9FA18, inline AddItem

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
	if (LightningSoundCountOf(rules) > 0) {
		unsigned const sound = static_cast<unsigned>(ScenarioClass::Instance->Random.Random())
			% static_cast<unsigned>(LightningSoundCountOf(rules));
		VocClass::PlayAt(LightningSoundOf(rules, sound), where, nullptr); // 0x7509E0
	}
	int const damage = LightningDamageOf(rules); // +0x1798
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
	MapClass::DamageArea(where, damage, nullptr, rules->LightningWarhead, true, Owner); // 0x489280; 0xA9FACC
	// The strike changed the cell when its building, its nearest techno
	// or its level is another now; otherwise bare ground decides.
	bool const changed = cell->GetBuilding() != building
		|| cell->FindTechnoNearestTo(Point2D{0, 0}, false, nullptr) != techno
		|| cell->Level != level
		|| bareGround;
	if (onInfantry || !changed) {
		return;
	}
	int const pieces = ScenarioClass::Instance->Random.RandomRanged(2, 4); // 0x65C7E0
	for (int i = 0; i < pieces; ++i) {
		// The executable draws the type only once the allocation has
		// succeeded, which it always does here.
		int const index = ScenarioClass::Instance->Random.RandomRanged(0, rules->MetallicDebris.Count - 1); // +0x14C
		GameNew<AnimClass>(rules->MetallicDebris.Items[index], where, 0, 1, 0x600u, 0, false); // +0x140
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
	PsyDom::Update();             // 0x53AF40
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
			Seam::ScenarioClass_UpdateLighting(); // 0x53C280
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
		if (Unsorted::CurrentFrame % LightningHitDelayOf(RulesClass::Instance) == 0) { // +0x17A0
			Strike(Coords);
		}
		if (Unsorted::CurrentFrame % LightningScatterDelayOf(RulesClass::Instance) != 0) { // +0x17A4
			return;
		}
		// Three tries for a cell up to half the spread away (an arithmetic
		// shift) on either axis, X drawn first; each X and Y wraps as a
		// short. The cell must be legal and at least LightningSeparation
		// cells (the sum of both distances) from every cloud present, the
		// cloud's cell its position divided by 256 toward zero.
		int const spread = LightningCellSpreadOf(RulesClass::Instance) >> 1; // +0x17A8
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
				if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) < LightningSeparationOf(RulesClass::Instance)) { // +0x17AC
					tooClose = true;
					break;
				}
			}
			if (MapClass::Instance.CoordinatesLegal(cell) && !tooClose) { // 0x568300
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
		Start(Duration, 0, Coords, Owner); // 0x539EB0
		return;
	}
	if (Deferment % 225 != 0 || !LightningPrintTextOf(RulesClass::Instance)) { // +0x17B0
		return;
	}
	int const color = PlayerColor();
	VoxClass::Play("EVA_LightningStormCreated", -1, -1); // 0x752700
	WideChar const * const text = StringTable::LoadString("TXT_LIGHTNING_STORM_APPROACHING", nullptr,
		"D:\\ra2mdpost\\Ion.cpp", 0x3CE); // 0x734E60
	MessageListClass::Instance.AddMessage(nullptr, 0, text, color, 0x46, 0x96, false); // 0x5D3BA0 on 0xA8BC60
}

// gamemd 0x53AB50 LightningStorm::Init()
void LightningStorm::Init()
{
	Seam::ScenarioClass_UpdateLighting(); // 0x53C280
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
	// Each tint component times ten, as value * 1000 / 100 in 32-bit
	// arithmetic (the product wraps, the division is signed).
	auto const tenfold = [](int value) {
		return static_cast<int>(static_cast<unsigned>(value) * 1000u) / 100;
	};
	LightingTint const & tint = scenario->NukeLighting.Tint; // +0x3564
	ScenarioClass::RecalcLighting(tenfold(tint.Red), tenfold(tint.Green), tenfold(tint.Blue), true); // 0x53AD00
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x53AC50 NukeFlash::FadeOut()
void NukeFlash::FadeOut()
{
	Status = 2;
	Duration = 15;
	StartTime = Unsorted::CurrentFrame;
	Seam::ScenarioClass_UpdateLighting(); // 0x53C280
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
	CoordStruct const where{centre.X, centre.Y, centre.Z + 750};
	// The executable keeps null when the allocation fails; it does not
	// fail here.
	Anim = GameNew<AnimClass>(rules->DominatorFirstAnim, where, 0, 1, 0x600u, 0, false); // 0x421EA0
	Status = 1;
	// The timer's clock word gets whatever the stack holds there (the
	// centre's Y); it carries no data and is not written here.
	RestartAmbientTimer(ScenarioClass::Instance); // +0x1248
	Seam::ScenarioClass_UpdateLighting(); // 0x53C280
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
		double const share = FPU::Chop_Multiply(DominatorFireAtPercentageOf(RulesClass::Instance), 0.01); // +0x304; 0x7E3808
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
			Seam::ScenarioClass_UpdateLighting(); // 0x53C280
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

// pending 0x53B080 PsyDom::Fire()
void PsyDom::Fire()
{
	Pending::Call<void>(0x53B080);
}

// gamemd 0x53B410 PsyDom::PrintMessage()
void PsyDom::PrintMessage()
{
	WideChar const * const text = StringTable::LoadString("Msg:DominatorActive", nullptr,
		"D:\\ra2mdpost\\Ion.cpp", 0x53B); // 0x734E60
	MessageListClass::Instance.AddMessage(nullptr, 0, text, PlayerColor(), 0x4046, 0x96, false); // 0x5D3BA0 on 0xA8BC60
}

// pending 0x53B560 ChronoScreenEffect::Update()
void ChronoScreenEffect::Update()
{
	Pending::Call<void>(0x53B560);
}
