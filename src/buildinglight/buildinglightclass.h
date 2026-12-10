#pragma once

#include "object/objectclass.h"

#include "runtime/vectorclass.h"

class TechnoClass;
struct IStream;

// What a building's spotlight does (YRpp SpotlightBehaviour).
enum class SpotlightBehaviour : unsigned int
{
	None = 0,
	Sweep = 1,
	Circle = 2,
	Follow = 3,
};

// A building's spotlight (YRpp BuildingLightClass.h), an ObjectClass
// (0xAC bytes) followed by its motion, 0xE8 bytes in all. The vtable
// (0x7E3AF4?) is ObjectClass's 122 slots with its own overrides. Only the
// fields the converted functions touch are declared.
class BuildingLightClass : public ObjectClass
{
public:
	// The loading path and the tests': ObjectClass's fresh object with the
	// fields below at rest; not listed in Array.
	BuildingLightClass() = default;

	// The spotlight of `owner` (YRpp: ObjectClass *; the facing read is a
	// TechnoClass's): ObjectClass's fresh object, listed in Array. With an
	// owner the light takes its two positions around it (MoveAround, in
	// line), stands at the nearer one, leaves limbo through ObjectClass's
	// own Unlimbo (not slot 54) and joins the logic list when that
	// worked, starts sweeping (SetBehaviour) and turns the other way
	// (Direction) when its place in Array is odd.
	explicit BuildingLightClass(TechnoClass * owner);

	// Slot 8 (+0x20), the deleting form: the light goes into limbo through
	// ObjectClass's own Limbo (not slot 53) and leaves the logic list when
	// that worked, leaves Array, then ObjectClass's destructor.
	~BuildingLightClass() override;
	// gamemd 0x4370B0 BuildingLightClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::BuildingLight; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0xE8).
	// gamemd 0x436900 BuildingLightClass::Size() const
	int Size() const override { return 0xE8; }

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 53 (+0xD4): ObjectClass's body; a light that went into limbo
	// then leaves the logic list (LogicClass::RemoveObject).
	bool Limbo() override;

	// Slot 6 (+0x18): AbstractClass's part (Internal_Save), whose answer
	// is handed on.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// Slot 5 (+0x14), IPersistStream: ObjectClass's Load, whose answer is
	// handed on; after a good one the owner and the followed object go to
	// the swizzle manager.
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Not game functions: ObjectClass's saved-game image (see
	// AbstractClass::Pack_Image) with the motion at its offsets (+0xB0 ..
	// +0xE4, the two pointers as their four bytes). Unpack_Image takes it
	// back (the pointers as ids until swizzled).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// Slot 13 (+0x34): ObjectClass's part, then Speed, the two positions,
	// Acceleration, Direction, BehaviourMode and the ids (Fetch_ID) of the
	// followed object and of the owner, each left out when null.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 10 (+0x28): ObjectClass's body, then the followed object and
	// the owning building are forgotten when either is the expired pointer
	// (whatever "removed" says).
	void PointerExpired(AbstractClass * object, bool removed) override;

	// Slot 34 (+0x88): a spotlight has no type.
	// gamemd 0x4369E0 BuildingLightClass::GetType() const
	ObjectTypeClass * GetType() const override { return nullptr; }

	// Slot 30 (+0x78): always Air.
	// gamemd 0x4369F0 BuildingLightClass::InWhichLayer() const
	Layer InWhichLayer() const override { return Layer::Air; }

	// Slot 54 (+0xD8): ObjectClass's body; a light that came out of limbo
	// then joins the logic list (LogicClass::AddObject, unsorted). An
	// alive light reaches ObjectClass::Unlimbo's unchecked type read (see
	// there).
	bool Unlimbo(CoordStruct const & coords, DirType facing) override;

	// Slot 23 (+0x5C), one logic frame (ObjectClass's part is not run). A
	// light whose owner is gone or dead is removed (UnInit). Otherwise it
	// is put (SetLocation) where its behaviour takes it:
	//   Sweep   the speed (an angle) grows by the acceleration, which
	//           eases off past half of [AudioVisual] SpotlightAngle and
	//           turns the swing around (Direction) when it crosses zero,
	//           and builds up again (to SpotlightSpeed) inside it; the
	//           place is Origin plus (Destination - Origin) turned by the
	//           speed about Z (Matrix3D, as floats), truncated;
	//   Circle  the speed grows by 4 SpotlightSpeed (less 2 pi past it);
	//           the place is the owner's Location plus (Destination - the
	//           owner's Location) turned likewise;
	//   Follow  a quarter of the way from the light to the followed
	//           object while that is alive and nearer the owner than
	//           SpotlightMovementRadius; otherwise sweeping begins
	//           (SetBehaviour) and the light stays where it is (see the
	//           .cpp);
	//   None    where it is.
	// Then a sweeping light of a living, powered building with a tag
	// raises event 35 (the building, the zero cell) on it when an enemy
	// infantry or vehicle in the 3x3 cells around the light is nearer than
	// GetStrayStep x 5.97 (truncated) + 30 + SpotlightRadius leptons.
	void Update() override;

