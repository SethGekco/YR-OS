// AnimClass's saved-game read (gamemd 0x425280), its saved image and the
// class factory's constructor (0x422720).

#include "anim/animclass.h"

#include "convert/colorscheme.h"
#include "game/globals.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <bit>
#include <cstdint>
#include <new>

// gamemd 0x425280 AnimClass::Load(IStream *)
long OPENYR_SYSTEM_CALL AnimClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructors (ObjectClass 0x5F3B50, the stage counter's
	// timer) and the four vtable words come first in the original.
	Animation.Timer.ConstructNoInit(); // 0x426620; +0xB4
	// Both sound handles start afresh: whatever event they held is gone.
	new (&StartSoundAudioController) AudioController(); // +0x1A0; 0x405BE0
	new (&StopSoundAudioController) AudioController();  // +0x1B4
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));           // 0x6CF240 on 0xB0C110; +0xC8
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&OwnerObject));    // +0xCC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&AttachedBullet)); // +0x17C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Owner));          // +0x180
	// The palette again: the colour scheme Save noted (LightConvertIndex),
	// else the one PaletteName names (GeneratePalette, its first scheme's).
	int const index = LightConvertIndex; // +0xD8
	if (index >= 0) {
		if (index < ColorScheme::Array.Count) { // 0xB054E0
			LightConvert = ColorScheme::Array.Items[index]->LightConvert; // 0xB054D4; +0x30C; +0xD4
		}
		// An index past the list leaves LightConvert as it was read: the
		// saved, stale address in the executable; null here (Unpack_Image
		// does not restore an address).
		return result;
	}
	if (PaletteName[0] != '\0') { // +0xDC
		if (DynamicVectorClass<ColorScheme *> * const palette = ColorScheme::GeneratePalette(PaletteName)) { // 0x6263D0
			if (ColorScheme * const scheme = palette->GetItem(0)) { // slot 6
				LightConvert = scheme->LightConvert;
				return result;
			}
		}
	}
	LightConvert = nullptr;
	return result;
}

namespace {

void Put_Double(unsigned char * image, int offset, double value)
{
	std::uint64_t const bits = std::bit_cast<std::uint64_t>(value);
	TriggerImage::Put32(image, offset, static_cast<unsigned>(bits));
	TriggerImage::Put32(image, offset + 4, static_cast<unsigned>(bits >> 32));
}

double Get_Double(unsigned char const * image, int offset)
{
	std::uint64_t const bits = static_cast<std::uint64_t>(TriggerImage::Get32(image, offset))
		| static_cast<std::uint64_t>(TriggerImage::Get32(image, offset + 4)) << 32;
	return std::bit_cast<double>(bits);
}

void Put_Float(unsigned char * image, int offset, float value)
{
	TriggerImage::Put32(image, offset, std::bit_cast<std::uint32_t>(value));
}

float Get_Float(unsigned char const * image, int offset)
{
	return std::bit_cast<float>(static_cast<std::uint32_t>(TriggerImage::Get32(image, offset)));
}

void Put_Int(unsigned char * image, int offset, int value)
{
	TriggerImage::Put32(image, offset, static_cast<unsigned>(value));
}

int Get_Int(unsigned char const * image, int offset)
{
	return static_cast<int>(TriggerImage::Get32(image, offset));
}

} // namespace

