#include "animtype/animtypeclass.h"

#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "object/imagename.h"
#include "object/pointerexpirednotification.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"  // ClassID

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x4E74E0 AnimTypeClass::Array initializer (?)
// gamemd 0x4E7520 AnimTypeClass::Array exit routine (?)
DynamicVectorClass<AnimTypeClass *> AnimTypeClass::Array; // 0x8B4150
AnimTypeClass **& AnimTypeClass::ArrayItems = AnimTypeClass::Array.Items; // 0x8B4154
int & AnimTypeClass::ArrayCount = AnimTypeClass::Array.Count;              // 0x8B4160

// gamemd 0x427530 AnimTypeClass::AnimTypeClass(const char*)
// The stores in the executable's order.
AnimTypeClass::AnimTypeClass(char const * id)
	: ObjectTypeClass(id) // 0x5F7090
{
	ArrayIndex = -1;            // +0x294
	MiddleFrameIndex = 0;       // +0x298
	MiddleFrameWidth = 0;       // +0x29C
	MiddleFrameHeight = 0;      // +0x2A0
	unknown_2A4 = 0;            // +0x2A4
	Damage = 0.0;               // +0x2A8
	Rate = 1;                   // +0x2B0
	Start = 0;                  // +0x2B4
	LoopStart = 0;              // +0x2B8
	LoopEnd = 0;                // +0x2BC
	End = 0;                    // +0x2C0
	LoopCount = 0;              // +0x2C4
	Next = nullptr;             // +0x2C8
	SpawnsParticle = -1;        // +0x2CC
	NumParticles = 0;           // +0x2D0
	DetailLevel = 0;            // +0x2D4
	TranslucencyDetailLevel = 0; // +0x2D8
	RandomLoopDelayMin = 0;     // +0x2DC
	RandomLoopDelayMax = 0;     // +0x2E0
	RandomRateMin = 0;          // +0x2E4
	RandomRateMax = 0;          // +0x2E8
	Translucency = 0;           // +0x2EC
	Spawns = nullptr;           // +0x2F0
	SpawnCount = 0;             // +0x2F4
	Report = -1;                // +0x2F8
	StopSound = -1;             // +0x2FC
	BounceAnim = nullptr;       // +0x300
	ExpireAnim = nullptr;       // +0x304
	TrailerAnim = nullptr;      // +0x308
	TrailerSeperation = 0;      // +0x30C
	// 0x3FE99999A0000000: the float 0.8 widened.
	Elasticity = std::bit_cast<double>(std::uint64_t{0x3FE99999A0000000}); // +0x310
	MinZVel = 3.5;              // +0x318
	unknown_double_320 = 3.5;   // +0x320
	MaxXYVel = 15.0;            // +0x328
	Warhead = nullptr;          // +0x330
	DamageRadius = 0;           // +0x334
	TiberiumSpawnType = nullptr; // +0x338
	TiberiumSpreadRadius = 0;   // +0x33C
	YSortAdjust = 0;            // +0x340
	YDrawOffset = 0;            // +0x344
	ZAdjust = 0;                // +0x348
	MakeInfantry = -1;          // +0x34C
	RunningFrames = 0;          // +0x350
	IsFlamingGuy = false;       // +0x354
	IsVeins = false;            // +0x355
	IsMeteor = false;           // +0x356
	TiberiumChainReaction = false; // +0x357
	IsTiberium = false;         // +0x358
	HideIfNoOre = false;        // +0x359
	Bouncer = false;            // +0x35A
	Tiled = false;              // +0x35B
	ShouldUseCellDrawer = true; // +0x35C
	UseNormalLight = false;     // +0x35D
	DemandLoad = false;         // +0x35E
	FreeLoad = false;           // +0x35F
	IsAnimatedTiberium = false; // +0x360
	AltPalette = false;         // +0x361
	Normalized = false;         // +0x362
	Layer = Layer::Air;         // +0x364 (3)
	DoubleThick = false;        // +0x368
	Flat = false;               // +0x369
	Translucent = false;        // +0x36A
	Scorch = false;             // +0x36B
	Flamer = false;             // +0x36C
	Crater = false;             // +0x36D
	ForceBigCraters = false;    // +0x36E
	Sticky = false;             // +0x36F
	PingPong = false;           // +0x370
	Reverse = false;            // +0x371
	Shadow = false;             // +0x372
	PsiWarning = false;         // +0x373
	ShouldFogRemove = true;     // +0x374
	// The four vtable pointers, then the id through the interface at +0x04
	// (0x410230).
	Create_ID();
	// ObjectTypeClass's flags an animation type has its own way.
	IsLogic = true;             // +0x234
	RadarInvisible = true;      // +0x22F
	Selectable = false;         // +0x230
	LegalTarget = false;        // +0x231
	Insignificant = true;       // +0x232
	Immune = true;              // +0x233
	AllowCellContent = false;   // +0x235
	// DynamicVectorClass::AddItem inlined twice (growth through slot 2):
	// Array (0x8B4150), then the invalid-type notification list (0xB0F670).
	AnimTypeClass * const self = this;
	Array.AddItem(self);
	AbstractClass * const listener = this;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(listener);
	// The place in Array, by an inlined scan from the first (-1 when the
	// append failed and it is not there).
	ArrayIndex = -1;
	for (int i = 0; i < Array.Count; ++i) {
		if (Array.Items[i] == this) {
			ArrayIndex = i;
			break;
		}
	}
}

