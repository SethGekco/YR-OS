#include "radar/radareventclass.h"

#include "game/globals.h"
#include "platform/com.h"
#include "radar/radarclass.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "trigger/triggerimage.h"

#include <cstring>
#include <new>

// The executable's data at 0x7F0998.
RadarEventClass::KindData const RadarEventClass::Kinds[16] = {
	{8, 200, 400, true},
	{8, 200, 400, false},
	{8, 200, 400, false},
	{8, 200, 600, true},
	{8, 200, 400, true},
	{6, 200, 400, true},
	{2, 0, 200, true},
	{8, 0, 200, true},
	{2, 0, 400, true},
	{5, 0, 400, false},
	{8, 0, 100, false},
	{8, 200, 200, true},
	{8, 200, 400, false},
	{8, 0, 5, false},
	{8, 0, 200, true},
	{8, 0, 400, true},
};

DynamicVectorClass<RadarEventClass *> RadarEventClass::Array; // 0xB04DA8
CellStruct RadarEventClass::LastEventCells[8] = {};            // 0xB04D48
int RadarEventClass::LastEventIndex = 0;                       // 0xB04D88
int RadarEventClass::LastEventCursor = 0;                      // 0xB04DD8
CellStruct RadarEventClass::SavedCell = {};                    // 0xB04D78

// gamemd 0x6607D0 RadarEventClass::SaveVector(IStream *) (?)
bool RadarEventClass::SaveVector(IStream * stream)
{
	int const count = Array.Count; // 0xB04DB8
	if (static_cast<int>(stream->Write(&count, 4, nullptr)) < 0) {
		return false;
	}
	for (int i = 0; i < count; ++i) {
		unsigned char image[ImageSize];
		Array.Items[i]->Pack_Image(image); // 0xB04DAC
		if (static_cast<int>(stream->Write(image, ImageSize, nullptr)) < 0) {
			return false;
		}
	}
	unsigned char cell[4];
	TriggerImage::Put16(cell, 0, static_cast<unsigned short>(SavedCell.X));
	TriggerImage::Put16(cell, 2, static_cast<unsigned short>(SavedCell.Y));
	return static_cast<int>(stream->Write(cell, 4, nullptr)) >= 0;
}

void RadarEventClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	std::memset(image, 0, ImageSize);
	Put32(image, 0x00, static_cast<unsigned>(Type));
	Put32(image, 0x04, static_cast<unsigned>(RadarX));
	Put32(image, 0x08, static_cast<unsigned>(RadarY));
	std::memcpy(image + 0x0C, &Speed, 4);
	std::memcpy(image + 0x10, &RotationValue, 4);
	std::memcpy(image + 0x14, &RotationSpeed, 4);
	std::memcpy(image + 0x18, &ColorValue, 4);
	std::memcpy(image + 0x1C, &ColorSpeed, 4);
	Put16(image, 0x20, static_cast<unsigned short>(MapCoords.X));
	Put16(image, 0x22, static_cast<unsigned short>(MapCoords.Y));
	CDTimerClass const * const timers[2] = {&DurationTimer, &VisibilityTimer};
	int at = 0x24;
	for (CDTimerClass const * timer : timers) {
		Put32(image, at, static_cast<unsigned>(timer->StartTime));
		Put32(image, at + 4, static_cast<unsigned>(timer->Clock));
		Put32(image, at + 8, static_cast<unsigned>(timer->TimeLeft));
		at += 0x0C;
	}
	image[0x3C] = Rotating ? 1 : 0;
	image[0x3D] = Visible ? 1 : 0;
}

// gamemd 0x660B80 RadarEventClass::NoteLastEventCell(CellStruct const &) (?)
void RadarEventClass::NoteLastEventCell(CellStruct const & cell)
{
	// (index + 1) & 0x80000007 with the sign fixed up: the remainder of
	// a signed division by 8.
	int const slot = (LastEventIndex + 1) % 8; // 0xB04D88
	LastEventIndex = slot;
	LastEventCells[slot] = cell;               // 0xB04D48
	LastEventCursor = slot;                    // 0xB04DD8
}

// gamemd 0x65FA70 RadarEventClass::Create(RadarEventType, CellStruct)
bool RadarEventClass::Create(int type, CellStruct cell)
{
	if (Kinds[type].SuppressNear) { // 0x7F09A4 + type * 0x10
		// The count is read again on every pass.
		for (int i = 0; i < Array.Count; ++i) {
			RadarEventClass const * const event = Array.Items[i];
			if (event->Type != type) {
				continue;
			}
			// 16-bit differences, sign-extended; dx * dx + dy * dy on the
			// x87, the game's square root, _ftol, kept as a word.
			double const dy = static_cast<short>(cell.Y - event->MapCoords.Y);
			double const dx = static_cast<short>(cell.X - event->MapCoords.X);
			double const sum = FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy));
			int const distance = static_cast<short>(FPU::Ftol(Math::sqrt(sum)));
			// The event's own kind is looked up again for the distance.
			if (distance < Kinds[Array.Items[i]->Type].MinDistance) {
				return false;
			}
		}
	}
	new (std::nothrow) RadarEventClass(type, cell); // 0x40 bytes; the event lists itself
	return true;
}

