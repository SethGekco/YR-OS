#include "lighting/lightsourceclass.h"

#include "game/initialvalues.h"

#include "cell/cellclass.h"
#include "game/game.h"
#include "game/gameoptionsclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/millisecondtimerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x554640 LightSourceClass::Array initializer (?)
// gamemd 0x554680 LightSourceClass::Array exit routine (?)
DynamicVectorClass<LightSourceClass *> LightSourceClass::Array; // 0xABCA10
// gamemd 0x5546C0 LightSourceClass::PendingCells initializer (?)
// gamemd 0x554700 LightSourceClass::PendingCells exit routine (?)
DynamicVectorClass<LightSourceClass::PendingCellClass *> LightSourceClass::PendingCells; // 0xABCA40
bool LightSourceClass::LightingEnabled = true; // 0x829AE4
unsigned LightSourceClass::UpdateCount = 0;    // 0xABCA74
unsigned LightSourceClass::LastOfferCount = 0; // 0xABCA78
unsigned LightSourceClass::OfferInterval = 50; // 0x829AE8
int LightSourceClass::ScanIndex = 0;           // 0xABCA7C
int LightSourceClass::ScanRemaining = 0;       // 0xABCA80
bool LightSourceClass::ScanDone = false;       // 0xABCA84

// gamemd 0x554760 LightSourceClass::LightSourceClass(int, int, int, int, int, int, int, int)
LightSourceClass::LightSourceClass(int x, int y, int z, int visibility, int intensity, int red, int green, int blue)
{
	LightIntensity = intensity;
	LightTint[0] = red;
	LightTint[1] = green;
	LightTint[2] = blue;
	DetailLevel = 2;
	Location.X = x;
	Location.Y = y;
	Location.Z = z;
	LightVisibility = visibility;
	Activated = false;
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x554830 LightSourceClass::LightSourceClass()
LightSourceClass::LightSourceClass()
{
	LightIntensity = 0; // +0x24
	LightTint[0] = 0;   // +0x28
	LightTint[1] = 0;
	LightTint[2] = 0;
	Location = CoordStruct{InitialValues::g_abca00, InitialValues::g_abca04, InitialValues::g_abca08}; // +0x38; 0xABCA00
	LightVisibility = 0; // +0x44
	Activated = false;   // +0x48
	Array.AddItem(this); // inlined in the original
}

// gamemd 0x5548E0 LightSourceClass::LightSourceClass(noinit_t) (?)
void LightSourceClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words: nothing a field holds changes.
}

// (0x554910 is the non-deleting copy of the same body.)
// gamemd 0x555150 LightSourceClass::~LightSourceClass() (deleting)
// gamemd 0x554910 LightSourceClass::~LightSourceClass()
LightSourceClass::~LightSourceClass()
{
	AnnounceExpiredPointer(this, true); // 0x7258D0
	// Array.Remove, in line: the first entry for this light goes.
	LightSourceClass * const self = this;
	int const index = Array.FindItemIndex(self); // slot 4
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	if (Activated) {
		Activated = false;
		UpdateCells(false); // 0x554AF0
	}
	// AbstractClass::~AbstractClass (0x4101F0) follows.
}

// gamemd 0x5549A0 LightSourceClass::DeleteAll() (?)
void LightSourceClass::DeleteAll()
{
	LightingEnabled = false; // 0x829AE4
	while (Array.Count != 0) {
		if (Array.Items[0] != nullptr) {
			delete Array.Items[0]; // slot 8 with 1
		}
		// Quirk kept: the front entry goes as well, though the destructor
		// already took the light out of Array; the light behind it then
		// leaves Array undeleted (it lives on, unlisted). Count is checked
		// against 0 first (RemoveItem in line).
		if (Array.Count > 0) {
			Array.RemoveItem(0);
		}
	}
	while (PendingCells.Count != 0) {
		::operator delete(PendingCells.Items[0]); // 0x7C8B3D
		if (PendingCells.Count > 0) {
			PendingCells.RemoveItem(0);
		}
	}
	LightingEnabled = true;
}

