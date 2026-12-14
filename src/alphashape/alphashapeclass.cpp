#include "alphashape/alphashapeclass.h"

#include "graphics/shpstruct.h"
#include "library/gamma1.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/crc.h"
#include "saveload/classids.h"
#include "types/objecttypeclass.h"
#include "types/technotypeclass.h"  // ClassID

// gamemd 0x4208E0 AlphaShapeClass::Array initializer (?)
// gamemd 0x420920 AlphaShapeClass::Array exit routine (?)
DynamicVectorClass<AlphaShapeClass *> AlphaShapeClass::Array;
unsigned char AlphaShapeClass::BlendTable[0x10000];
bool AlphaShapeClass::BlendTableBuilt = false;

// gamemd 0x420E70 AlphaShapeClass::PointerExpired(AbstractClass *, bool)
void AlphaShapeClass::PointerExpired(AbstractClass * object, bool removed)
{
	(void)removed;
	if (object == AttachedTo) {
		IsObjectGone = true;
	}
}

namespace {

// Not a game function: the blend table's construction, inlined in both
// constructors and in DeleteOrphans. Once (the flag at 0x89A134); the
// building itself is FillBlendTable's (0x4216C0) body.
void BuildBlendTable()
{
	if (AlphaShapeClass::BlendTableBuilt) {
		return;
	}
	AlphaShapeClass::FillBlendTable();
}

} // namespace

// gamemd 0x4216C0 AlphaShapeClass::FillBlendTable() (?)
void AlphaShapeClass::FillBlendTable()
{
	BlendTableBuilt = true; // 0x89A134, set first
	// The high byte times the low byte over 127, clamped. (The original's
	// sign fix-ups never fire for these indices.)
	for (int index = 0; index < 0x10000; ++index) {
		int value = ((index >> 8) * (index & 0xFF)) / 0x7F;
		if (value < 0) {
			value = 0;
		} else if (value > 0xFF) {
			value = 0xFF;
		}
		BlendTable[index] = static_cast<unsigned char>(value); // 0x88A118
	}
}

// gamemd 0x420960 AlphaShapeClass::AlphaShapeClass(ObjectClass*, int, int)
AlphaShapeClass::AlphaShapeClass(ObjectClass * object, int x, int y)
	: AttachedTo(object)
{
	// The type's AlphaImage, read through the object's GetType (slot 34)
	// without a null check on either.
	SHPStruct * const image = object->GetType()->AlphaImage;
	AlphaImage = image;
	Rect.X = x;
	Rect.Y = y;
	Rect.Width = image->Width;
	Rect.Height = image->Height;
	Array.AddItem(this); // both inlined in the original
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this);
	BuildBlendTable();
}

// gamemd 0x420AF0 AlphaShapeClass::AlphaShapeClass()
AlphaShapeClass::AlphaShapeClass()
{
	// AbstractClass's no-ID constructor (0x410170) has run; +0x24 to +0x3C
	// are zero by their initializers. Both appends are AddItem inlined.
	Array.AddItem(this); // 0x88A0F0
	PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); // 0xB0F720
	BuildBlendTable();
}

// gamemd 0x420D40 AlphaShapeClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL AlphaShapeClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x623C7584, 0x11D274E7, 0x6000F5B8, 0xED09C808.
	*id = ClassIds::AlphaShape;
	return 0;
}

// gamemd 0x420DA0 AlphaShapeClass::ComputeCRC(CRCEngine &) const
void AlphaShapeClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
	crc(Rect.X);
	crc(Rect.Y);
	crc(Rect.Width);
	crc(Rect.Height);
}

#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x420C50 AlphaShapeClass::AlphaShapeClass(noinit_t) (?)
void AlphaShapeClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7E32A4 ..): nothing a field holds changes.
}

// gamemd 0x420C80 AlphaShapeClass::~AlphaShapeClass()
// gamemd 0x421730 AlphaShapeClass::~AlphaShapeClass() (deleting)
AlphaShapeClass::~AlphaShapeClass()
{
	// DynamicVectorClass::RemoveItem inlined after each search (slot 4).
	AlphaShapeClass * const self = this;
	int index = Array.FindItemIndex(self); // 0x88A0F0
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidObject.Array; // 0xB0F720
	index = listeners.FindItemIndex(this);
	if (index != -1 && index < listeners.Count) {
		listeners.RemoveItem(index);
	}
	// AbstractClass's destructor body (0x4101F0) follows.
}

