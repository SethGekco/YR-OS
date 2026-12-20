// InfantryClass's drawing (wave 20b, lower range): DrawIt (slot 69) and
// the frame it draws. Read in the disassembly of 0x518D80 and 0x518F90
// (the pseudocode loses the draw calls' arguments).
#include "infantry/infantryclass.h"

#include "cell/cellclass.h"
#include "drawing/drawing.h"
#include "drawing/shapedraw.h"
#include "facing/facingclass.h"
#include "game/initialvalues.h"
#include "graphics/shpstruct.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/alpha2.h"
#include "library/alpha5.h"
#include "library/delta4.h"
#include "library/delta6.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "mix/mixfileclass.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "saveload/classids.h"
#include "scenario/scenarioclass.h"
#include "super/lightningstorm.h"
#include "super/nukeflash.h"
#include "super/psydom.h"
#include "tactical/tacticalclass.h"
#include "ui/shapebuttonclass.h"

SHPStruct * InfantryClass::ShadowShape = nullptr; // 0xA8F244

namespace {

// 0x7EAEFC: the eighth of a facing for each of its 32 steps (the step
// rounded, counted from the north), the other way round from the
// north-east.
constexpr int FacingEighths[32] = {7, 7, 6, 6, 6, 6, 5, 5, 5, 5, 4, 4, 4, 4, 3, 3, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 0, 0,
	0, 0, 7, 7};

// The eighth of `facing` from the table. The executable reads the
// facing's whole dword; the padding word cannot reach the five bits kept.
int Eighth(DirStruct const & facing)
{
	return FacingEighths[(((static_cast<unsigned>(facing.Raw) >> 10) + 1) >> 1) & 0x1F];
}

// The locomotor's class id through IPersist (0x45AEA0, asked only of a
// locomotor held; released by 0x4B4D50) compared with `id`. The executable
// raises a COM error (with E_POINTER when there is no locomotor or no
// answer, else the failed query's result unless E_NOINTERFACE).
bool LocomotorIs(ILocomotion * const & locomotor, ClassID const & id)
{
	COM::IPersist * persist = nullptr;
	if (locomotor != nullptr) {
		LocomotionClass::AssignPersist(&persist, &locomotor);
	}
	bool same = false;
	bool asked = true;
	if constexpr (Fixes::Enabled) {
		// FIX InfantryNullLocomotor, the executable raises a COM error
		// (0x7DC720 with E_POINTER: a C++ exception nothing in the game
		// catches) for a soldier without a locomotor, or whose locomotor
		// does not answer the interface asked for; this takes no locomotor
		// as one that does nothing (here: not the class asked for).
		asked = persist != nullptr;
	}
	if (asked) {
		ClassID got;
		persist->GetClassID(&got); // IPersist slot 3
		same = Platform_SameId(got, id);
	}
	LocomotionClass::ReleaseHolder(&persist);
	return same;
}

// The colour word for entry `index` of [ColorAdd] (BuildingClass::DrawIt
// packs it the same way). The switch on the screen's colour mode has no
// breaks: mode 2 ors three packings together, mode 1 the last two, any
// other mode only the last (kept). The bytes are packed unmasked, so red
// spills past bit 15 and green into red's bits (kept). Modelling: the
// bits above the word are 0, where the executable ors in what its address
// arithmetic and the mode's call left in the upper halves of its
// registers; the drawing reads only the word (CC_Draw_Shape's blitters
// take the tint as 16 bits), so no mod can see them.
unsigned TintWord(int index)
{
	ColorStruct const & colour = RulesClass::Instance->ColorAdd[index]; // +0x1874, unchecked
	unsigned const red = colour.R;
	unsigned const green = colour.G;
	unsigned const blue = colour.B;
	int const mode = Drawing::GetColorMode(); // 0x4BBC90
	unsigned word = 0;
	if (mode == 2) {
		word |= (((red << 6) | green) << 5) | blue;
	}
	if (mode == 1 || mode == 2) {
		word |= (((green >> 1) | (red << 5)) << 6) | blue;
	}
	word |= (((green >> 1) | (red << 5)) << 5) | blue;
	return word & 0xFFFFu;
}

// The cell under a lepton position, each coordinate divided by 256 toward
// zero (the sign-corrected shift the executable inlines).
CellStruct CellUnder(CoordStruct const & coords)
{
	return CellStruct{static_cast<short>((coords.X + ((coords.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coords.Y + ((coords.Y >> 31) & 0xFF)) >> 8)};
}

// The cell flag bits DrawIt tests.
constexpr unsigned BridgeHead = static_cast<unsigned>(CellFlag::BridgeHead);
constexpr unsigned BridgeDir = static_cast<unsigned>(CellFlag::BridgeDir);
constexpr unsigned DrawDarkenIfInAir = static_cast<unsigned>(CellFlag::DrawDarkenIfInAir);

} // namespace

// gamemd 0x522100 InfantryClass::FliesAsJumpjet() const (?)
bool InfantryClass::FliesAsJumpjet() const
{
	if (!Type->JumpJet) { // +0x6C0, +0xD94
		return false;
	}
	// The IPersist query (0x818858) and the holder's release (0x4B4D50) in
	// line; the class id compared with 0x7E9AC0 (repe cmpsd).
	return LocomotorIs(Locomotor, ClassIds::JumpjetLocomotion); // +0x674
}

// gamemd 0x518D80 InfantryClass::DrawFrame() const (?)
int InfantryClass::DrawFrame() const
{
	// No sequence: Tread in the water when not on a bridge, else Ready.
	Sequence sequence = SequenceAnim; // +0x6C4
	if (sequence == Sequence::Nothing) {
		CellStruct where;
		CellClass const * const cell = MapClass::Instance.GetCellAt(*GetMapCoords(&where)); // slot 110; 0x5657A0
		sequence = cell->Land == LandType::Water && !OnBridge ? Sequence::Tread : Sequence::Ready; // +0xEC; +0x8C
	}

	// The type the player sees: the disguise (slot 51, asked against
	// allies) when the soldier is not clearly visible to the player (slot
	// 272), its sequences read whatever it is.
	InfantryTypeClass const * art = Type; // +0x6C0
	if (!IsClearlyVisibleTo(HouseClass::CurrentPlayer)) { // 0xA83D4C
		ObjectTypeClass const * const disguise = GetDisguise(true);
		if constexpr (Fixes::Enabled) {
			// FIX InfantryDisguiseNotInfantry: the executable reads the
			// sequences (+0xE3C) of a disguise that is no infantry type
			// (another type's word there, which this layout cannot
			// reproduce) or through null for none; this keeps the own
			// type then.
			if (disguise != nullptr && disguise->WhatAmI() == AbstractType::InfantryType) {
				art = static_cast<InfantryTypeClass const *>(disguise);
			}
		} else {
			art = static_cast<InfantryTypeClass const *>(disguise);
		}
	}
	SubSequenceStruct const & part = art->Sequence->Sequences[static_cast<int>(sequence)]; // +0xE3C
	int count = part.CountFrames;
	if (count <= 1) {
		count = 1;
	}
	int frame = Animation.Value % count; // +0xF8, signed

	// A jumpjet locomotor (the soldier's own type JumpJet) with a target
	// faces the target unless the own type has JumpJetTurn.
	bool towardTarget = false;
	if (Type->JumpJet) { // +0xD94
		towardTarget = LocomotorIs(Locomotor, ClassIds::JumpjetLocomotion) && Target != nullptr // +0x674; +0x2B4
			&& !Type->JumpJetTurn; // +0xECB
	}
	if (part.FacingMultiplier > 0) {
		DirStruct facing;
		if (towardTarget) {
			GetTargetDirection(&facing, Target); // 0x5F3DB0
		} else {
			facing = PrimaryFacing.Current(); // +0x388; 0x4C93D0
		}
		frame += Eighth(facing) * part.FacingMultiplier;
	}
	return part.StartFrame + frame;
}

// gamemd 0x518F90 InfantryClass::DrawIt(Point2D const *, RectangleStruct const *) const
// (Ghidra's FUN_00518F90; slot 69 of InfantryClass's vtable.)
void InfantryClass::DrawIt(Point2D const * location, RectangleStruct const * bounds) const
{
	// The draws through slot 323 and the selectable entry take the
	// soldier as a non-const object.
	InfantryClass * const self = const_cast<InfantryClass *>(this);
	Point2D const at = *location;
	// The cell under the map coordinates (slot 112): only the drop-pod
	// path's unused lookups read it.
	CellStruct temporary;
	GetMapCoordsAgain(&temporary);

	// A berzerk soldier's tint, none over a shrouded cell.
	unsigned tint = 0;
	if (Berzerk) { // +0x298
		tint = TintWord(RulesClass::Instance->BerserkColor); // +0x18AC
	}
	if constexpr (Library::Points) {
		// LIBRARY Delta4 (Phobos 0.4): the Iron Curtain's or the force
		// shield's colour.
		if (Library::Delta4::Curtain_Tinted(this)) {
			tint |= TintWord(Library::Delta4::Curtain_Color(this, 0));
		}
	}
	CoordStruct centre;
	GetCoords(&centre); // slot 18
	if (MapClass::Instance.GetCellAt(CellUnder(centre))->IsShrouded()) { // 0x487950
		tint = 0;
	}

	// In a tunnel: only the selectable entry.
	if (TubeIndex != -1) { // +0x684
		TacticalClass::Instance->AddSelectable(self, at.X, at.Y); // 0x887324; 0x6D9EF0
		FootClass::DrawIt(&at, bounds);                           // 0x4DB250
		return;
	}

	bool const dropPod = LocomotorIs(Locomotor, ClassIds::DropPodLocomotion);
	if (GetHeight() > 0 && dropPod) { // slot 114
		// Coming down in a drop pod: the pod's shadow at the locomotor's
		// shadow point, tinted, then the pod. (The executable looks up the
		// cell under the map coordinates twice between the two and does
		// not use the answers.)
		// LIBRARY Delta4 DropPod.AirImage= (Phobos 0.4): the type's shape.
		SHPStruct * const pod = static_cast<SHPStruct *>(Library::Points ? Library::Delta4::Pod_Image(this)
			: MixFileClass::Retrieve("POD.SHP", false)); // 0x825530
		Point2D const offset = Locomotor->Shadow_Point(); // ILocomotion slot 12
		Point2D const shadow{location->X + offset.X, location->Y + offset.Y};
		int const shadowDepth = GetZAdjustment() - 2; // slot 187
		int const shadowFrame = Locomotor->Drawing_Code(); // ILocomotion slot 34
		CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, pod, shadowFrame, &shadow, bounds, 0x2E01, nullptr,
			shadowDepth, 0, 1000, static_cast<int>(tint), nullptr, 0, 0, 0); // 0x4AED70; 0x887314, 0x87F6C4
		int const podFrame = Locomotor->Drawing_Code();
		self->Draw_A_SHP(pod, podFrame, location, bounds, 0, 0x100, 0, 2, false, 1000, 0, nullptr, 0, 0, 0, 0); // slot 323
		FootClass::DrawIt(&at, bounds);
		return;
	}

	SHPStruct * const image = GetImage(); // slot 27
	if (image == nullptr) {
		return;
	}
	CellStruct again;
	CellStruct const under = *GetMapCoordsAgain(&again); // slot 112, asked again
	TacticalClass::Instance->AddSelectable(self, at.X, at.Y);

	// The ambient level: a lightning storm's, the psychic dominator's, a
	// nuke flash's, else the normal lighting's.
	ScenarioClass const * const scenario = ScenarioClass::Instance; // 0xA8B230
	int level;
	if (LightningStorm::IsActive()) { // 0x53A100
		level = scenario->IonLighting.Level; // +0x355C
		if constexpr (Library::Points) {
			// LIBRARY Alpha5 NewLightningStorm (1.08): a clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha5::Storm_Lighting()) {
				level = clone->Level;
			}
		}
	} else if (PsyDom::Active()) { // 0x53B400
		level = scenario->DominatorLighting.Level; // +0x3590
		if constexpr (Library::Points) {
			// LIBRARY Alpha2 NewDominator (1.05): a clone's own lighting.
			if (LightingStruct const * const clone = Library::Alpha2::Dominator_Lighting()) {
				level = clone->Level;
			}
		}
	} else if (NukeFlash::IsFadingIn()) { // 0x53A110
		level = scenario->NukeLighting.Level; // +0x3574
		if constexpr (Library::Points) {
			// LIBRARY Gamma2 Light.* (Ares 0.2): the nuke's own lighting
			// (the map's with Light.Enabled=no).
			if (LightingStruct const * const own = Library::Gamma2::Super_Lighting(0)) {
				level = own->Level;
			}
		}
	} else {
		level = scenario->NormalLighting.Level; // +0x3544
	}