// gamemd 0x65FB80 RadarEventClass::RadarEventClass(int, CellStruct)
RadarEventClass::RadarEventClass(int type, CellStruct cell)
{
	Type = type;
	RotationValue = 0x1.921fb6p-1f; // 0x3F490FDB: pi / 4
	RotationSpeed = RulesClass::Instance->RadarEventRotationSpeed; // rules +0x84
	ColorValue = 0.0f;
	ColorSpeed = RulesClass::Instance->RadarEventColorSpeed; // rules +0x78
	MapCoords = cell;
	DurationTimer.StartTime = Unsorted::CurrentFrame; // +0x24
	DurationTimer.TimeLeft = 0;                       // +0x2C
	VisibilityTimer.StartTime = Unsorted::CurrentFrame; // +0x30
	VisibilityTimer.TimeLeft = 0;                       // +0x38
	Rotating = true;
	Visible = true;
	// The picture's corner (0x880C84, 0x880C88) is read before the cell
	// is looked up.
	RadarClass const & radar = RadarClass::Instance;
	int const left = radar.unknown_rect_149C.X;
	int const top = radar.unknown_rect_149C.Y;
	RectangleStruct rect;
	radar.GetCellRect(&rect, &cell);
	RadarX = rect.X - left;
	RadarY = rect.Y - top;
	// The largest of the four distances to the picture's edges.
	int const right = radar.unknown_rect_149C.Width - RadarX;   // 0x880C8C
	int const bottom = radar.unknown_rect_149C.Height - RadarY; // 0x880C90
	int largest = right <= bottom ? bottom : right;
	if (RadarY > largest) {
		largest = RadarY;
	}
	if (RadarX > largest) {
		largest = RadarX;
	}
	Speed = static_cast<float>(largest);
	// The ring of last events: the next of eight slots (the signed
	// remainder by 8).
	int const slot = (LastEventIndex + 1) % 8;
	LastEventCursor = slot;
	LastEventIndex = slot;
	LastEventCells[slot] = cell;
	Array.AddItem(this);
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for RadarEventClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x660F80 VectorClass<RadarEventClass *>::~VectorClass() (deleting)
// gamemd 0x660FD0 DynamicVectorClass<RadarEventClass *>::~DynamicVectorClass() (deleting)
template VectorClass<RadarEventClass *>::~VectorClass();
// gamemd 0x660CE0 VectorClass<RadarEventClass *>::operator==(VectorClass<RadarEventClass *> const &) const
template bool VectorClass<RadarEventClass *>::operator==(VectorClass<RadarEventClass *> const &) const;
// gamemd 0x660D20 VectorClass<RadarEventClass *>::SetCapacity(int, RadarEventClass * *)
template bool VectorClass<RadarEventClass *>::SetCapacity(int, RadarEventClass * *);
// gamemd 0x660E60 DynamicVectorClass<RadarEventClass *>::SetCapacity(int, RadarEventClass * *)
template bool DynamicVectorClass<RadarEventClass *>::SetCapacity(int, RadarEventClass * *);
// gamemd 0x660DD0 VectorClass<RadarEventClass *>::Clear()
template void VectorClass<RadarEventClass *>::Clear();
// gamemd 0x660C80 DynamicVectorClass<RadarEventClass *>::Clear()
template void DynamicVectorClass<RadarEventClass *>::Clear();
// gamemd 0x660E00 VectorClass<RadarEventClass *>::FindItemIndex(RadarEventClass * const &) const
template int VectorClass<RadarEventClass *>::FindItemIndex(RadarEventClass * const &) const;
// gamemd 0x660F50 DynamicVectorClass<RadarEventClass *>::FindItemIndex(RadarEventClass * const &) const
template int DynamicVectorClass<RadarEventClass *>::FindItemIndex(RadarEventClass * const &) const;
// gamemd 0x660E40 VectorClass<RadarEventClass *>::GetItemIndex(RadarEventClass * const *) const
// gamemd 0x660CB0 VectorClass<RadarEventClass *>::GetItemIndex(RadarEventClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RadarEventClass *>::GetItemIndex(RadarEventClass * const *) const;
// gamemd 0x660CD0 VectorClass<RadarEventClass *>::GetItem(int) const
template RadarEventClass * VectorClass<RadarEventClass *>::GetItem(int) const;