// gamemd 0x427850 AnimTypeClass::AnimTypeClass(noinit_t) (?)
void AnimTypeClass::ConstructNoInit()
{
	ObjectTypeClass::ConstructNoInit(); // 0x5F7320
	// The four vtable words (0x7E3608 ..) have no counterpart here.
}

// gamemd 0x427880 AnimTypeClass::~AnimTypeClass()
// gamemd 0x428EA0 AnimTypeClass::~AnimTypeClass() (deleting)
AnimTypeClass::~AnimTypeClass()
{
	// The vtables again, then each list's search (its slot 4, an equality
	// scan from the first) and DynamicVectorClass::RemoveItem inlined: the
	// invalid-type notification list (0xB0F670) first, then Array.
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	AbstractClass * const listener = this;
	int index = listeners.FindItemIndex(listener);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	AnimTypeClass * const self = this;
	index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// Then ObjectTypeClass::~ObjectTypeClass (0x5F7400).
}

// gamemd 0x428B80 AnimTypeClass::FindOrAllocate(char const *)
AnimTypeClass * AnimTypeClass::FindOrAllocate(char const * name)
{
	// The two names that mean no type: the strings at 0x817474 and
	// 0x817694 (a __fastcall: the name in ECX).
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) { // 0x7C8D20
		return nullptr;
	}
	for (int i = 0; i < Array.Count; ++i) {
		if (Platform_Stricmp(Array.Items[i]->ID, name) == 0) { // +0x24
			return Array.Items[i];
		}
	}
	return GameNew<AnimTypeClass>(name); // 0x378 bytes; 0x427530
}

// gamemd 0x428F70 AnimTypeClass::FindOrAllocateIn(char const *, DynamicVectorClass<AnimTypeClass *> const &) (?)
AnimTypeClass * AnimTypeClass::FindOrAllocateIn(char const * name, DynamicVectorClass<AnimTypeClass *> const & array)
{
	if (Platform_Stricmp("<none>", name) == 0 || Platform_Stricmp("none", name) == 0) { // 0x817474, 0x817694
		return nullptr;
	}
	for (int i = 0; i < array.Count; ++i) { // +0x10, +0x04
		if (Platform_Stricmp(array.Items[i]->ID, name) == 0) { // +0x24
			return array.Items[i];
		}
	}
	return GameNew<AnimTypeClass>(name);
}

// gamemd 0x428970 AnimTypeClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL AnimTypeClass::Save(IStream * stream, int clearDirty)
{
	long const result = ObjectTypeClass::Save(stream, clearDirty); // 0x5F9950
	if (static_cast<int>(result) >= 0) {
		return 0;
	}
	return result;
}

