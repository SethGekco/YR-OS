#include "bomb/bomblistclass.h"

#include "bomb/bombclass.h"

BombListClass BombListClass::Instance;

// gamemd 0x439080 BombListClass::AddDetector(TechnoClass *)
void BombListClass::AddDetector(TechnoClass * detector)
{
	// Detectors.AddItem inlined (the vector grows by its increment when
	// full and allowed to); a failure to grow drops the detector silently.
	Detectors.AddItem(detector);
}

// gamemd 0x4390D0 BombListClass::RemoveDetector(TechnoClass *)
void BombListClass::RemoveDetector(TechnoClass * detector)
{
	// FindItemIndex through the vtable, then RemoveItem inlined.
	int const index = Detectors.FindItemIndex(detector);
	if (index != -1 && index < Detectors.Count) {
		Detectors.RemoveItem(index);
	}
}

// gamemd 0x439150 BombListClass::PointerGotInvalid(AbstractClass *)
void BombListClass::PointerGotInvalid(AbstractClass * invalid)
{
	// The pointer is looked for among the bombs (not the detectors) and
	// removed from there when found.
	BombClass * const asBomb = static_cast<BombClass *>(invalid);
	int const index = Bombs.FindItemIndex(asBomb);
	if (index != -1 && index < Bombs.Count) {
		Bombs.RemoveItem(index);
	}
	// A bomb whose planter is going away keeps no pointer to it.
	for (int i = 0; i < Bombs.Count; ++i) {
		BombClass * bomb = Bombs.Items[i];
		// Compared as addresses: TechnoClass is not yet derived from
		// AbstractClass here (MERGE).
		if (bomb != nullptr && static_cast<void const *>(bomb->Owner) == static_cast<void const *>(invalid)) {
			bomb->Owner = nullptr;
		}
	}
}

#include "audio/vocclass.h"
#include "house/houseclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "techno/technoclass.h"
#include "types/technotypeclass.h"

// gamemd 0x438BF0 BombListClass::Update()
void BombListClass::Update()
{
	for (int i = Bombs.Count - 1; i >= 0; --i) {
		BombClass * const bomb = Bombs.Items[i];
		if (bomb == nullptr) {
			Bombs.RemoveItem(i); // in line
		} else if (bomb->Target == nullptr) { // +0x2C
			delete bomb; // slot 8 with 1
			Bombs.RemoveItem(i); // in line
		}
	}

	for (int i = Bombs.Count - 1; i >= 0; --i) {
		BombClass * const bomb = Bombs.Items[i];
		if (bomb->TickSound == -1) { // +0x50
			continue;
		}
		ObjectClass * const target = bomb->Target;
		if (target->InLimbo) { // +0x81
			bomb->Audio.Stop(); // 0x405D40; +0x3C
			bomb->ShouldPlayTickingSound = 0; // +0x54
		} else if (bomb->ShouldPlayTickingSound == 0) {
			CoordStruct const where = target->Location; // +0x9C
			VocClass::PlayAt(bomb->TickSound, where, &bomb->Audio); // 0x7509E0
			bomb->ShouldPlayTickingSound = 1;
		} else {
			CoordStruct const where = target->Location;
			VocClass::UpdateAt(where, &bomb->Audio); // 0x750D40
		}
	}

	if (UpdateDelay > 0) { // +0x30
		--UpdateDelay;
		return;
	}
	UpdateDelay = 45;
	for (int i = Bombs.Count - 1; i >= 0; --i) {
		BombClass * const bomb = Bombs.Items[i];
		bool const wasVisible = bomb->Target->BombVisible; // +0x68
		bool visible = false;
		if (bomb->OwnerHouse->IsControlledByCurrentPlayer()) { // +0x28; 0x50B6F0
			visible = true;
		} else {
			for (int j = 0; j < Detectors.Count; ++j) {
				TechnoClass * const detector = Detectors.Items[j];
				if (!detector->GetOwningHouse()->IsControlledByCurrentPlayer()) { // slot 15
					continue;
				}
				CoordStruct targetBuffer;
				CoordStruct const & at = *bomb->Target->GetCoords(&targetBuffer); // slot 18
				CoordStruct detectorBuffer;
				CoordStruct const & from = *detector->GetCoords(&detectorBuffer);
				double const dx = static_cast<double>(from.X - at.X);
				double const dy = static_cast<double>(from.Y - at.Y);
				double const dz = static_cast<double>(from.Z - at.Z);
				// x87: dx * dx + dy * dy, then + dz * dz, stored as a double
				// (the integer squares are exact).
				double const squares = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy)),
					FPU::Chop_Multiply(dz, dz));
				int const distance = FPU::Ftol(Math::sqrt(squares)); // 0x4CAC40, 0x7C5F00
				if (distance < detector->GetTechnoType()->BombSight * 256) { // slot 33; +0x5F8
					visible = true;
					break;
				}
			}
		}
		bomb->Target->BombVisible = visible;
		if (visible != wasVisible) {
			bomb->Target->NeedsRedraw = true; // +0x80
		}
	}
}

// gamemd 0x439110 BombListClass::Clear() (?)
void BombListClass::Clear()
{
	UpdateDelay = 45; // +0x30
	int const bombs = Bombs.Capacity;
	Bombs.Clear();                     // slot 3
	Bombs.SetCapacity(bombs, nullptr); // slot 2
	int const detectors = Detectors.Capacity;
	Detectors.Clear();
	Detectors.SetCapacity(detectors, nullptr);
}