// gamemd 0x420DE0 AlphaShapeClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AlphaShapeClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (0x4101C0) sets the vtables only.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AttachedTo)); // 0x6CF240, +0x24
	AlphaImage = nullptr; // +0x38
	return result;
}

// gamemd 0x420E40 AlphaShapeClass::Save(IStream *, int)
long OPENYR_SYSTEM_CALL AlphaShapeClass::Save(IStream * stream, int clearDirty)
{
	long const result = Internal_Save(stream, clearDirty); // 0x410320
	return static_cast<int>(result) < 0 ? result : 0;
}

void AlphaShapeClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(AttachedTo));
	Put32(image, 0x28, static_cast<unsigned>(Rect.X));
	Put32(image, 0x2C, static_cast<unsigned>(Rect.Y));
	Put32(image, 0x30, static_cast<unsigned>(Rect.Width));
	Put32(image, 0x34, static_cast<unsigned>(Rect.Height));
	Put32(image, 0x38, IdOf(AlphaImage));
	image[0x3C] = IsObjectGone ? 1 : 0;
}

void AlphaShapeClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	AttachedTo = FromId<ObjectClass>(Get32(image, 0x24));
	Rect.X = static_cast<int>(Get32(image, 0x28));
	Rect.Y = static_cast<int>(Get32(image, 0x2C));
	Rect.Width = static_cast<int>(Get32(image, 0x30));
	Rect.Height = static_cast<int>(Get32(image, 0x34));
	AlphaImage = FromId<SHPStruct>(Get32(image, 0x38));
	IsObjectGone = image[0x3C] != 0;
}

#include "drawing/drawing.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "tactical/tacticalclass.h"

#include <algorithm>

char const AlphaShapeClass::CellMask[30 * 60 + 1] =
	"                                                            "
	"                            ####                            "
	"                          ########                          "
	"                        ############                        "
	"                      ################                      "
	"                    ####################                    "
	"                  ########################                  "
	"                ############################                "
	"              ################################              "
	"            ####################################            "
	"          ########################################          "
	"        ############################################        "
	"      ################################################      "
	"    ####################################################    "
	"  ########################################################  "
	"############################################################"
	"  ########################################################  "
	"    ####################################################    "
	"      ################################################      "
	"        ############################################        "
	"          ########################################          "
	"            ####################################            "
	"              ################################              "
	"                ############################                "
	"                  ########################                  "
	"                    ####################                    "
	"                      ################                      "
	"                        ############                        "
	"                          ########                          "
	"                            ####                            ";

// gamemd 0x420E90 AlphaShapeClass::DeleteOrphans() (?)
void AlphaShapeClass::DeleteOrphans()
{
	int count = Array.Count; // 0x88A100, read before the table is built
	BuildBlendTable();
	while (--count >= 0) {
		AlphaShapeClass * const shape = Array.Items[count]; // 0x88A0F4
		// The flag is read before the null test, so the test never decides
		// anything.
		if (shape->IsObjectGone) { // +0x3C
			delete shape; // slot 8 (+0x20), the deleting destructor (leaves Array)
		}
	}
}

namespace {

// Not a game function: where a shape's rectangle is on the screen, the
// view's offset (TacticalClass::TacticalPos, 0x887324 +0xB0) taken off and
// the view's corner (DSurface::ViewBounds, 0x886FA0) added, as both
// drawers compute it.
RectangleStruct OnScreen(AlphaShapeClass const & shape)
{
	RectangleStruct screen = shape.Rect; // +0x28
	screen.X = screen.X - TacticalClass::Instance->TacticalPos.X + DSurface::ViewBounds.X;
	screen.Y = screen.Y - TacticalClass::Instance->TacticalPos.Y + DSurface::ViewBounds.Y;
	return screen;
}

// Not a game function: one buffer word blended, the table entry of (image
// byte << 8) + the word, zero-extended back. The index stays inside the
// table's 64K: the buffer is filled with 0x7F and only ever holds blended
// bytes (a word above 0xFF would index past it, as in the executable).
void Blend(unsigned short * word, unsigned char alpha)
{
	unsigned const index = (static_cast<unsigned>(alpha) << 8) + *word;
	*word = AlphaShapeClass::BlendTable[index]; // 0x88A118
}

} // namespace

