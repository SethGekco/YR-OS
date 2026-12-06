// BuildingClass: small members no caller in the executable reaches
// (wave 26, batch w26a03), the out-of-line copies of steps other members
// inline.

#include "building/buildingclass.h"

#include "anim/animclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "tactical/tacticalclass.h"

// gamemd 0x44EF80 BuildingClass::FlushPlacement(ObjectClass *, CellStruct const *) const (?)
int BuildingClass::FlushPlacement(ObjectClass * object, CellStruct const * cell) const
{
	if (object == nullptr) {
		return -1;
	}
	// Slot 34, taken as a building type without a look at its kind.
	BuildingTypeClass const * const type = static_cast<BuildingTypeClass const *>(object->GetType());
	return type->FlushForPlacement(cell, Owner); // 0x45EE70; +0x21C
}

// gamemd 0x44F6E0 BuildingClass::CellTowardMapMiddle(CellStruct *, int) const (?)
CellStruct * BuildingClass::CellTowardMapMiddle(CellStruct * result, int which) const
{
	short stepX = 6;
	short stepY = 5;
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	// cdq; and edx, 0xFF; add; sar 8: divided by 256 toward zero.
	short const x = static_cast<short>(coords.X / 256);
	short const y = static_cast<short>(coords.Y / 256);
	if (which == 0) {
		stepX = 0;
	} else if (which == 2) {
		stepY = 0;
	}
	LTRBStruct const & bounds = MapClass::Instance.MapCoordBounds; // 0x87F90C
	// Quirk kept: Right and Bottom (0x87F914, 0x87F918) halved, not the
	// width and height.
	if (x - bounds.Left > bounds.Right / 2) {
		stepX = static_cast<short>(-stepX);
	}
	if (y - bounds.Top > bounds.Bottom / 2) {
		stepY = static_cast<short>(-stepY);
	}
	result->X = static_cast<short>(x + stepX);
	result->Y = static_cast<short>(y + stepY);
	return result;
}

// gamemd 0x44F7A0 BuildingClass::RecountOwnerRadarVisibleTo() (?)
void BuildingClass::RecountOwnerRadarVisibleTo()
{
	Owner->RadarVisibleTo = 0;                  // +0x21C, +0x54E4
	int const count = Owner->Buildings.Count;   // +0x78, read once
	for (int i = 0; i < count; ++i) {
		BuildingClass * const building = Owner->Buildings.Items[i]; // +0x6C, read again each pass
		if (building != nullptr && !building->InLimbo && building->Type->Radar) { // +0x81; +0x520, +0x16A4
			Owner->RadarVisibleTo |= building->DisplayProductionTo; // +0x210
		}
	}
	MapClass::Instance.RedrawSidebar(2); // 0x4F42F0 on 0x87F7E8
}

// gamemd 0x4517D0 BuildingClass::UpdateAnimPositions() (?)
void BuildingClass::UpdateAnimPositions()
{
	CoordStruct buffer;
	CoordStruct const base = *GetRenderCoords(&buffer); // slot 43, its answer read once
	for (int slot = 0; slot < 21; ++slot) {
		AnimClass * const anim = Anims[slot]; // +0x55C
		if (anim == nullptr) {
			continue;
		}
		CoordStruct offset;
		TacticalClass::Instance->PixelToCoords(&offset, Type->BuildingAnim[slot].Position); // 0x887324, 0x6D2360; +0xF7C
		CoordStruct const at{base.X + offset.X, base.Y + offset.Y, base.Z + offset.Z};
		anim->SetLocation(at); // slot 109
	}
}

// gamemd 0x451EA0 BuildingClass::HideNthAnim(BuildingAnimSlot) (?)
void BuildingClass::HideNthAnim(BuildingAnimSlot slot)
{
	if (slot == BuildingAnimSlot::All) {
		for (AnimClass * anim : Anims) {
			if (anim != nullptr) {
				anim->Invisible = true; // +0x19D
			}
		}
		return;
	}
	// No other slot value is checked, as in DestroyNthAnim.
	AnimClass * const anim = Anims[static_cast<int>(slot)];
	if (anim != nullptr) {
		anim->Invisible = true;
	}
}

