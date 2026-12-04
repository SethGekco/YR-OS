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

// The executable's data at 0x7F0998 (seventeen kinds: kind 16, which
// HouseClass::BuildingUnderAttack makes for an ally, has its row too).
RadarEventClass::KindData const RadarEventClass::Kinds[17] = {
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
	{8, 200, 600, true},
};

// gamemd 0x65F9B0 RadarEventClass::Array initializer (?)
// gamemd 0x65F9F0 RadarEventClass::Array exit routine (?)
DynamicVectorClass<RadarEventClass *> RadarEventClass::Array; // 0xB04DA8
CellStruct RadarEventClass::LastEventCells[8] = {};            // 0xB04D48
int RadarEventClass::LastEventIndex = 0;                       // 0xB04D88
int RadarEventClass::LastEventCursor = 0;                      // 0xB04DD8
CellStruct RadarEventClass::SavedCell = {};                    // 0xB04D78
CellStruct RadarEventClass::NoEventCell = {};                  // 0xB04D68

// gamemd 0x660BB0 RadarEventClass::NewestEventCell(CellStruct *) (?)
CellStruct * RadarEventClass::NewestEventCell(CellStruct * result)
{
	if (LastEventIndex == -1) { // 0xB04D88
		*result = NoEventCell;  // 0xB04D68
		return result;
	}
	LastEventCursor = LastEventIndex;          // 0xB04DD8
	*result = LastEventCells[LastEventIndex]; // 0xB04D48
	return result;
}

// gamemd 0x660BE0 RadarEventClass::PreviousEventCell(CellStruct *) (?)
CellStruct * RadarEventClass::PreviousEventCell(CellStruct * result)
{
	if (LastEventIndex == -1) {
		*result = NoEventCell;
		return result;
	}
	int previous = LastEventCursor - 1;
	if (previous < 0) {
		previous += 8;
	}
	// The two halves compared as 16-bit numbers.
	if (LastEventCells[previous].X == NoEventCell.X && LastEventCells[previous].Y == NoEventCell.Y) {
		LastEventCursor = LastEventIndex;
		*result = LastEventCells[LastEventIndex];
		return result;
	}
	LastEventCursor = previous;
	*result = LastEventCells[previous];
	return result;
}

// gamemd 0x660C50 RadarEventClass::ClearLastEvents() (?)
void RadarEventClass::ClearLastEvents()
{
	LastEventIndex = -1;  // 0xB04D88
	LastEventCursor = -1; // 0xB04DD8
	for (CellStruct & cell : LastEventCells) { // 0xB04D48, rep stosd of the word at 0xB04D68
		cell = NoEventCell;
	}
}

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

// gamemd 0x660840 RadarEventClass::LoadVector(IStream *) (?)
bool RadarEventClass::LoadVector(IStream * stream)
{
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xB04DB8
		RadarEventClass * const event = Array.Items[i];
		if (event != nullptr) {
			int const index = Array.FindItemIndex(event); // slot +0x10
			if (index != -1) {
				Array.RemoveItem(index); // 0x660F10
			}
			// operator delete (0x7C8B3D): the memory only, no destructor
			// (the class has none of its own).
			::operator delete(event);
		}
		// Removed here when it was not found (or was null): only while
		// the index is still inside the list.
		if (i < Array.Count) {
			Array.RemoveItem(i);
		}
	}
	unsigned char count[4] = {};
	if (static_cast<int>(stream->Read(count, 4, nullptr)) < 0) { // slot +0x0C
		return false;
	}
	int const total = static_cast<int>(TriggerImage::Get32(count, 0));
	for (int i = 0; i < total; ++i) {
		// No memory would have the bytes read to address 0; here operator
		// new does not answer null.
		RadarEventClass * const event = new RadarEventClass(-1, CellStruct{0, 0}); // 0x65FB80
		// The bytes are read over the event itself, so a short or failed
		// read leaves what the constructor set in the rest.
		unsigned char image[ImageSize];
		event->Pack_Image(image);
		long const result = stream->Read(image, ImageSize, nullptr);
		event->Unpack_Image(image);
		if (static_cast<int>(result) < 0) {
			return false;
		}
	}
	unsigned char cell[4];
	TriggerImage::Put16(cell, 0, static_cast<unsigned short>(SavedCell.X));
	TriggerImage::Put16(cell, 2, static_cast<unsigned short>(SavedCell.Y));
	long const result = stream->Read(cell, 4, nullptr); // into 0xB04D78
	SavedCell.X = static_cast<short>(TriggerImage::Get16(cell, 0));
	SavedCell.Y = static_cast<short>(TriggerImage::Get16(cell, 2));
	return static_cast<int>(result) >= 0;
}