// The executable has two copies of each drawer's row loop: the one taken
// when the last word the rectangle reaches (plus two) is before BufferTail
// never wraps, the other wraps the pointer back by BufferSize after every
// word and every row. The test only picks the copy whose wraps cannot fire,
// so one loop with the wrap (ABuffer::AdjustPointer) does the same.

// gamemd 0x420F40 AlphaShapeClass::DrawIntoCell(Point2D const &, RectangleStruct const &) (?)
void AlphaShapeClass::DrawIntoCell(Point2D const & where, RectangleStruct const & bounds)
{
	for (int index = 0; index < Array.Count; ++index) { // 0x88A100
		AlphaShapeClass * const shape = Array.Items[index];
		if (shape->IsObjectGone) { // +0x3C
			continue;
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma8 (Ares 0.C): off while the object is cloaked,
			// disguised as terrain or below the ground.
			if (Library::Gamma8::Alpha_Light_Hidden(shape)) {
				continue;
			}
		}
		RectangleStruct const screen = OnScreen(*shape);
		RectangleStruct visible{};
		Drawing::Intersect(&visible, screen, bounds, nullptr, nullptr); // 0x421B60
		RectangleStruct cut{};
		Drawing::Intersect(&cut, visible, RectangleStruct{where.X, where.Y, 60, 30}, nullptr, nullptr);
		if (cut.Width <= 0 || cut.Height <= 0) {
			continue;
		}
		int maskAt = (cut.Y - where.Y) * 60 + (cut.X - where.X); // into 0x7E2B20
		SHPStruct * const image = shape->AlphaImage; // +0x38, not tested for null
		int picked = 0;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): the frame by the object's facing.
			picked = Library::Gamma1::Alpha_Frame(shape);
		}
		RectangleStruct frame{};
		image->GetFrameBounds(&frame, picked); // 0x69E7E0
		int const top = std::max(cut.Y, screen.Y + frame.Y);
		int const bottom = std::min(cut.Y + cut.Height, screen.Y + frame.Y + frame.Height);
		int const left = std::max(cut.X, screen.X + frame.X);
		int const right = std::min(cut.X + cut.Width, screen.X + frame.X + frame.Width);
		ABuffer * const buffer = ABuffer::Instance; // 0x87E8A4
		int const destSkip = buffer->Width - right + left; // +0x28
		int const maskSkip = 60 - cut.Width;
		int const sourceSkip = frame.Width - (right - left);
		unsigned char const * const pixels = image->GetPixels(picked); // 0x69E740
		// Quirk: the column is the cut's, the view's x not taken off.
		auto * word = static_cast<unsigned short *>(buffer->GetBuffer(left, top - DSurface::ViewBounds.Y)); // 0x4114B0
		int sourceAt = frame.Width * (top - screen.Y - frame.Y) + (left - screen.X - frame.X);
		for (int rows = bottom - top; rows > 0; --rows) {
			for (int column = left; column < right; ++column) {
				unsigned char const alpha = pixels[sourceAt++];
				if (CellMask[maskAt++] != ' ') {
					Blend(word, alpha);
				}
				word = buffer->AdjustPointer(word + 1);
			}
			sourceAt += sourceSkip;
			maskAt += maskSkip;
			word = buffer->AdjustPointer(word + destSkip);
		}
	}
}