	// The brightness: on a bridge, or more than half a bridge's height over
	// the ground under a DrawDarkenIfInAir cell, the cell's light plus the
	// height over twice a level (both divisions toward zero) times the
	// ambient level; else the cell's light, 500 less under a
	// DrawDarkenIfInAir cell. (The executable asks for the target cell
	// again for the second test.)
	Point2D const leptons{Location.X, Location.Y}; // +0x9C
	bool raised = OnBridge; // +0x8C
	if (!raised && (MapClass::Instance.GetTargetCell(leptons)->Flags & DrawDarkenIfInAir) != 0) { // 0x565730; +0x140
		raised = Location.Z > MapClass::Instance.GetZPos(Location) + InitialValues::g_a8f234 / 2; // 0x578080; 0xA8F234
	}
	int brightness;
	if (raised) {
		int const lift = GetHeight() / (InitialValues::g_a8f240 + InitialValues::g_a8f240) * level; // 0xA8F240
		brightness = static_cast<short>(MapClass::Instance.GetCellAt(under)->Intensity_Normal) + lift; // +0x10A, signed
	} else {
		int const darken = (MapClass::Instance.GetTargetCell(leptons)->Flags & DrawDarkenIfInAir) != 0 ? -500 : 0;
		brightness = darken + static_cast<short>(MapClass::Instance.GetCellAt(under)->Intensity_Normal);
		if constexpr (Library::Points) {
			// LIBRARY Delta4 JumpjetLevelLightMultiplier= (Phobos 0.4).
			brightness += Library::Delta4::Jumpjet_Lift(this);
		}
	}
	brightness += RulesClass::Instance->ExtraInfantryLight; // 0x8871E0; +0x17D8