// gamemd 0x554A60 LightSourceClass::Activate(DWORD)
void LightSourceClass::Activate(bool deferred)
{
	if (!Activated) {
		Activated = true;
		UpdateCells(deferred);
	}
}

// gamemd 0x554A80 LightSourceClass::Deactivate(DWORD)
void LightSourceClass::Deactivate(bool deferred)
{
	if (Activated) {
		Activated = false;
		UpdateCells(deferred);
	}
}

// gamemd 0x554AA0 LightSourceClass::ChangeLevels(int, TintStruct, char)
void LightSourceClass::ChangeLevels(int intensity, int red, int green, int blue, bool deferred)
{
	// Quirk kept: green is not compared, and blue is compared with the
	// stored red.
	if (LightIntensity == intensity && LightTint[0] == red && LightTint[0] == blue) { // +0x24, +0x28
		return;
	}
	LightIntensity = intensity;
	LightTint[0] = red;
	LightTint[1] = green;
	LightTint[2] = blue;
	if (Activated) { // +0x48
		UpdateCells(deferred);
	}
}

// gamemd 0x554AF0 LightSourceClass::UpdateCells(bool) (?)
void LightSourceClass::UpdateCells(bool deferred)
{
	if (!LightingEnabled || DetailLevel > GameOptionsClass::Instance.DetailLevel) { // 0x829AE4; +0x34; 0xA8EB78
		return;
	}
	if (deferred && PendingCells.Count != 0) {
		UpdateLightConverts(0, true); // the old queue first, whole
	}
	// The cell under the light and the reach in cells, each divided by
	// 256 toward zero; the reach one more.
	short const centreX = static_cast<short>(Location.X / 256); // +0x38
	short const centreY = static_cast<short>(Location.Y / 256); // +0x3C
	int const reach = LightVisibility / 256 + 1; // +0x44
	for (int dy = -reach; dy <= reach; ++dy) {
		for (int dx = -reach; dx <= reach; ++dx) {
			CellStruct const cell{static_cast<short>(dx + centreX), static_cast<short>(dy + centreY)};
			if (cell.X < 0 || cell.X >= 0x200 || cell.Y < 0 || cell.Y >= 0x200) {
				continue;
			}
			if (!MapClass::Instance.IsCellAllocated(cell)) { // 0x5657E0
				continue;
			}
			int const ox = cell.X * 256 + 128 - Location.X;
			int const oy = cell.Y * 256 + 128 - Location.Y;
			// The squares as 32-bit products, wrapping as in the executable.
			int const squares = static_cast<int>(static_cast<unsigned>(oy) * static_cast<unsigned>(oy)
				+ static_cast<unsigned>(ox) * static_cast<unsigned>(ox));
			int const distance = FPU::Ftol(Math::sqrt(static_cast<double>(squares))); // 0x4CAC40, 0x7C5F00
			if (distance > LightVisibility) {
				continue;
			}
			if (!deferred) {
				MapClass::Instance.GetCellAt(cell)->InitLightConvert(nullptr, 0x10000, 0, 1000, 1000, 1000); // 0x5657A0, 0x483E30
				continue;
			}
			// The executable queues a null pointer when the allocation fails;
			// it does not fail here.
			PendingCellClass * const pending = new PendingCellClass; // 0x14 bytes
			pending->Cell = cell;
			PendingCells.AddItem(pending); // in line; a vector that cannot grow loses the cell (and leaks it)
		}
	}
	MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
}

