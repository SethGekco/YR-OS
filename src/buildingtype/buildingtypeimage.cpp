#include "buildingtype/buildingtypeclass.h"

#include "drawing/drawing.h"
#include "graphics/shpstruct.h"

// gamemd 0x465570 BuildingTypeClass::GetImageBounds(RectangleStruct *) (?)
// (Ghidra's FUN_00465570. Named by behavior.)
RectangleStruct * BuildingTypeClass::GetImageBounds(RectangleStruct * result)
{
	// "Not worked out yet" is the RectangleStruct at 0x89C8A0, storage
	// nothing writes: all zero.
	RectangleStruct const none{0, 0, 0, 0};
	if (ImageBounds.X != none.X || ImageBounds.Y != none.Y || ImageBounds.Width != none.Width
		|| ImageBounds.Height != none.Height) { // +0x1538
		*result = ImageBounds;
		return result;
	}
	SHPStruct * const image = GetImage(); // slot 39
	if (image == nullptr) {
		*result = none;
		return result;
	}
	// Drawing::Union inlined for every rectangle, with its extra pixel
	// when the added rectangle reaches further right or down.
	RectangleStruct all = none;
	RectangleStruct frame;
	RectangleStruct joined;
	int const frames = image->Frames; // +0x06
	for (int i = 0; i < frames; ++i) {
		image->GetFrameBounds(&frame, i);
		Drawing::Union(&joined, all, frame);
		all = joined;
	}
	// The build-up shape, read from its file for the occasion when the
	// type had none in memory, and then freed again (FreeBuildup).
	bool const hadNone = Buildup == nullptr; // +0xE00
	SHPStruct * const buildup = LoadBuildup(); // slot 48
	if (buildup != nullptr) {
		int const buildupFrames = buildup->Frames;
		for (int i = 0; i < buildupFrames; ++i) {
			buildup->GetFrameBounds(&frame, i);
			Drawing::Union(&joined, all, frame);
			all = joined;
		}
		if (hadNone && FreeBuildup && Buildup != nullptr) { // +0x1762
			::operator delete(static_cast<void *>(Buildup));
			Buildup = nullptr;
			BuildupLoaded = false; // +0xE04
		}
	}
	if (BibShape != nullptr) { // +0x1518
		BibShape->GetFrameBounds(&frame, 0);
		Drawing::Union(&joined, all, frame);
		all = joined;
	}
	// Relative to the middle of the frame area (the image's Width and
	// Height halved toward zero).
	all.X -= image->Width / 2;  // +0x02
	all.Y -= image->Height / 2; // +0x04
	ImageBounds = all;
	*result = all;
	return result;
}

#include "map/mapclass.h"

// gamemd 0x464A70 BuildingTypeClass::vt_entry_6C(CoordStruct *, CoordStruct *) const
// (Ghidra's FUN_00464A70; slot 27 of BuildingTypeClass's vtable.)
CoordStruct * BuildingTypeClass::vt_entry_6C(CoordStruct * dest, CoordStruct * source) const
{
	CoordStruct where = *source;
	int const height = MapClass::Instance.GetZPos(where); // 0x578080
	dest->X = where.X;
	dest->Y = where.Y;
	dest->Z = height;
	return dest;
}