// gamemd 0x452940 BuildingClass::IsInPsychicDetectionRange(CellClass const *) const (?)
bool BuildingClass::IsInPsychicDetectionRange(CellClass const * cell) const
{
	CoordStruct buffer;
	CoordStruct const here = *GetCoords(&buffer); // slot 18, its answer read
	CoordStruct there;
	cell->GetCellCoords(&there); // 0x480A30
	int const dx = here.X - there.X;
	int const dy = here.Y - there.Y;
	int const dz = here.Z - there.Z;
	// fild each difference; dx*dx + dz*dz, then + dy*dy (exact in
	// doubles); Math::sqrt (0x4CAC40) and _ftol (0x7C5F00, truncation).
	double const sum = (static_cast<double>(dx) * dx + static_cast<double>(dz) * dz) + static_cast<double>(dy) * dy;
	int const distance = FPU::Ftol(Math::sqrt(sum));
	return distance <= Type->PsychicDetectionRadius * 256; // +0x170C
}

// gamemd 0x4529E0 BuildingClass::BuildLaserFences() (?)
void BuildingClass::BuildLaserFences()
{
	if (Unsorted::ScenarioInit == 0 && Type->LaserFencePost && IsAlive && !InLimbo) { // 0xA8E7AC; +0x16BE; +0x90, +0x81
		BuildLaserFence(0); // 0x452DC0
		BuildLaserFence(2);
		BuildLaserFence(4);
		BuildLaserFence(6);
		CreateEndPost(true); // 0x4533A0
	}
}

// gamemd 0x453370 BuildingClass::ResetLaserFenceFrame() (?)
void BuildingClass::ResetLaserFenceFrame()
{
	if (Unsorted::ScenarioInit == 0 && Type->LaserFencePost) { // 0xA8E7AC; +0x16BE
		LaserFenceFrame = 0; // +0x618
	}
}

// gamemd 0x454CF0 BuildingClass::ActivateCloakGenerator() (?)
void BuildingClass::ActivateCloakGenerator()
{
	if (Type->CloakGenerator) { // +0x16C7
		HasCloakingData = 1; // +0x6EB
		if (CloakRadius == Type->CloakRadiusInCells) { // +0x6EC; +0x1707
			CloakRadius = 0;
		}
		NeedsRedraw = true; // +0x80
	}
}

// gamemd 0x454D30 BuildingClass::DeactivateCloakGenerator() (?)
void BuildingClass::DeactivateCloakGenerator()
{
	if (Type->CloakGenerator) { // +0x16C7
		HasCloakingData = -1; // +0x6EB
		if (CloakRadius == 0) { // +0x6EC
			CloakRadius = Type->CloakRadiusInCells; // +0x1707
		}
		NeedsRedraw = true; // +0x80
	}
}

// gamemd 0x458750 BuildingClass::ProduceCashNow() (?)
void BuildingClass::ProduceCashNow()
{
	CashProductionTimer.StartTime = Unsorted::CurrentFrame; // +0x6D0; 0xA8ED84
	// (The executable stores an uninitialized stack word in the timer's
	// clock word, as Place does; it is left alone here.)
	CashProductionTimer.TimeLeft = Type->ProduceCashDelay; // +0x1560
	if (!Owner->Type->MultiplayPassive && IsPowerOnline()) { // +0x21C, +0x34, +0x1A6; slot 212
		int const amount = Type->ProduceCashAmount; // +0x155C
		if (amount > 0) {
			Owner->GiveMoney(amount); // 0x4F9950
			return;
		}
		Owner->TakeMoney(-amount); // 0x4F9790
	}
}

// gamemd 0x4598D0 BuildingClass::KeepsBaseSpacing() const (?)
bool BuildingClass::KeepsBaseSpacing() const
{
	if (Type->UndeploysInto != nullptr && Type->ResourceGatherer) { // +0x408, +0x5EC
		return false;
	}
	return !IsStrange(); // slot 32
}