// gamemd 0x427C90 AnimTypeClass::NameOf(int) (?)
char const * AnimTypeClass::NameOf(int index)
{
	if (static_cast<unsigned>(index) > static_cast<unsigned>(Array.Count)) { // 0x8B4160
		return "";
	}
	if constexpr (Fixes::Enabled) {
		// FIX AnimTypeNameOfCount: the executable lets the count itself
		// through and reads the word after the last item; this answers "".
		if (index == Array.Count) {
			return "";
		}
	}
	return Array.Items[index]->ID; // 0x8B4154; +0x24
}

// gamemd 0x427CB0 AnimTypeClass::FindIndex(char const *)
int AnimTypeClass::FindIndex(char const * id)
{
	if (id != nullptr) {
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) {
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x422B20 AnimTypeClass::FindIndexUnlessNone(char const *) (?)
int AnimTypeClass::FindIndexUnlessNone(char const * id)
{
	if (id != nullptr && Platform_Stricmp(id, "<none>") != 0) { // the string at 0x817474
		for (int i = 0; i < ArrayCount; ++i) {
			if (Platform_Stricmp(ArrayItems[i]->ID, id) == 0) { // +0x24
				return i;
			}
		}
	}
	return -1;
}

// gamemd 0x428990 AnimTypeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL AnimTypeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0xAE8B33DA, 0x11D2061C, 0x6000A4AC, 0xB55B0508.
	*id = ClassID{0xAE8B33DA, 0x061C, 0x11D2, {0xAC, 0xA4, 0x00, 0x60, 0x08, 0x05, 0x5B, 0xB5}};
	return 0;
}

namespace {

// _makepath(name, null, null, file, extension) as both loaders call it
// (0x7C9FF0): the file name, then the extension with a dot before it
// unless it has one. The names here are far shorter than the 512-byte
// buffers.
void MakeImageName(char * name, char const * file, char const * extension)
{
	std::strcpy(name, file);
	if (extension[0] != '.') {
		std::strcat(name, ".");
	}
	std::strcat(name, extension);
}

} // namespace

// The original first prints "Freeing loaded image for %s" with the type's
// ImageFile through the compiled-out log (0x4068E0, dropped). The block is
// freed whatever ImageAllocated says.
// gamemd 0x428DE0 AnimTypeClass::FreeLoadedImage() (?)
void AnimTypeClass::FreeLoadedImage()
{
	if (DemandLoad && Image != nullptr && FreeLoad) { // +0x35E, +0xA4, +0x35F
		::operator delete(Image);
		Image = nullptr;
		ImageAllocated = false; // +0xA8
	}
}

// gamemd 0x428C30 AnimTypeClass::GetImage() const
SHPStruct * AnimTypeClass::GetImage() const
{
	AnimTypeClass * const self = const_cast<AnimTypeClass *>(this);
	if (self->Image != nullptr || !self->DemandLoad) { // +0xA4, +0x35E
		return self->Image;
	}
	// ("Demand loading image for %s" with Name goes to the debug log, a
	// no-op.)
	char name[0x200];
	MakeImageName(name, self->ImageFile[0] != '\0' ? self->ImageFile : self->ID, ".SHP"); // +0x1F8, +0x24
	if (self->Theater) { // +0x22C
		// The ID, not ImageFile, with the theater's extension (0x7E1BC6 +
		// theater * 0x70). The original indexes the table with whatever
		// the scenario holds; outside the six theaters it reads foreign
		// bytes as the extension, and the ".SHP" name is kept here.
		int const theater = ScenarioClass::Instance->Theater; // +0x1258
		if (theater >= 0 && theater < 6) {
			MakeImageName(name, self->ID, ::Theater::Array[theater].Extension);
		}
	} else if (self->NewTheater) { // +0x237
		ImageName_SetTheaterLetter(name, ScenarioClass::Instance->Theater); // 0x5F96B0
	}
	CCFileClass file(name); // 0x4739F0
	self->Image = static_cast<SHPStruct *>(file.ReadWholeFile()); // 0x4A3890
	if (self->Image != nullptr) {
		self->ImageAllocated = true; // +0xA8
	} else {
		ImageName_SetGenericLetter(name); // 0x5F9710
		CCFileClass generic(name);
		self->Image = static_cast<SHPStruct *>(generic.ReadWholeFile());
		if (self->Image != nullptr) {
			self->ImageAllocated = true;
		}
	}
	// Slot 40 for the scenario's theater: with DemandLoad set it only
	// measures the picture.
	self->Load2DArt(ScenarioClass::Instance->Theater);
	return self->Image;
}

// gamemd 0x427B50 AnimTypeClass::Load2DArt(int)
void AnimTypeClass::Load2DArt(int theater)
{
	if (!DemandLoad) { // +0x35E
		if (Theater) { // +0x22C
			LoadTheaterImage(); // 0x5F9070 (it reads the scenario's theater itself)
		} else {
			if (Image != nullptr && ImageAllocated) { // +0xA4, +0xA8
				::operator delete(Image);
				ImageAllocated = false;
			}
			Image = nullptr;
			char name[0x200];
			MakeImageName(name, ImageFile[0] != '\0' ? ImageFile : ID, ".SHP"); // +0x1F8, +0x24
			ImageName_SetTheaterLetter(name, theater); // 0x5F96B0
			Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // 0x5B40B0
			if (Image == nullptr) {
				ImageName_SetGenericLetter(name); // 0x5F9710
				Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
			}
		}
	}
	if (Image != nullptr) {
		unknown_2A4 = 1; // +0x2A4
		if (End == 0) { // +0x2C0
			End = Image->Frames; // +0x06
			if (Shadow) { // +0x372: half the frames are the shadows
				End = Image->Frames / 2;
			}
		}
		if (LoopEnd == 0) { // +0x2BC
			LoopEnd = End;
		}
		MiddleFrameIndex = Image->Frames / 2; // +0x298
		MiddleFrameWidth = -1;                // +0x29C
		MiddleFrameHeight = -1;               // +0x2A0
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AnimTypeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x4F0930 VectorClass<AnimTypeClass *>::~VectorClass() (deleting)
// gamemd 0x4F0980 DynamicVectorClass<AnimTypeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AnimTypeClass *>::~VectorClass();
// gamemd 0x4EDF80 VectorClass<AnimTypeClass *>::operator==(VectorClass<AnimTypeClass *> const &) const
template bool VectorClass<AnimTypeClass *>::operator==(VectorClass<AnimTypeClass *> const &) const;
// gamemd 0x4EDFC0 VectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *)
template bool VectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *);
// gamemd 0x4EE100 DynamicVectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *)
template bool DynamicVectorClass<AnimTypeClass *>::SetCapacity(int, AnimTypeClass * *);
// gamemd 0x4EE070 VectorClass<AnimTypeClass *>::Clear()
template void VectorClass<AnimTypeClass *>::Clear();
// gamemd 0x4E8EA0 DynamicVectorClass<AnimTypeClass *>::Clear()
template void DynamicVectorClass<AnimTypeClass *>::Clear();
// gamemd 0x4EE0A0 VectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const
template int VectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const;
// gamemd 0x4EE1B0 DynamicVectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const
template int DynamicVectorClass<AnimTypeClass *>::FindItemIndex(AnimTypeClass * const &) const;
// gamemd 0x4EE0E0 VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const
// gamemd 0x4E8ED0 VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimTypeClass *>::GetItemIndex(AnimTypeClass * const *) const;
// gamemd 0x4E8EF0 VectorClass<AnimTypeClass *>::GetItem(int) const
template AnimTypeClass * VectorClass<AnimTypeClass *>::GetItem(int) const;

// The vector functions the executable holds for AnimTypeClass const *: each is
// a template body of runtime/vectorclass.h again (tools/vectors.py compared
// its normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x525010 VectorClass<AnimTypeClass const *>::~VectorClass() (deleting)
// gamemd 0x5252B0 DynamicVectorClass<AnimTypeClass const *>::~DynamicVectorClass() (deleting)
// gamemd 0x524FC0 TypeList<AnimTypeClass const *>::~TypeList() (deleting)
template VectorClass<AnimTypeClass const *>::~VectorClass();
// gamemd 0x5250D0 VectorClass<AnimTypeClass const *>::operator==(VectorClass<AnimTypeClass const *> const &) const
template bool VectorClass<AnimTypeClass const *>::operator==(VectorClass<AnimTypeClass const *> const &) const;
// gamemd 0x525110 VectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *)
template bool VectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *);
// gamemd 0x525300 DynamicVectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *)
template bool DynamicVectorClass<AnimTypeClass const *>::SetCapacity(int, AnimTypeClass const * *);
// gamemd 0x524ED0 DynamicVectorClass<AnimTypeClass const *>::Clear()
template void DynamicVectorClass<AnimTypeClass const *>::Clear();
// gamemd 0x5251F0 VectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const
template int VectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const;
// gamemd 0x525400 DynamicVectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const
template int DynamicVectorClass<AnimTypeClass const *>::FindItemIndex(AnimTypeClass const * const &) const;
// gamemd 0x525230 VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const
// gamemd 0x524F00 VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AnimTypeClass const *>::GetItemIndex(AnimTypeClass const * const *) const;
// gamemd 0x524FB0 VectorClass<AnimTypeClass const *>::GetItem(int) const
template AnimTypeClass const * VectorClass<AnimTypeClass const *>::GetItem(int) const;

// The members outside the vtable the executable holds for AnimTypeClass
// const * (the rules' and the types' animation lists): each normalized
// pseudocode equals the reference instantiation's named in its line (by
// hand, wave 13b; 0x525680 orders the failed-allocation stores
// differently from 0x42FCB0, with the same result).
// gamemd 0x525680 VectorClass<AnimTypeClass const *>::VectorClass(int, AnimTypeClass const * *) (as 0x42FCB0)
template VectorClass<AnimTypeClass const *>::VectorClass(int, AnimTypeClass const * *);
// gamemd 0x525060 VectorClass<AnimTypeClass const *>::operator=(VectorClass<AnimTypeClass const *> const &) (as 0x478720)
template VectorClass<AnimTypeClass const *> & VectorClass<AnimTypeClass const *>::operator=(VectorClass<AnimTypeClass const *> const &);
// gamemd 0x525250 DynamicVectorClass<AnimTypeClass const *>::DynamicVectorClass(int, AnimTypeClass const * *) (as 0x477DB0)
template DynamicVectorClass<AnimTypeClass const *>::DynamicVectorClass(int, AnimTypeClass const * *);
// gamemd 0x5255F0 TypeList<AnimTypeClass const *>::TypeList(TypeList<AnimTypeClass const *> const &) (as 0x4779E0)
template DynamicVectorClass<AnimTypeClass const *>::DynamicVectorClass(DynamicVectorClass<AnimTypeClass const *> const &);
// gamemd 0x5253B0 DynamicVectorClass<AnimTypeClass const *>::AddItem(AnimTypeClass const * const &) (as 0x477EC0)
template bool DynamicVectorClass<AnimTypeClass const *>::AddItem(AnimTypeClass const * const &);
template DynamicVectorClass<AnimTypeClass const *> & DynamicVectorClass<AnimTypeClass const *>::operator=(DynamicVectorClass<AnimTypeClass const *> const &);

#include "runtime/crc.h"

// gamemd 0x428C10 AnimTypeClass::PointerExpired(AbstractClass *, bool)
void AnimTypeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (Next == object) { // +0x2C8
		Next = nullptr;
	}
}