// gamemd 0x554D50 LightSourceClass::UpdateLightConverts(int)
void LightSourceClass::UpdateLightConverts(int budget, bool force)
{
	MillisecondTimerClass const & clock = MillisecondTimerClass::Lighting; // 0x884D88
	double const start = static_cast<double>(clock.Milliseconds()); // 0x5B1E40, kept as a double
	++UpdateCount;
	if (PendingCells.Count != 0 && !ScanDone) {
		bool scan = true;
		if (ScanIndex <= 0) {
			// A new round from the end of the queue.
			ScanRemaining = PendingCells.Count;
			ScanIndex = PendingCells.Count - 1;
			scan = ScanIndex >= 0;
		}
		while (scan) {
			// Every 16th position the time is looked at (not when forced).
			if (!force && (ScanIndex & 0xF) == 0xF) {
				long double const elapsed = clock.Milliseconds() - start;
				if (!(static_cast<long double>(budget) > elapsed)) {
					break;
				}
			}
			PendingCellClass * const pending = PendingCells.Items[ScanIndex];
			if (pending->Convert == nullptr) {
				LightConvertClass * convert = nullptr;
				int scale = 0;
				int lights = 0;
				int ambient = 0;
				int normal = 0;
				int terrain = 0;
				MapClass::Instance.GetCellAt(pending->Cell)->GetLightConvert(&convert, &scale, &lights, &ambient, &normal, &terrain); // 0x484050
				pending->Convert = convert;
				pending->Scale = scale;
				pending->Lights = static_cast<unsigned short>(lights);
				pending->Ambient = static_cast<unsigned short>(ambient);
				pending->Normal = static_cast<unsigned short>(normal);
				pending->Terrain = static_cast<unsigned short>(terrain);
			}
			--ScanRemaining;
			--ScanIndex;
			scan = ScanIndex >= 0;
		}
		if (ScanRemaining <= 0) {
			ScanDone = true;
		}
	}
	double const budgetMs = static_cast<double>(budget);
	long double const left = budgetMs - (clock.Milliseconds() - start);
	// Applied only by a call with at least `budget` - 1 of its
	// milliseconds left (the integer wraps as in the executable).
	int const almostAll = static_cast<int>(static_cast<unsigned>(budget) - 1u);
	if (ScanDone && (force || !(left < static_cast<long double>(almostAll)))) {
		for (int i = 0; i < PendingCells.Count; ++i) {
			PendingCellClass * const pending = PendingCells.Items[i];
			MapClass::Instance.GetCellAt(pending->Cell)->InitLightConvert(pending->Convert, pending->Scale, pending->Lights,
				pending->Ambient, pending->Normal, pending->Terrain); // 0x483E30, the shorts zero-extended
			delete pending; // 0x7C8B3D
		}
		// The vector's storage goes too (when it is its own), in line.
		PendingCells.Count = 0;
		if (PendingCells.Items != nullptr && PendingCells.IsAllocated) {
			::operator delete(PendingCells.Items);
			PendingCells.Items = nullptr;
		}
		PendingCells.IsAllocated = false;
		PendingCells.Capacity = 0;
		ScanDone = false;
		MapClass::Instance.RedrawSidebar(1); // 0x4F42F0
	}
	long double const rest = budgetMs - (clock.Milliseconds() - start);
	if (!(rest > 0.0L) || UpdateCount <= LastOfferCount + OfferInterval) { // unsigned
		return;
	}
	// Half the time left, at most one millisecond, truncated: the
	// executable passes it to Game::AlwaysFalse (0x544FF0), which takes no
	// notice of it and answers false.
	long double const half = rest * 0.5L;
	(void)FPU::Ftol(static_cast<double>(half < 1.0L ? half : 1.0L));
	bool const more = Game::AlwaysFalse();
	LastOfferCount = UpdateCount;
	OfferInterval = more ? 1 : 50;
}

// gamemd 0x555080 LightSourceClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL LightSourceClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u); // E_POINTER
	}
	// The four dwords 0x6F9C48F0, 0x11D21207, 0x60007481, 0xB55B0508.
	*id = ClassID{0x6F9C48F0, 0x1207, 0x11D2, {0x81, 0x74, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

// gamemd 0x555070 LightSourceClass::ComputeCRC(CRCEngine &) const
void LightSourceClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

// gamemd 0x5550C0 LightSourceClass::Load(IStream *)
long OPENYR_SYSTEM_CALL LightSourceClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The loading constructor: AbstractClass's (0x4101C0, nothing to do
	// here) and the four vtables (0x7ED028, 0x7ED00C, 0x7ED004, 0x7ECFFC),
	// the language's part.
	return 0;
}

// gamemd 0x555110 LightSourceClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL LightSourceClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	if (static_cast<int>(result) < 0) {
		return result;
	}
	return 0;
}

void LightSourceClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	if (Size() < 0x4C) {
		return;
	}
	Put32(image, 0x24, static_cast<unsigned>(LightIntensity));
	for (int i = 0; i < 3; ++i) {
		Put32(image, 0x28 + 4 * i, static_cast<unsigned>(LightTint[i]));
	}
	Put32(image, 0x34, static_cast<unsigned>(DetailLevel));
	Put32(image, 0x38, static_cast<unsigned>(Location.X));
	Put32(image, 0x3C, static_cast<unsigned>(Location.Y));
	Put32(image, 0x40, static_cast<unsigned>(Location.Z));
	Put32(image, 0x44, static_cast<unsigned>(LightVisibility));
	image[0x48] = Activated ? 1 : 0;
}

void LightSourceClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	if (Size() < 0x4C) {
		return;
	}
	LightIntensity = static_cast<int>(Get32(image, 0x24));
	for (int i = 0; i < 3; ++i) {
		LightTint[i] = static_cast<int>(Get32(image, 0x28 + 4 * i));
	}
	DetailLevel = static_cast<int>(Get32(image, 0x34));
	Location = CoordStruct{static_cast<int>(Get32(image, 0x38)), static_cast<int>(Get32(image, 0x3C)),
		static_cast<int>(Get32(image, 0x40))};
	LightVisibility = static_cast<int>(Get32(image, 0x44));
	Activated = image[0x48] != 0;
}

// w7b vector instantiations. The executable holds these members of the
// vector templates as functions of their own next to LightSourceClass; each
// is, instruction for instruction after renaming, the template body
// converted in runtime/vectorclass.h (SetCapacity 0x40B9A0 / 0x477E10,
// Clear 0x477D20 / 0x40B640, FindItemIndex 0x40BB90, the constructor
// 0x477BE0), compared mechanically on the pseudocode.
// gamemd 0x555300 VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool VectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x5553B0 VectorClass<LightSourceClass *>::Clear()
template void VectorClass<LightSourceClass *>::Clear();
// gamemd 0x555440 DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *)
template bool DynamicVectorClass<LightSourceClass *>::SetCapacity(int, LightSourceClass * *);
// gamemd 0x555200 DynamicVectorClass<LightSourceClass *>::Clear()
template void DynamicVectorClass<LightSourceClass *>::Clear();
// gamemd 0x5554F0 DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const
template int DynamicVectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const;
// gamemd 0x555560 VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool VectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555610 VectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void VectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x5556A0 DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *)
template bool DynamicVectorClass<LightSourceClass::PendingCellClass *>::SetCapacity(int, LightSourceClass::PendingCellClass * *);
// gamemd 0x555260 DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear()
template void DynamicVectorClass<LightSourceClass::PendingCellClass *>::Clear();
// gamemd 0x555750 DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const
template int DynamicVectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const;