// gamemd 0x421350 AlphaShapeClass::DrawIntoArea(RectangleStruct const &) (?)
void AlphaShapeClass::DrawIntoArea(RectangleStruct const & area)
{
	for (int index = 0; index < Array.Count; ++index) { // 0x88A100
		AlphaShapeClass * const shape = Array.Items[index];
		if constexpr (Library::Points) {
			// LIBRARY Gamma8 (Ares 0.C): as DrawIntoCell.
			if (Library::Gamma8::Alpha_Light_Hidden(shape)) {
				continue;
			}
		}
		RectangleStruct const screen = OnScreen(*shape);
		RectangleStruct cut{};
		Drawing::Intersect(&cut, screen, area, nullptr, nullptr); // 0x421B60
		if (cut.Width <= 0 || cut.Height <= 0) {
			continue;
		}
		if (shape->AlphaImage == nullptr) { // +0x38
			shape->AlphaImage = shape->AttachedTo->GetType()->AlphaImage; // +0x24; slot 34 (+0x88); +0xAC
		}
		SHPStruct * const image = shape->AlphaImage;
		int picked = 0;
		if constexpr (Library::Points) {
			// LIBRARY Gamma1 (Ares 0.1): the frame by the object's facing.
			picked = Library::Gamma1::Alpha_Frame(shape);
		}
		RectangleStruct frame{};
		image->GetFrameBounds(&frame, picked); // 0x69E7E0
		int const top = std::max(cut.Y, screen.Y + frame.Y);
		int const bottom = std::min(area.Y + area.Height, screen.Y + frame.Y + frame.Height);
		int const left = std::max(cut.X, screen.X + frame.X);
		int const right = std::min(area.X + area.Width, screen.X + frame.X + frame.Width);
		ABuffer * const buffer = ABuffer::Instance; // 0x87E8A4
		int const destSkip = buffer->Width - right + left; // +0x28
		int const sourceSkip = frame.Width - (right - left);
		unsigned char const * const pixels = image->GetPixels(picked); // 0x69E740
		auto * word = static_cast<unsigned short *>(
			buffer->GetBuffer(left - DSurface::ViewBounds.X, top - DSurface::ViewBounds.Y)); // 0x4114B0
		int sourceAt = frame.Width * (top - screen.Y - frame.Y) + (left - screen.X - frame.X);
		for (int rows = bottom - top; rows > 0; --rows) {
			for (int column = left; column < right; ++column) {
				Blend(word, pixels[sourceAt++]);
				word = buffer->AdjustPointer(word + 1);
			}
			sourceAt += sourceSkip;
			word = buffer->AdjustPointer(word + destSkip);
		}
	}
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for AlphaShapeClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x421AC0 VectorClass<AlphaShapeClass *>::~VectorClass() (deleting)
// gamemd 0x421B10 DynamicVectorClass<AlphaShapeClass *>::~DynamicVectorClass() (deleting)
template VectorClass<AlphaShapeClass *>::~VectorClass();
// gamemd 0x421860 VectorClass<AlphaShapeClass *>::operator==(VectorClass<AlphaShapeClass *> const &) const
template bool VectorClass<AlphaShapeClass *>::operator==(VectorClass<AlphaShapeClass *> const &) const;
// gamemd 0x4218A0 VectorClass<AlphaShapeClass *>::SetCapacity(int, AlphaShapeClass * *)
template bool VectorClass<AlphaShapeClass *>::SetCapacity(int, AlphaShapeClass * *);
// gamemd 0x4219E0 DynamicVectorClass<AlphaShapeClass *>::SetCapacity(int, AlphaShapeClass * *)
template bool DynamicVectorClass<AlphaShapeClass *>::SetCapacity(int, AlphaShapeClass * *);
// gamemd 0x421950 VectorClass<AlphaShapeClass *>::Clear()
template void VectorClass<AlphaShapeClass *>::Clear();
// gamemd 0x421800 DynamicVectorClass<AlphaShapeClass *>::Clear()
template void DynamicVectorClass<AlphaShapeClass *>::Clear();
// gamemd 0x421980 VectorClass<AlphaShapeClass *>::FindItemIndex(AlphaShapeClass * const &) const
template int VectorClass<AlphaShapeClass *>::FindItemIndex(AlphaShapeClass * const &) const;
// gamemd 0x421A90 DynamicVectorClass<AlphaShapeClass *>::FindItemIndex(AlphaShapeClass * const &) const
template int DynamicVectorClass<AlphaShapeClass *>::FindItemIndex(AlphaShapeClass * const &) const;
// gamemd 0x4219C0 VectorClass<AlphaShapeClass *>::GetItemIndex(AlphaShapeClass * const *) const
// gamemd 0x421830 VectorClass<AlphaShapeClass *>::GetItemIndex(AlphaShapeClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<AlphaShapeClass *>::GetItemIndex(AlphaShapeClass * const *) const;
// gamemd 0x421850 VectorClass<AlphaShapeClass *>::GetItem(int) const
template AlphaShapeClass * VectorClass<AlphaShapeClass *>::GetItem(int) const;