	// The height over the ground, less a bridge's (0xA8F234) at a bridge
	// head whose neighbour along the bridge (north for BridgeDir, else
	// west) is a bridge head too.
	int height = GetHeight();
	CellClass const * const cell = MapClass::Instance.GetTargetCell(leptons);
	if ((cell->Flags & BridgeHead) != 0 && height >= InitialValues::g_a8f234) {
		FacingType const along = (cell->Flags & BridgeDir) != 0 ? FacingType::North : FacingType::West;
		if ((cell->GetNeighbourCell(along)->Flags & BridgeHead) != 0) { // 0x481810
			height -= InitialValues::g_a8f234;
		}
	}

	// Above that: the shadow, frame 1 of INFSHDW.SHP (loaded once), at the
	// ground's place on the screen.
	// LIBRARY Delta6 (Phobos 0.5's fix): not while the soldier is hidden
	// (cloaked to this player: VisualCharacter 5, which draws no body);
	// gamemd draws it all the same.
	bool const shadowed = height > 0
		&& !(Library::Points && Library::Delta6::In_Series() && VisualCharacter(0, nullptr) == 5); // slot 26
	if (shadowed) {
		if (ShadowShape == nullptr) {
			ShadowShape = static_cast<SHPStruct *>(MixFileClass::Retrieve("INFSHDW.SHP", false)); // 0x825524
		}
		if (ShadowShape != nullptr) {
			int const bump = IonRippleBump; // +0x6B4, a signed byte
			Point2D const shadow{at.X, at.Y + TacticalClass::AdjustForZ(height) - bump}; // 0x6D20E0
			int const depth = -5 - TacticalClass::AdjustForZ(Location.Z - height);
			CC_Draw_Shape(DSurface::Temp, ShapeButtonClass::PalettePal, ShadowShape, 1, &shadow, bounds, 0x2601,
				nullptr, depth, 0, 1000, 0, nullptr, 0, 0, 0);
		}
	}

	// The soldier, raised by the ripple's pixels at +0x6B4 (a signed
	// byte), in front by 10 (the int at 0x825500, -10, nothing writes it),
	// tinted.
	int const bump = IonRippleBump;
	Point2D const place{at.X, at.Y - bump};
	int const frame = DrawFrame(); // 0x518D80
	self->Draw_A_SHP(image, frame, &place, bounds, 0, 0x100, -10, 2, false, brightness, static_cast<int>(tint), nullptr,
		0, 0, 0, 0);
	FootClass::DrawIt(&at, bounds);
}