// gamemd 0x4289D0 AnimTypeClass::ComputeCRC(CRCEngine &) const
void AnimTypeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractTypeClass::ComputeCRC(crc); // 0x410BE0
	crc(static_cast<int>(Layer)); // +0x364
	crc(Normalized);              // +0x362
	crc(Flat);                    // +0x369
	crc(Translucent);             // +0x36A
	crc(Scorch);                  // +0x36B
	crc(Flamer);                  // +0x36C
	crc(Crater);                  // +0x36D
	crc(Sticky);                  // +0x36F
	crc(PingPong);                // +0x370
	crc(Reverse);                 // +0x371
	crc(Shadow);                  // +0x372
	crc(MiddleFrameIndex);        // +0x298
	crc(Damage);                  // +0x2A8
	crc(TiberiumChainReaction);   // +0x357
	crc(Rate);                    // +0x2B0
	crc(Start);                   // +0x2B4
	crc(LoopStart);               // +0x2B8
	crc(LoopEnd);                 // +0x2BC
	crc(End);                     // +0x2C0
	crc(Report);                  // +0x2F8
	crc(StopSound);               // +0x2FC
	crc(NumParticles);            // +0x2D0
	crc(DetailLevel);             // +0x2D4
	crc(TranslucencyDetailLevel); // +0x2D8
	crc(RandomLoopDelayMin);      // +0x2DC
	crc(RandomLoopDelayMax);      // +0x2E0
	crc(Translucency);            // +0x2EC
	crc(Tiled);                   // +0x35B
}