// gamemd 0x660F10 DynamicVectorClass<RadarEventClass *>::RemoveItem(int) (as 0x45ADD0)
template bool DynamicVectorClass<RadarEventClass *>::RemoveItem(int);

void RadarEventClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	Type = static_cast<int>(Get32(image, 0x00));
	RadarX = static_cast<int>(Get32(image, 0x04));
	RadarY = static_cast<int>(Get32(image, 0x08));
	std::memcpy(&Speed, image + 0x0C, 4);
	std::memcpy(&RotationValue, image + 0x10, 4);
	std::memcpy(&RotationSpeed, image + 0x14, 4);
	std::memcpy(&ColorValue, image + 0x18, 4);
	std::memcpy(&ColorSpeed, image + 0x1C, 4);
	MapCoords.X = static_cast<short>(Get16(image, 0x20));
	MapCoords.Y = static_cast<short>(Get16(image, 0x22));
	CDTimerClass * const timers[2] = {&DurationTimer, &VisibilityTimer};
	int at = 0x24;
	for (CDTimerClass * timer : timers) {
		timer->StartTime = static_cast<int>(Get32(image, at));
		timer->Clock = static_cast<decltype(timer->Clock)>(Get32(image, at + 4));
		timer->TimeLeft = static_cast<int>(Get32(image, at + 8));
		at += 0x0C;
	}
	Rotating = image[0x3C] != 0;
	Visible = image[0x3D] != 0;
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

namespace {

// The colour switches of 0x660950 and 0x660A10: a byte table (0x6609FC,
// 0x660ABC) takes kinds 0 to 12 to four cases; a kind above 12 (unsigned)
// is the last. The channels are written as a word (R, G) and a byte (B).
ColorStruct * KindColor(int type, ColorStruct * color, unsigned char full)
{
	static unsigned char const Case[13] = {0, 1, 1, 0, 0, 2, 3, 3, 3, 3, 3, 1, 1};
	unsigned const kind = static_cast<unsigned>(type);
	switch (kind > 12 ? 3 : Case[kind]) {
	case 0:
		*color = ColorStruct{full, 0, full};
		break;
	case 1:
		*color = ColorStruct{full, full, 0};
		break;
	case 2:
		*color = ColorStruct{0, full, full};
		break;
	default:
		*color = ColorStruct{0, 0, 0};
		break;
	}
	return color;
}

} // namespace

// gamemd 0x65FB70 RadarEventClass::SuppressesNear(int) (?)
bool RadarEventClass::SuppressesNear(int type)
{
	return Kinds[type].SuppressNear; // 0x7F09A4 + type * 0x10
}

// gamemd 0x65FD00 RadarEventClass::Remove(RadarEventClass *) (?)
void RadarEventClass::Remove(RadarEventClass * event)
{
	int const index = Array.FindItemIndex(event); // 0xB04DA8, slot 4
	if (index == -1 || index >= Array.Count) {     // 0xB04DB8
		return;
	}
	--Array.Count;
	for (int i = index; i < Array.Count; ++i) { // the count read each round
		Array.Items[i] = Array.Items[i + 1];      // 0xB04DAC
	}
}

// gamemd 0x660950 RadarEventClass::GetBrightColor(ColorStruct *) const (?)
ColorStruct * RadarEventClass::GetBrightColor(ColorStruct * color) const
{
	return KindColor(Type, color, 0xFF); // +0x00
}

// gamemd 0x660A10 RadarEventClass::GetDimColor(ColorStruct *) const (?)
ColorStruct * RadarEventClass::GetDimColor(ColorStruct * color) const
{
	return KindColor(Type, color, 0x80); // +0x00
}

// gamemd 0x660AD0 RadarEventClass::GetVisibilityDuration() const (?)
int RadarEventClass::GetVisibilityDuration() const
{
	return Kinds[Type].VisibilityDuration; // 0x7F099C + Type * 0x10
}

// gamemd 0x660AE0 RadarEventClass::GetDuration() const (?)
int RadarEventClass::GetDuration() const
{
	return Kinds[Type].Duration; // 0x7F09A0 + Type * 0x10
}

// gamemd 0x660AF0 RadarEventClass::GetMinDistance() const (?)
int RadarEventClass::GetMinDistance() const
{
	return Kinds[Type].MinDistance; // 0x7F0998 + Type * 0x10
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
