// ParticleClass's saved-game read (gamemd 0x62D7A0), its saved image and the
// class factory's constructor (0x62BB20).

#include "particle/particleclass.h"

#include "game/initialvalues.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

#include <bit>
#include <cstdint>

// gamemd 0x62D7A0 ParticleClass::Load(IStream *)
long OPENYR_SYSTEM_CALL ParticleClass::Load(IStream * stream)
{
	long const result = ObjectClass::Load(stream); // 0x5F5E80
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor (ObjectClass 0x5F3B50) and the four vtable
	// words come first in the original: nothing to do here.
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&Type));           // 0x6CF240 on 0xB0C110; +0xAC
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&ParticleSystem)); // +0x124
	// ObjectClass's positive answer is not passed on.
	return 0;
}

namespace {

void Put_Int(unsigned char * image, int offset, int value)
{
	TriggerImage::Put32(image, offset, static_cast<unsigned>(value));
}

int Get_Int(unsigned char const * image, int offset)
{
	return static_cast<int>(TriggerImage::Get32(image, offset));
}

void Put_Float(unsigned char * image, int offset, float value)
{
	TriggerImage::Put32(image, offset, std::bit_cast<std::uint32_t>(value));
}

float Get_Float(unsigned char const * image, int offset)
{
	return std::bit_cast<float>(static_cast<std::uint32_t>(TriggerImage::Get32(image, offset)));
}

void Put_Coord(unsigned char * image, int offset, CoordStruct const & coord)
{
	Put_Int(image, offset, coord.X);
	Put_Int(image, offset + 4, coord.Y);
	Put_Int(image, offset + 8, coord.Z);
}

CoordStruct Get_Coord(unsigned char const * image, int offset)
{
	return CoordStruct{Get_Int(image, offset), Get_Int(image, offset + 4), Get_Int(image, offset + 8)};
}

} // namespace

// Not a game function: the fields at their offsets in the saved image
// (see AbstractClass::Pack_Image).
void ParticleClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	ObjectClass::Pack_Image(image);
	if (Size() < 0x138) {
		return;
	}
	Put32(image, 0xAC, IdOf(Type));
	image[0xB0] = Color.R;
	image[0xB1] = Color.G;
	image[0xB2] = Color.B;
	Put_Int(image, 0xB4, ColorIndex);
	std::uint64_t const factor = std::bit_cast<std::uint64_t>(ColorFactor);
	Put32(image, 0xB8, static_cast<unsigned>(factor));
	Put32(image, 0xBC, static_cast<unsigned>(factor >> 32));
	Put_Coord(image, 0xC0, Velocity);
	for (int i = 0; i < 3; ++i) {
		Put_Float(image, 0xCC + 4 * i, Drift[i]);
		Put_Float(image, 0x10C + 4 * i, Direction[i]);
		Put_Float(image, 0x118 + 4 * i, Position[i]);
	}
	Put_Int(image, 0xD8, unknown_D8);
	Put_Int(image, 0xDC, unknown_DC);
	Put_Int(image, 0xE0, unknown_E0);
	Put_Float(image, 0xE4, Speed);
	Put_Coord(image, 0xE8, TargetCoords);
	Put_Coord(image, 0xF4, StartCoords);
	Put_Coord(image, 0x100, unknown_coords_100);
	Put32(image, 0x124, IdOf(ParticleSystem));
	Put16(image, 0x128, static_cast<unsigned short>(RemainingEC));
	Put16(image, 0x12A, static_cast<unsigned short>(RemainingDC));
	image[0x12C] = StateAIAdvance;
	image[0x12D] = unknown_12D;
	image[0x12E] = StartStateAI;
	image[0x12F] = Translucency;
	image[0x130] = unknown_130;
	image[0x131] = unknown_131;
}

// Not a game function: the fields Pack_Image wrote; the type's and the
// system's ids are the saved game's (Load hands them to the swizzle
// manager).
void ParticleClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	ObjectClass::Unpack_Image(image);
	if (Size() < 0x138) {
		return;
	}
	Type = FromId<ParticleTypeClass>(Get32(image, 0xAC));
	Color.R = image[0xB0];
	Color.G = image[0xB1];
	Color.B = image[0xB2];
	ColorIndex = Get_Int(image, 0xB4);
	std::uint64_t const factor = static_cast<std::uint64_t>(Get32(image, 0xB8))
		| static_cast<std::uint64_t>(Get32(image, 0xBC)) << 32;
	ColorFactor = std::bit_cast<double>(factor);
	Velocity = Get_Coord(image, 0xC0);
	for (int i = 0; i < 3; ++i) {
		Drift[i] = Get_Float(image, 0xCC + 4 * i);
		Direction[i] = Get_Float(image, 0x10C + 4 * i);
		Position[i] = Get_Float(image, 0x118 + 4 * i);
	}
	unknown_D8 = Get_Int(image, 0xD8);
	unknown_DC = Get_Int(image, 0xDC);
	unknown_E0 = Get_Int(image, 0xE0);
	Speed = Get_Float(image, 0xE4);
	TargetCoords = Get_Coord(image, 0xE8);
	StartCoords = Get_Coord(image, 0xF4);
	unknown_coords_100 = Get_Coord(image, 0x100);
	ParticleSystem = FromId<ParticleSystemClass>(Get32(image, 0x124));
	RemainingEC = static_cast<short>(Get16(image, 0x128));
	RemainingDC = static_cast<short>(Get16(image, 0x12A));
	StateAIAdvance = image[0x12C];
	unknown_12D = image[0x12D];
	StartStateAI = image[0x12E];
	Translucency = image[0x12F];
	unknown_130 = image[0x130];
	unknown_131 = image[0x131];
}

// gamemd 0x62BB20 ParticleClass::ParticleClass()
void ParticleClass::ConstructNoInit()
{
	// ObjectClass's constructor (0x5F3900) ran when the C++ object was
	// made. The members, in the executable's words:
	Type = nullptr;              // +0xAC
	Color = ColorStruct{0, 0, 0}; // +0xB0..+0xB2
	ColorFactor = 0.0;           // +0xB8, two dword zeros
	ColorIndex = 0;              // +0xB4
	Velocity = CoordStruct{0, 0, 0}; // +0xC0
	Drift[0] = 0.0f;             // +0xCC
	Drift[1] = 0.0f;             // +0xD0
	Drift[2] = -1.0f;            // +0xD4, 0xBF800000
	unknown_D8 = 0;
	unknown_DC = 0;
	unknown_E0 = 0;
	Speed = 0.0f;                // +0xE4
	// The zero coordinates at 0xAC49D8, read for each of the three.
	CoordStruct const zero{InitialValues::g_ac49d8, InitialValues::g_ac49dc, InitialValues::g_ac49e0};
	TargetCoords = zero;         // +0xE8
	StartCoords = zero;          // +0xF4
	unknown_coords_100 = zero;   // +0x100
	Direction[0] = 0.0f;         // +0x10C
	Direction[1] = 0.0f;
	Direction[2] = 0.0f;
	Position[0] = 0.0f;          // +0x118
	Position[1] = 0.0f;
	Position[2] = 0.0f;
	ParticleSystem = nullptr;    // +0x124
	StateAIAdvance = 0;          // +0x12C
	unknown_12D = 0;
	StartStateAI = 0;
	Translucency = 0;
	unknown_130 = 0;
	unknown_131 = 0;             // +0x131
	// The four vtable words (0x7EF954, 0x7EF938, 0x7EF930, 0x7EF928) are
	// the language's part.
	Array.AddItem(this); // 0xA83DC8: the vector's own growth rule, inlined
}