#include "game/globals.h"
#include "platform/com.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

namespace {

// _makepath(name, null, null, ID, theater's extension) (0x7C9FF0): the
// ID, a dot and the extension of `theater` (0x7E1BC6 + theater * 0x70).
// The original indexes the table with any value, reading foreign bytes
// as the extension outside the six theaters; the ID alone is the name
// here then.
void TheaterImageName(char * name, char const * id, int theater)
{
	if (theater >= 0 && theater < 6) {
		MakeImageName(name, id, ::Theater::Array[theater].Extension);
	} else {
		std::strcpy(name, id);
	}
}

} // namespace

// gamemd 0x427A80 AnimTypeClass::LoadTheaterSpecificArt(TheaterType)
void AnimTypeClass::LoadTheaterSpecificArt(int theater)
{
	if (!Unsorted::ArmageddonMode && theater == ::Theater::LastTheater) { // 0xA8ED6B; 0x822CF8
		return;
	}
	if (Theater && !DemandLoad) { // +0x22C, +0x35E
		if (Image != nullptr && ImageAllocated) { // +0xA4, +0xA8
			::operator delete(Image); // 0x7C8B3D
			ImageAllocated = false;
		}
		Image = nullptr;
		char name[0x200];
		TheaterImageName(name, ID, theater); // +0x24
		Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true)); // 0x5B40B0
		return;
	}
	if (NewTheater) { // +0x237
		Load2DArt(theater); // slot 40
	}
}

