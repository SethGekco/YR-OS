#include "animtype/animtypeclass.h"

#include "file/ccfileclass.h"
#include "graphics/shpstruct.h"
#include "mix/mixfileclass.h"
#include "object/imagename.h"
#include "platform/stricmp.h"
#include "scenario/scenarioclass.h"
#include "theater/theater.h"
#include "types/technotypeclass.h"  // ClassID

#include <cstring>
#include <new>

AnimTypeClass ** AnimTypeClass::ArrayItems = nullptr;
int AnimTypeClass::ArrayCount = 0;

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
long AnimTypeClass::GetClassID(ClassID * id) const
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
// gamemd 0x5255F0 DynamicVectorClass<AnimTypeClass const *>::DynamicVectorClass(DynamicVectorClass<AnimTypeClass const *> const &) (as 0x4779E0)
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