// Not a game function: the fields at their offsets in the saved image
// (see AbstractClass::Pack_Image). LightConvert is written as the
// address it is; the sound handles (+0x1A0, +0x1B4) are not written (Load
// starts them afresh).
void AnimClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	if (Size() < 0x1C8) {
		return;
	}
	Put_Int(image, 0xAC, Animation.Value);
	image[0xB0] = Animation.HasChanged ? 1 : 0;
	Put_Int(image, 0xB4, Animation.Timer.StartTime);
	Put_Int(image, 0xB8, Animation.Timer.Clock);
	Put_Int(image, 0xBC, Animation.Timer.TimeLeft);
	Put_Int(image, 0xC0, Animation.Rate);
	Put_Int(image, 0xC4, Animation.Step);
	Put32(image, 0xC8, IdOf(Type));
	Put32(image, 0xCC, IdOf(OwnerObject));
	Put_Int(image, 0xD0, unknown_D0);
	Put32(image, 0xD4, IdOf(LightConvert));
	Put_Int(image, 0xD8, LightConvertIndex);
	for (int i = 0; i < 0x20; ++i) {
		image[0xDC + i] = static_cast<unsigned char>(PaletteName[i]);
	}
	Put_Int(image, 0xFC, TintColor);
	Put_Int(image, 0x100, ZAdjust);
	Put_Int(image, 0x104, YSortAdjust);
	Put_Int(image, 0x108, FlamingGuyCoords.X);
	Put_Int(image, 0x10C, FlamingGuyCoords.Y);
	Put_Int(image, 0x110, FlamingGuyCoords.Z);
	Put_Int(image, 0x114, FlamingGuyRetries);
	image[0x118] = IsBuildingAnim ? 1 : 0;
	image[0x119] = UnderTemporal ? 1 : 0;
	image[0x11A] = Paused ? 1 : 0;
	image[0x11B] = Unpaused ? 1 : 0;
	Put_Int(image, 0x11C, PausedAnimFrame);
	image[0x120] = Reverse ? 1 : 0;
	Put_Double(image, 0x128, Bounce.Elasticity);
	Put_Double(image, 0x130, Bounce.Gravity);
	Put_Double(image, 0x138, Bounce.MaxVelocity);
	Put_Float(image, 0x140, Bounce.Coords.X);
	Put_Float(image, 0x144, Bounce.Coords.Y);
	Put_Float(image, 0x148, Bounce.Coords.Z);
	Put_Float(image, 0x14C, Bounce.Velocity.X);
	Put_Float(image, 0x150, Bounce.Velocity.Y);
	Put_Float(image, 0x154, Bounce.Velocity.Z);
	Put_Float(image, 0x158, Bounce.CurrentAngle.X);
	Put_Float(image, 0x15C, Bounce.CurrentAngle.Y);
	Put_Float(image, 0x160, Bounce.CurrentAngle.Z);
	Put_Float(image, 0x164, Bounce.CurrentAngle.W);
	Put_Float(image, 0x168, Bounce.AngularVelocity.X);
	Put_Float(image, 0x16C, Bounce.AngularVelocity.Y);
	Put_Float(image, 0x170, Bounce.AngularVelocity.Z);
	Put_Float(image, 0x174, Bounce.AngularVelocity.W);
	image[0x178] = TranslucencyLevel;
	image[0x179] = TimeToDie ? 1 : 0;
	Put32(image, 0x17C, IdOf(AttachedBullet));
	Put32(image, 0x180, IdOf(Owner));
	Put_Int(image, 0x184, LoopDelay);
	Put_Double(image, 0x188, Accum);
	Put32(image, 0x190, AnimFlags);
	image[0x194] = HasExtras ? 1 : 0;
	image[0x195] = RemainingIterations;
	image[0x196] = UseCellLightConvert ? 1 : 0;
	image[0x197] = DeleteOnMapCleanup ? 1 : 0;
	image[0x198] = IsInert ? 1 : 0;
	image[0x199] = IsFogged ? 1 : 0;
	image[0x19A] = FlamingGuyExpire ? 1 : 0;
	image[0x19B] = UnableToContinue ? 1 : 0;
	image[0x19C] = SkipProcessOnce ? 1 : 0;
	image[0x19D] = Invisible ? 1 : 0;
	image[0x19E] = PowerOff ? 1 : 0;
}

// Not a game function: the fields Pack_Image wrote. The ids of the type,
// followed object, bullet and house are the saved game's (Load hands them
// to the swizzle manager); LightConvert's address is not taken back (null,
// Load works it out again).
void AnimClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	if (Size() < 0x1C8) {
		return;
	}
	Animation.Value = Get_Int(image, 0xAC);
	Animation.HasChanged = image[0xB0] != 0;
	Animation.Timer.StartTime = Get_Int(image, 0xB4);
	Animation.Timer.Clock = Get_Int(image, 0xB8);
	Animation.Timer.TimeLeft = Get_Int(image, 0xBC);
	Animation.Rate = Get_Int(image, 0xC0);
	Animation.Step = Get_Int(image, 0xC4);
	Type = FromId<AnimTypeClass>(Get32(image, 0xC8));
	OwnerObject = FromId<ObjectClass>(Get32(image, 0xCC));
	unknown_D0 = Get_Int(image, 0xD0);
	LightConvert = nullptr;
	LightConvertIndex = Get_Int(image, 0xD8);
	for (int i = 0; i < 0x20; ++i) {
		PaletteName[i] = static_cast<char>(image[0xDC + i]);
	}
	TintColor = Get_Int(image, 0xFC);
	ZAdjust = Get_Int(image, 0x100);
	YSortAdjust = Get_Int(image, 0x104);
	FlamingGuyCoords = CoordStruct{Get_Int(image, 0x108), Get_Int(image, 0x10C), Get_Int(image, 0x110)};
	FlamingGuyRetries = Get_Int(image, 0x114);
	IsBuildingAnim = image[0x118] != 0;
	UnderTemporal = image[0x119] != 0;
	Paused = image[0x11A] != 0;
	Unpaused = image[0x11B] != 0;
	PausedAnimFrame = Get_Int(image, 0x11C);
	Reverse = image[0x120] != 0;
	Bounce.Elasticity = Get_Double(image, 0x128);
	Bounce.Gravity = Get_Double(image, 0x130);
	Bounce.MaxVelocity = Get_Double(image, 0x138);
	Bounce.Coords = Vector3D<float>{Get_Float(image, 0x140), Get_Float(image, 0x144), Get_Float(image, 0x148)};
	Bounce.Velocity = Vector3D<float>{Get_Float(image, 0x14C), Get_Float(image, 0x150), Get_Float(image, 0x154)};
	Bounce.CurrentAngle = Quaternion(Get_Float(image, 0x158), Get_Float(image, 0x15C), Get_Float(image, 0x160),
		Get_Float(image, 0x164));
	Bounce.AngularVelocity = Quaternion(Get_Float(image, 0x168), Get_Float(image, 0x16C), Get_Float(image, 0x170),
		Get_Float(image, 0x174));
	TranslucencyLevel = image[0x178];
	TimeToDie = image[0x179] != 0;
	AttachedBullet = FromId<BulletClass>(Get32(image, 0x17C));
	Owner = FromId<HouseClass>(Get32(image, 0x180));
	LoopDelay = Get_Int(image, 0x184);
	Accum = Get_Double(image, 0x188);
	AnimFlags = Get32(image, 0x190);
	HasExtras = image[0x194] != 0;
	RemainingIterations = image[0x195];
	UseCellLightConvert = image[0x196] != 0;
	DeleteOnMapCleanup = image[0x197] != 0;
	IsInert = image[0x198] != 0;
	IsFogged = image[0x199] != 0;
	FlamingGuyExpire = image[0x19A] != 0;
	UnableToContinue = image[0x19B] != 0;
	SkipProcessOnce = image[0x19C] != 0;
	Invisible = image[0x19D] != 0;
	PowerOff = image[0x19E] != 0;
}