// gamemd 0x5558E0 Lighting::NormalizeTint(int *, int *, int *, int *, int *) (?)
void Lighting::NormalizeTint(int * scale, int * intensity, int * red, int * green, int * blue)
{
	// Zero for anything not above zero, then at most 2000.
	*red = *red <= 0 ? 0 : *red;
	*green = *green <= 0 ? 0 : *green;
	*blue = *blue <= 0 ? 0 : *blue;
	*red = *red >= 2000 ? 2000 : *red;
	*green = *green >= 2000 ? 2000 : *green;
	*blue = *blue >= 2000 ? 2000 : *blue;

	*scale = 0x10000;
	int const r = *red;
	int const g = *green;
	if (!(r == 1000 && g == 1000 && *blue == 1000)) {
		bool neutral = false;
		if (g <= r && r >= *blue) {
			// Red leads. component * 65536.0 (0x7ED088) * 0.001 (0x7E3818),
			// each product chopped as the x87 does.
			double const product = FPU::Chop_Multiply(static_cast<double>(r) * 65536.0, 0.001);
			*scale = FPU::Ftol(product);
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*red = 1000;
				// Divided by the product itself, not by the truncated scale.
				*green = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*green) * 65536.0, product));
				*blue = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*blue) * 65536.0, product));
			}
		} else if (g > r && g >= *blue) {
			// Green leads.
			*scale = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(g) * 65536.0, 0.001));
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*green = 1000;
				*red = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*red) * 65536.0, static_cast<double>(*scale)));
				*blue = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*blue) * 65536.0, static_cast<double>(*scale)));
			}
		} else {
			// Blue leads.
			*scale = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(*blue) * 65536.0, 0.001));
			if (*scale < 0x42) {
				neutral = true;
			} else {
				*blue = 1000;
				*red = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*red) * 65536.0, static_cast<double>(*scale)));
				*green = FPU::Ftol(FPU::Chop_Divide(static_cast<double>(*green) * 65536.0, static_cast<double>(*scale)));
			}
		}
		if (neutral) {
			*scale = 0x10000;
			*red = 1000;
			*green = 1000;
			*blue = 1000;
			*intensity = 0;
		} else {
			// A signed 32-bit product, shifted down arithmetically.
			*intensity = static_cast<int>(static_cast<unsigned>(*scale) * static_cast<unsigned>(*intensity)) >> 16;
		}
	}
	if (*intensity >= 2000) {
		*intensity = 2000;
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for LightSourceClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x555780 VectorClass<LightSourceClass *>::~VectorClass() (deleting)
// gamemd 0x5557D0 DynamicVectorClass<LightSourceClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LightSourceClass *>::~VectorClass();
// gamemd 0x5552C0 VectorClass<LightSourceClass *>::operator==(VectorClass<LightSourceClass *> const &) const
template bool VectorClass<LightSourceClass *>::operator==(VectorClass<LightSourceClass *> const &) const;
// gamemd 0x5553E0 VectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const
template int VectorClass<LightSourceClass *>::FindItemIndex(LightSourceClass * const &) const;
// gamemd 0x555420 VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const
// gamemd 0x555230 VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LightSourceClass *>::GetItemIndex(LightSourceClass * const *) const;
// gamemd 0x555250 VectorClass<LightSourceClass *>::GetItem(int) const
template LightSourceClass * VectorClass<LightSourceClass *>::GetItem(int) const;

// The vector functions the executable holds for
// LightSourceClass::PendingCellClass *: each is a template body of
// runtime/vectorclass.h again (tools/vectors.py compared its normalized
// pseudocode with a converted instantiation, which ledger/vectors.tsv names).
// gamemd 0x555820 VectorClass<LightSourceClass::PendingCellClass *>::~VectorClass() (deleting)
// gamemd 0x555870 DynamicVectorClass<LightSourceClass::PendingCellClass *>::~DynamicVectorClass() (deleting)
template VectorClass<LightSourceClass::PendingCellClass *>::~VectorClass();
// gamemd 0x555520 VectorClass<LightSourceClass::PendingCellClass *>::operator==(VectorClass<LightSourceClass::PendingCellClass *> const &) const
template bool VectorClass<LightSourceClass::PendingCellClass *>::operator==(VectorClass<LightSourceClass::PendingCellClass *> const &) const;
// gamemd 0x555640 VectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const
template int VectorClass<LightSourceClass::PendingCellClass *>::FindItemIndex(LightSourceClass::PendingCellClass * const &) const;
// gamemd 0x555680 VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const
// gamemd 0x555290 VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<LightSourceClass::PendingCellClass *>::GetItemIndex(LightSourceClass::PendingCellClass * const *) const;
// gamemd 0x5552B0 VectorClass<LightSourceClass::PendingCellClass *>::GetItem(int) const
template LightSourceClass::PendingCellClass * VectorClass<LightSourceClass::PendingCellClass *>::GetItem(int) const;
