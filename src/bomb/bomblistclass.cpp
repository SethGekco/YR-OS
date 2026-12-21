#include "bomb/bomblistclass.h"

#include "bomb/bombclass.h"

// gamemd 0x40B540 BombListClass::Instance initializer (?)
// gamemd 0x40B5C0 BombListClass::Instance exit routine (?)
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
#include "library/delta6.h"
#include "library/gamma1.h"
#include "library/library.h"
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
			if constexpr (Library::Points) {
				// LIBRARY Gamma1 IvanBomb.* (Ares 0.1): its keys dropped.
				Library::Gamma1::Forget_Bomb(bomb);
			}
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
		if (bomb->OwnerHouse->IsControlledByCurrentPlayer() // +0x28; 0x50B6F0
			// LIBRARY Delta6 (Phobos 0.6): the observer sees every bomb.
			|| (Library::Points && Library::Delta6::Observer_Sees_Bombs())) {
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
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IvanBomb.* (Ares 0.1): every bomb's keys dropped.
		Library::Gamma1::Forget_Bombs();
	}
	UpdateDelay = 45; // +0x30
	int const bombs = Bombs.Capacity;
	Bombs.Clear();                     // slot 3
	Bombs.SetCapacity(bombs, nullptr); // slot 2
	int const detectors = Detectors.Capacity;
	Detectors.Clear();
	Detectors.SetCapacity(detectors, nullptr);
}

// The exit routine 0x40B5C0 (marked on the instance above): Clear (0x439110)
// on 0x87F5D8, then the destructors of Detectors (+0x18) and Bombs in line.
BombListClass::~BombListClass()
{
	Clear();
	// The members' destructors free the storage Clear made again.
}

#include "game/globals.h"
#include "platform/com.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x438E70 BombListClass::Plant(TechnoClass*, ObjectClass*)
void BombListClass::Plant(TechnoClass * planter, ObjectClass * target)
{
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 (Ares 0.1): any kind of planter.
		if (!Library::Gamma1::Plants_Bombs(planter) || target == nullptr || target->AttachedBomb != nullptr) {
			return;
		}
	} else {
		if (planter == nullptr || planter->WhatAmI() != AbstractType::Infantry // slot 11
			|| target == nullptr || target->AttachedBomb != nullptr) { // +0x38
			return;
		}
	}
	// operator new(0x5C) and the constructor (0x4385D0), inlined.
	BombClass * const bomb = GameNew<BombClass>();
	// A failed allocation is used anyway (a null this faults).
	if constexpr (Fixes::Enabled) {
		// FIX BombPlantNoMemory: the executable fills in the null answer
		// of a failed allocation (a fault); this plants nothing.
		if (bomb == nullptr) {
			return;
		}
	}
	bomb->OwnerHouse = planter->GetOwningHouse(); // +0x28; slot 15
	bomb->Owner = planter;                        // +0x24
	bomb->Target = target;                        // +0x2C
	bomb->PlantingFrame = Unsorted::CurrentFrame; // +0x34; 0xA8ED84
	bomb->DeathBomb = 0;                          // +0x30
	bomb->DetonationFrame = RulesClass::Instance->IvanTimedDelay + bomb->PlantingFrame; // +0x38; 0x8871E0 +0xFD0
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IvanBomb.* (Ares 0.1): the planting weapon's
		// keys, its Delay= and TickingSound= at once.
		Library::Gamma1::Arm_Bomb(bomb);
	}
	target->AttachedBomb = bomb;
	Bombs.AddItem(bomb); // inlined
	UpdateDelay = 1; // +0x30
	if constexpr (Library::Points) {
		// LIBRARY Gamma1 IvanBomb.AttachSound= (Ares 0.1).
		int const sound = Library::Gamma1::Bomb_Attach_Sound(bomb, RulesClass::Instance->BombAttachSound);
		if (sound != -1 && planter->Owner->IsControlledByCurrentPlayer()) {
			VocClass::PlayAt(sound, target->Location, nullptr);
		}
	} else {
		if (RulesClass::Instance->BombAttachSound != -1 // +0x210
			&& planter->Owner->IsControlledByCurrentPlayer()) { // +0x21C; 0x50B6F0
			VocClass::PlayAt(RulesClass::Instance->BombAttachSound, target->Location, nullptr); // 0x7509E0; +0x9C
		}
	}
}

// gamemd 0x4391C0 BombListClass::Save(IStream *) (?)
long BombListClass::Save(IStream * stream)
{
	int count = Bombs.Count; // +0x10
	long result = stream->Write(&count, 4, nullptr); // slot +0x10
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char bytes[4];
		TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(Bombs.Items[i])); // the pointer's 32-bit id
		result = stream->Write(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	count = Detectors.Count; // +0x28
	result = stream->Write(&count, 4, nullptr);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char bytes[4];
		TriggerImage::Put32(bytes, 0, TriggerImage::IdOf(Detectors.Items[i])); // +0x1C
		result = stream->Write(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
	}
	return result;
}

namespace {

// One list of BombListClass::Load: the count, the ids appended, then the
// first `count` entries to the swizzle manager (0x6CF240 on 0xB0C110),
// unchecked. The last read's answer. Modelling: the executable reads the
// count over its argument's word, so a stream that delivers fewer than 4
// bytes leaves part of the stream's 32-bit address there; a host address
// is no such number, so the count starts at 0 here.
template<class T>
long LoadList(IStream * stream, DynamicVectorClass<T *> & list)
{
	int count = 0;
	long result = stream->Read(&count, 4, nullptr); // slot +0x0C
	if (static_cast<int>(result) < 0) {
		return result;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char bytes[4] = {};
		result = stream->Read(bytes, 4, nullptr);
		if (static_cast<int>(result) < 0) {
			return result;
		}
		list.AddItem(TriggerImage::FromId<T>(TriggerImage::Get32(bytes, 0))); // inlined
	}
	int walked = count;
	if constexpr (Fixes::Enabled) {
		// FIX BombListLoadSwizzleBound: the executable hands the swizzle
		// manager the first `count` slots whether the list took that many
		// or not (slots past its storage, written through later); this
		// hands only those the list holds.
		if (walked > list.Count) {
			walked = list.Count;
		}
	}
	for (int i = 0; i < walked; ++i) {
		SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&list.Items[i]));
	}
	return result;
}

} // namespace

// gamemd 0x439260 BombListClass::Load(IStream *) (?)
long BombListClass::Load(IStream * stream)
{
	long const result = LoadList(stream, Bombs);
	if (static_cast<int>(result) < 0) {
		return result;
	}
	return LoadList(stream, Detectors);
}