// gamemd 0x422720 AnimClass::AnimClass()
void AnimClass::ConstructNoInit()
{
	// ObjectClass's constructor (0x5F3900) ran when the C++ object was
	// made. The members, in the executable's words:
	Animation.Value = 0;                                // +0xAC
	Animation.HasChanged = false;                       // +0xB0
	Animation.Timer.StartTime = Unsorted::CurrentFrame; // +0xB4; 0xA8ED84
	Animation.Timer.TimeLeft = 0;                       // +0xBC
	Animation.Rate = 0;                                 // +0xC0
	Animation.Step = 1;                                 // +0xC4
	Type = nullptr;                                     // +0xC8
	OwnerObject = nullptr;                              // +0xCC
	unknown_D0 = -1;                                    // +0xD0
	LightConvert = nullptr;                             // +0xD4
	LightConvertIndex = -1;                             // +0xD8
	TintColor = 1000;                                   // +0xFC
	ZAdjust = 0;                                        // +0x100
	YSortAdjust = 0;                                    // +0x104
	IsBuildingAnim = false;                             // +0x118
	UnderTemporal = false;                              // +0x119
	Paused = false;                                     // +0x11A
	Unpaused = false;                                   // +0x11B
	PausedAnimFrame = 0;                                // +0x11C
	Reverse = false;                                    // +0x120
	// BounceClass's construction, inlined: three zero doubles and two
	// identity quaternions (0x645C30 with 0, 0, 0, 1.0); the position and
	// velocity are not written.
	Bounce.Elasticity = 0.0;                            // +0x128
	Bounce.Gravity = 0.0;                               // +0x130
	Bounce.MaxVelocity = 0.0;                           // +0x138
	Bounce.CurrentAngle = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);    // +0x158
	Bounce.AngularVelocity = Quaternion(0.0f, 0.0f, 0.0f, 1.0f); // +0x168
	Accum = 0.0;                                        // +0x188, both words zero
	TimeToDie = false;                                  // +0x179
	LoopDelay = 0;                                      // +0x184
	HasExtras = false;                                  // +0x194
	RemainingIterations = 1;                            // +0x195
	UseCellLightConvert = false;                        // +0x196
	DeleteOnMapCleanup = false;                         // +0x197
	UnableToContinue = false;                           // +0x19B
	SkipProcessOnce = true;                             // +0x19C
	Invisible = false;                                  // +0x19D
	PowerOff = false;                                   // +0x19E
	// The four vtable words (0x7E3354, 0x7E3338, 0x7E3330, 0x7E3328) are
	// the language's part.
	Array.AddItem(this); // 0xA8E9A8: the vector's own growth rule, inlined
	// Both sound handles constructed (0x405BE0) over what they held.
	new (&StartSoundAudioController) AudioController(); // +0x1A0
	new (&StopSoundAudioController) AudioController();  // +0x1B4
	IsAlive = true; // +0x90
}