	// Slot 69 (+0x114): the light's circle on the ground and its beam from
	// the building; `location` and `bounds` are not read. Nothing without
	// a behaviour or an owner, for an owner that is not a living, powered,
	// unfogged (+0x6E7) building, or, with fog of war, where the light's
	// Location is fogged (MapClass::IsLocationFogged). The circle: a new
	// SpotlightClass (size 0x10) at Location whose MovementRadius is 80, or
	// for a following light farther from the owner (both GetCoords, the
	// table square root) than SpotlightLocationRadius, 80 plus the stray
	// step (worked out again in line, 0 inside the radius) held to 0..89;
	// it is drawn (SpotlightClass::Draw) and deleted. The beam, when the
	// light is at least w = GetStrayStep x 5.97 (truncated) +
	// SpotlightRadius from the owner (Math::Length): two lines on
	// DSurface::Temp (DrawMultiplyingLine_AZ, slot 14, clipped to the
	// surface's GetRect, slot 30, and first to DSurface::ViewBounds by
	// Line_In_Bounds) from the owner's GetCoords 430 leptons up to its
	// Location turned by +a and by -a about the owner (a = the table asin
	// of w over that distance; Matrix3D floats, the second end's base the
	// owner's coordinates as floats), each point through CoordsToClient
	// moved by the corner of ViewBounds; the brightening 0x4B - 6 x the
	// stray step, the depths -AdjustForZ(owner Z + 400) and
	// -AdjustForZ(Location Z + 250), the depth not written. Without
	// DSurface::Temp the beam is drawn through null, and radii fewer than
	// ten leptons apart divide by zero, as in the executable (the fixes
	// SpotlightDrawNoTempSurface and SpotlightDrawStrayStepZero guard them).
	void DrawIt(Point2D const * location, RectangleStruct const * bounds) const override;

	// Starts a behaviour: the speed is zeroed; Follow picks the nearest
	// enemy infantry or vehicle in the 3x3 cells around the light (the
	// owner's house decides who is an enemy) as the object to follow.
	void SetBehaviour(SpotlightBehaviour mode);

	// (?) Works out the two positions of the light around `owner`: both lie
	// on the line the owner faces along (its PrimaryFacing, read as a
	// signed word less 0x3FFF, times -2 pi / 65534), X by the cosine and Y
	// against the sine, truncated, at the owner's height: Destination
	// [AudioVisual] SpotlightLocationRadius leptons ahead of the owner's
	// Location, Origin SpotlightMovementRadius leptons behind it. The
	// light then stands at Destination (SetLocation, slot 109). Named by
	// behavior.
	void MoveAround(TechnoClass const * owner);

	// (?) How far the light has strayed, in tenths of the band between the
	// two radii: the distance between the light's and the owner's GetCoords
	// (the table square root, truncated), less SpotlightLocationRadius,
	// divided by a tenth of (SpotlightMovementRadius -
	// SpotlightLocationRadius); 0 inside the nearer radius. Named by
	// behavior.
	int GetStrayStep() const;

	// (?) The beam's half width at the light: GetStrayStep (in line) x
	// 5.97 (truncated) + SpotlightRadius, as Draw and Update work it out
	// in line. No caller in the executable. Named by behavior.
	int GetBeamWidth() const;

	// Every spotlight made by the game's constructor (YRpp
	// BuildingLightClass::Array, 0x8B4190): the generated
	// BuildingLightClass_Array of game/initialvalues.h.
	static DynamicVectorClass<BuildingLightClass *> & Array; // 0x8B4190

	double Speed = 0.0;                                    // +0xB0
	CoordStruct Origin{0, 0, 0};                           // +0xB8  (?) YRpp field_B8: the far end of the sweep
	CoordStruct Destination{0, 0, 0};                      // +0xC4  (?) YRpp field_C4: where the light is put first
	double Acceleration = 0.0;                             // +0xD0
	bool Direction = false;                                // +0xD8
	SpotlightBehaviour BehaviourMode = SpotlightBehaviour::None; // +0xDC
	ObjectClass * FollowingObject = nullptr;               // +0xE0
	TechnoClass * OwnerObject = nullptr;                   // +0xE4  the building the light belongs to
};