// gamemd 0x428800 AnimTypeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AnimTypeClass::Load(IStream * stream)
{
	long const result = ObjectTypeClass::Load(stream); // 0x5F9720
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor in place (0x5F7320; then the four vtable
	// words, which the object has): the UI name is resolved again from
	// its label, the rest it resets is already reset.
	ObjectTypeClass::ConstructNoInit();
	LoadVoxel();        // 0x5F8110
	LoadTheaterImage(); // 0x5F9070
	SwizzleManagerClass & swizzle = SwizzleManagerClass::Instance; // 0xB0C110; 0x6CF240
	swizzle.Swizzle(reinterpret_cast<void **>(&Next));              // +0x2C8
	swizzle.Swizzle(reinterpret_cast<void **>(&ExpireAnim));        // +0x304
	swizzle.Swizzle(reinterpret_cast<void **>(&TrailerAnim));       // +0x308
	swizzle.Swizzle(reinterpret_cast<void **>(&BounceAnim));        // +0x300
	swizzle.Swizzle(reinterpret_cast<void **>(&Spawns));            // +0x2F0
	swizzle.Swizzle(reinterpret_cast<void **>(&Warhead));           // +0x330
	swizzle.Swizzle(reinterpret_cast<void **>(&TiberiumSpawnType)); // +0x338
	if (!DemandLoad) { // +0x35E
		int const theater = ScenarioClass::Instance->Theater; // 0xA8B230, +0x1258
		if (Theater) { // +0x22C
			char name[0x200];
			TheaterImageName(name, ID, theater);
			Image = static_cast<SHPStruct *>(MixFileClass::Retrieve(name, true));
			return 0;
		}
		if (NewTheater) { // +0x237
			Load2DArt(theater); // slot 40
		}
	}
	return 0;
}

namespace {

void PutDouble(unsigned char * image, int offset, double value)
{
	std::memcpy(image + offset, &value, sizeof value);
}

double GetDouble(unsigned char const * image, int offset)
{
	double value;
	std::memcpy(&value, image + offset, sizeof value);
	return value;
}

} // namespace

void AnimTypeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectTypeClass::Pack_Image(image);
	int const words[] = {ArrayIndex, MiddleFrameIndex, MiddleFrameWidth, MiddleFrameHeight}; // +0x294 ..
	for (int i = 0; i < 4; ++i) {
		Put32(image, 0x294 + 4 * i, static_cast<unsigned>(words[i]));
	}
	image[0x2A4] = unknown_2A4;
	PutDouble(image, 0x2A8, Damage);
	int const frames[] = {Rate, Start, LoopStart, LoopEnd, End, LoopCount}; // +0x2B0 ..
	for (int i = 0; i < 6; ++i) {
		Put32(image, 0x2B0 + 4 * i, static_cast<unsigned>(frames[i]));
	}
	Put32(image, 0x2C8, IdOf(Next));
	int const more[] = {SpawnsParticle, NumParticles, DetailLevel, TranslucencyDetailLevel, RandomLoopDelayMin,
		RandomLoopDelayMax, RandomRateMin, RandomRateMax, Translucency}; // +0x2CC ..
	for (int i = 0; i < 9; ++i) {
		Put32(image, 0x2CC + 4 * i, static_cast<unsigned>(more[i]));
	}
	Put32(image, 0x2F0, IdOf(Spawns));
	Put32(image, 0x2F4, static_cast<unsigned>(SpawnCount));
	Put32(image, 0x2F8, static_cast<unsigned>(Report));
	Put32(image, 0x2FC, static_cast<unsigned>(StopSound));
	Put32(image, 0x300, IdOf(BounceAnim));
	Put32(image, 0x304, IdOf(ExpireAnim));
	Put32(image, 0x308, IdOf(TrailerAnim));
	Put32(image, 0x30C, static_cast<unsigned>(TrailerSeperation));
	PutDouble(image, 0x310, Elasticity);
	PutDouble(image, 0x318, MinZVel);
	PutDouble(image, 0x320, unknown_double_320);
	PutDouble(image, 0x328, MaxXYVel);
	Put32(image, 0x330, IdOf(Warhead));
	Put32(image, 0x334, static_cast<unsigned>(DamageRadius));
	Put32(image, 0x338, IdOf(TiberiumSpawnType));
	int const tail[] = {TiberiumSpreadRadius, YSortAdjust, YDrawOffset, ZAdjust, MakeInfantry, RunningFrames}; // +0x33C ..
	for (int i = 0; i < 6; ++i) {
		Put32(image, 0x33C + 4 * i, static_cast<unsigned>(tail[i]));
	}
	bool const flags[] = {IsFlamingGuy, IsVeins, IsMeteor, TiberiumChainReaction, IsTiberium, HideIfNoOre, Bouncer,
		Tiled, ShouldUseCellDrawer, UseNormalLight, DemandLoad, FreeLoad, IsAnimatedTiberium, AltPalette,
		Normalized}; // +0x354 .. +0x362
	for (int i = 0; i < 15; ++i) {
		image[0x354 + i] = flags[i] ? 1 : 0;
	}
	Put32(image, 0x364, static_cast<unsigned>(Layer));
	bool const drawing[] = {DoubleThick, Flat, Translucent, Scorch, Flamer, Crater, ForceBigCraters, Sticky, PingPong,
		Reverse, Shadow, PsiWarning, ShouldFogRemove}; // +0x368 .. +0x374
	for (int i = 0; i < 13; ++i) {
		image[0x368 + i] = drawing[i] ? 1 : 0;
	}
}

void AnimTypeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectTypeClass::Unpack_Image(image);
	int * const words[] = {&ArrayIndex, &MiddleFrameIndex, &MiddleFrameWidth, &MiddleFrameHeight};
	for (int i = 0; i < 4; ++i) {
		*words[i] = static_cast<int>(Get32(image, 0x294 + 4 * i));
	}
	unknown_2A4 = image[0x2A4];
	Damage = GetDouble(image, 0x2A8);
	int * const frames[] = {&Rate, &Start, &LoopStart, &LoopEnd, &End, &LoopCount};
	for (int i = 0; i < 6; ++i) {
		*frames[i] = static_cast<int>(Get32(image, 0x2B0 + 4 * i));
	}
	Next = FromId<AnimTypeClass>(Get32(image, 0x2C8));
	int * const more[] = {&SpawnsParticle, &NumParticles, &DetailLevel, &TranslucencyDetailLevel, &RandomLoopDelayMin,
		&RandomLoopDelayMax, &RandomRateMin, &RandomRateMax, &Translucency};
	for (int i = 0; i < 9; ++i) {
		*more[i] = static_cast<int>(Get32(image, 0x2CC + 4 * i));
	}
	Spawns = FromId<AnimTypeClass>(Get32(image, 0x2F0));
	SpawnCount = static_cast<int>(Get32(image, 0x2F4));
	Report = static_cast<int>(Get32(image, 0x2F8));
	StopSound = static_cast<int>(Get32(image, 0x2FC));
	BounceAnim = FromId<AnimTypeClass>(Get32(image, 0x300));
	ExpireAnim = FromId<AnimTypeClass>(Get32(image, 0x304));
	TrailerAnim = FromId<AnimTypeClass>(Get32(image, 0x308));
	TrailerSeperation = static_cast<int>(Get32(image, 0x30C));
	Elasticity = GetDouble(image, 0x310);
	MinZVel = GetDouble(image, 0x318);
	unknown_double_320 = GetDouble(image, 0x320);
	MaxXYVel = GetDouble(image, 0x328);
	Warhead = FromId<WarheadTypeClass>(Get32(image, 0x330));
	DamageRadius = static_cast<int>(Get32(image, 0x334));
	TiberiumSpawnType = FromId<OverlayTypeClass>(Get32(image, 0x338));
	int * const tail[] = {&TiberiumSpreadRadius, &YSortAdjust, &YDrawOffset, &ZAdjust, &MakeInfantry, &RunningFrames};
	for (int i = 0; i < 6; ++i) {
		*tail[i] = static_cast<int>(Get32(image, 0x33C + 4 * i));
	}
	bool * const flags[] = {&IsFlamingGuy, &IsVeins, &IsMeteor, &TiberiumChainReaction, &IsTiberium, &HideIfNoOre,
		&Bouncer, &Tiled, &ShouldUseCellDrawer, &UseNormalLight, &DemandLoad, &FreeLoad, &IsAnimatedTiberium,
		&AltPalette, &Normalized};
	for (int i = 0; i < 15; ++i) {
		*flags[i] = image[0x354 + i] != 0;
	}
	Layer = static_cast<enum Layer>(Get32(image, 0x364));
	bool * const drawing[] = {&DoubleThick, &Flat, &Translucent, &Scorch, &Flamer, &Crater, &ForceBigCraters, &Sticky,
		&PingPong, &Reverse, &Shadow, &PsiWarning, &ShouldFogRemove};
	for (int i = 0; i < 13; ++i) {
		*drawing[i] = image[0x368 + i] != 0;
	}
}
