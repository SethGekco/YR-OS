// The voxel renderer (graphics/voxeldraw.h).
#include "graphics/voxeldraw.h"

#include "game/initialvalues.h"
#include "graphics/matrix3dmath.h"
#include "graphics/surface.h"
#include "graphics/voxelpalette.h"
#include "graphics/voxeltables.h"
#include "graphics/voxlib.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

#include <cstddef>
#include <cstring>

namespace VoxelDraw {

unsigned char Pixels[0x10000];
unsigned char Depths[0x10000];

} // namespace VoxelDraw

// The static constructor: XSurface's 256 x 256, one byte per pixel, a
// Buffer over the 64 KB at 0xB2FF78 (not the surface's own); its atexit
// destructor is 0x753A30.
// gamemd 0x7539D0 BSurface::VoxelSurface initializer (?)
// gamemd 0x753A30 BSurface::VoxelSurface exit routine (?)
BSurface BSurface::VoxelSurface(256, 256, 1, VoxelDraw::Pixels);

namespace VoxelDraw {

// The same over the depth bytes at 0xB1D5E0 (atexit destructor 0x753AB0).
// gamemd 0x753A50 VoxelDraw::DepthSurface initializer (?)
// gamemd 0x753AB0 VoxelDraw::DepthSurface exit routine (?)
BSurface DepthSurface(256, 256, 1, Depths);

// Its initial value is set by 0x753AF0 (game/initialvalues.h).
RectangleStruct DirtyRect{InitialValues::g_b2fb60, InitialValues::g_b2fb64, InitialValues::g_b2fb68,
	InitialValues::g_b2fb6c};

int ClearAll = 1; // .data
int UseBuffer = 0;
int UseShades = 0;

int SectionCount = 0;
SectionEntry * Order[MaxEntries + 1] = {};
// The static constructor runs the corners' (empty) constructor 0x754900
// over the 64 entries' Corners through the vector-constructor iterator
// 0x4068F0.
// gamemd 0x753B10 VoxelDraw::Sections initializer (?)
SectionEntry Sections[MaxEntries];
SectionEntry * OtherOrder[MaxEntries] = {};
int ShadowCount = 0;
// The same for the shadows' four corners each.
// gamemd 0x753B40 VoxelDraw::Shadows initializer (?)
ShadowEntry Shadows[MaxEntries];
Vector3D<float> Min{0.0f, 0.0f, 0.0f};
Vector3D<float> Max{0.0f, 0.0f, 0.0f};
Vector3D<float> ShadowShift{0.0f, 0.0f, 0.0f};
float LightAngle = 0.0f;

unsigned Steps[256] = {};
unsigned char Shades[256] = {};
unsigned char Palette[256][3] = {};
unsigned char Remap[32][256] = {};
unsigned short Palette16[256] = {};

CornerRow const CornerTable[8] = {
	{0, 0, 3, 1, 4, 1, 1, -1, -1},
	{0, 1, 2, 0, 5, 1, 0, -1, 1},
	{0, 2, 1, 3, 6, 0, 0, 1, 1},
	{0, 3, 0, 2, 7, 0, 1, 1, -1},
	{1, 4, 7, 5, 0, 1, 1, -1, -1},
	{1, 5, 6, 4, 1, 1, 0, -1, 1},
	{1, 6, 5, 7, 2, 0, 0, 1, 1},
	{1, 7, 4, 6, 3, 0, 1, 1, -1},
};

namespace {

// The normal tables, copied from the executable.
// Mode 1: 16 normals (0x846A08).
Vector3D<float> const Normals1[16] = {
	{0x1.195336p-1f, -0x1.7fc76p-13f, -0x1.abc904p-1f},
	{0x1.2dfd6ap-13f, 0x1.194b7cp-1f, -0x1.abce2p-1f},
	{-0x1.194b7cp-1f, -0x1.1d3672p-14f, -0x1.abce2p-1f},
	{0x1.bc98a2p-14f, -0x1.195336p-1f, -0x1.abc904p-1f},
	{0x1.e5e46p-1f, 0x1.4b599ap-12f, -0x1.42d0e6p-2f},
	{-0x1.8611fep-13f, 0x1.e5e2fp-1f, -0x1.42d9dp-2f},
	{-0x1.e5e2fp-1f, 0x1.4d727ap-12f, -0x1.42d9dp-2f},
	{-0x1.d4b6a6p-12f, -0x1.e5e46p-1f, -0x1.42d0e6p-2f},
	{0x1.e6d506p-1f, -0x1.248d7ep-12f, 0x1.3d1a66p-2f},
	{0x1.a79fecp-13f, 0x1.e6d58cp-1f, 0x1.3d16bap-2f},
	{-0x1.e6d58cp-1f, -0x1.2599eep-14f, 0x1.3d16bap-2f},
	{0x1.344806p-13f, -0x1.e6d506p-1f, 0x1.3d1a66p-2f},
	{0x1.1ad03ep-1f, -0x1.711948p-17f, 0x1.aacd7cp-1f},
	{0x1.4f8b58p-16f, 0x1.1ad18ep-1f, 0x1.aacc92p-1f},
	{-0x1.1ad18ep-1f, 0x1.de2692p-15f, 0x1.aaccb4p-1f},
	{-0x1.14d2f6p-14f, -0x1.1ad03ep-1f, 0x1.aacd7cp-1f},
};

// Mode 2: 36 normals (0x846AC8).
Vector3D<float> const Normals2[36] = {
	{0x1.57a95cp-1f, 0x1.9682fap-3f, -0x1.6daad6p-1f},
	{0x1.141d4cp-2f, 0x1.2b35bp-1f, -0x1.87dd44p-1f},
	{-0x1.4c272p-5f, 0x1.8d434ap-4f, -0x1.fd29bap-1f},
	{-0x1.251548p-1f, -0x1.787adp-4f, -0x1.a12bc2p-1f},
	{-0x1.5f077cp-3f, -0x1.253a3ep-1f, -0x1.9a706ep-1f},
	{0x1.734224p-2f, -0x1.36455ep-2f, -0x1.c33dd2p-1f},
	{0x1.9ee5cep-1f, -0x1.6558eap-2f, -0x1.e1fea8p-2f},
	{0x1.a9d40ep-4f, 0x1.e0999ep-1f, -0x1.50a84cp-2f},
	{-0x1.4bd2fap-2f, 0x1.2ce2f4p-1f, -0x1.7b95a2p-1f},
	{-0x1.9a0afap-1f, 0x1.5ca1cep-2f, -0x1.f87874p-2f},
	{-0x1.54bc28p-1f, -0x1.2e27cp-1f, -0x1.d3f4ecp-2f},
	{0x1.425248p-2f, -0x1.9b2314p-1f, -0x1.031cp-1f},
	{0x1.f1fc6ep-1f, 0x1.356756p-3f, -0x1.69930cp-3f},
	{0x1.5c4f1ap-1f, 0x1.5e542ep-1f, -0x1.0d084ep-2f},
	{-0x1.0a47ccp-1f, 0x1.a7d264p-1f, -0x1.af11b6p-3f},
	{-0x1.ec5c9ap-1f, -0x1.6e9814p-3f, -0x1.a9abbp-3f},
	{-0x1.0d04e6p-2f, -0x1.dff994p-1f, -0x1.d3c3e8p-3f},
	{0x1.c1f5bep-3f, -0x1.f14e5ep-1f, 0x1.753f7cp-4f},
	{0x1.d8fd5cp-1f, -0x1.d6fd22p-3f, 0x1.396edep-2f},
	{-0x1.51dffcp-4f, 0x1.f0fa58p-1f, 0x1.ce92d6p-3f},
	{-0x1.2f0026p-1f, 0x1.64c1a8p-1f, 0x1.9f0414p-2f},
	{-0x1.d9c066p-1f, 0x1.77664p-2f, 0x1.8dc444p-4f},
	{-0x1.68fc72p-1f, -0x1.60240cp-1f, 0x1.61f3a6p-3f},
	{0x1.76fd22p-1f, -0x1.5c591p-1f, -0x1.aefb2ap-6f},
	{0x1.b5d7ccp-1f, 0x1.7f926cp-2f, 0x1.6ee914p-2f},
	{0x1.e45bbp-2f, 0x1.ac471cp-1f, 0x1.1b588ep-2f},
	{-0x1.8fd6d8p-4f, 0x1.4ee7c4p-1f, 0x1.80097p-1f},
	{-0x1.cee958p-1f, -0x1.3ad42cp-3f, 0x1.9839cep-2f},
	{-0x1.b20104p-3f, -0x1.b75792p-1f, 0x1.def524p-2f},
	{0x1.001dcp-1f, -0x1.594c02p-1f, 0x1.161006p-1f},
	{0x1.2b48b2p-1f, -0x1.c39474p-4f, 0x1.9b910cp-1f},
	{0x1.bfdeb6p-2f, 0x1.d18e32p-2f, 0x1.8d4152p-1f},
	{-0x1.5bad3ap-5f, 0x1.554542p-4f, 0x1.fdc1c6p-1f},
	{-0x1.3147dp-1f, 0x1.c2d49p-3f, 0x1.8b4742p-1f},
	{-0x1.034e12p-1f, -0x1.968124p-2f, 0x1.87e8eep-1f},
	{0x1.210cf6p-4f, -0x1.e9f516p-2f, 0x1.c02258p-1f},
};

// Mode 3: 64 normals (0x846C78).
Vector3D<float> const Normals3[64] = {
	{0x1.d3779ep-2f, -0x1.2ef912p-4f, -0x1.c5f56ap-1f},
	{0x1.03f078p-1f, 0x1.8a5c1cp-2f, -0x1.8a9542p-1f},
	{0x1.86e3b4p-4f, 0x1.d03538p-3f, -0x1.f04642p-1f},
	{-0x1.6f605ap-2f, 0x1.161cbcp-1f, -0x1.84a8e2p-1f},
	{-0x1.71f256p-2f, 0x1.105faep-3f, -0x1.d889c2p-1f},
	{-0x1.eeb63ap-2f, -0x1.4bd7f6p-2f, -0x1.a072bp-1f},
	{-0x1.281ba8p-6f, -0x1.9499dp-3f, -0x1.f5d2dp-1f},
	{0x1.48ce7p-2f, -0x1.00c198p-1f, -0x1.9b545cp-1f},
	{0x1.9956e2p-1f, 0x1.1d25aap-4f, -0x1.31797cp-1f},
	{0x1.905ab4p-2f, 0x1.8ae89ep-1f, -0x1.012382p-1f},
	{0x1.4ae212p-4f, 0x1.3a9e6ep-1f, -0x1.91ce6cp-1f},
	{-0x1.772b02p-1f, 0x1.a54e2cp-2f, -0x1.15859cp-1f},
	{-0x1.787336p-1f, 0x1.2a411cp-7f, -0x1.5aff8ep-1f},
	{-0x1.9ae07ep-1f, -0x1.9462c4p-2f, -0x1.ca0168p-2f},
	{-0x1.12b2cp-3f, -0x1.2da5bap-1f, -0x1.97f75ap-1f},
	{0x1.70694p-1f, -0x1.8141a6p-2f, -0x1.2ad9dp-1f},
	{0x1.ef0a3ep-1f, 0x1.6384bap-3f, -0x1.7f3f1p-3f},
	{0x1.858ba4p-1f, 0x1.09c842p-1f, -0x1.8eca26p-2f},
	{-0x1.d592dap-4f, 0x1.c04406p-1f, -0x1.e0a6bap-2f},
	{-0x1.109268p-1f, 0x1.89a7e4p-1f, -0x1.6aad6p-2f},
	{-0x1.ecae42p-1f, 0x1.993922p-6f, -0x1.157604p-2f},
	{-0x1.de9ab2p-2f, -0x1.71a826p-1f, -0x1.053694p-1f},
	{0x1.ded288p-5f, -0x1.b467bep-1f, -0x1.0a14aep-1f},
	{0x1.fe30cap-2f, -0x1.7ccb7ep-1f, -0x1.c85be2p-2f},
	{0x1.e0d866p-1f, -0x1.14bb1ap-2f, -0x1.b2442p-3f},
	{0x1.2af922p-1f, 0x1.9e6f2ep-1f, -0x1.fabb88p-5f},
	{0x1.786a9p-3f, 0x1.f24afp-1f, -0x1.1aa36ap-3f},
	{-0x1.c4ca2ep-1f, 0x1.cf128p-2f, -0x1.da682cp-4f},
	{-0x1.e2e83ap-1f, -0x1.54096p-2f, 0x1.8dbcecp-7f},
	{-0x1.6599eep-1f, -0x1.69c326p-1f, -0x1.d20296p-4f},
	{-0x1.d3c926p-3f, -0x1.e8cf3ap-1f, -0x1.868a94p-3f},
	{0x1.768f8ep-1f, -0x1.5a0a74p-1f, -0x1.6ef3d4p-4f},
	{0x1.f041aap-1f, 0x1.7f6b1ap-5f, 0x1.eec28cp-3f},
	{0x1.b6175ep-1f, 0x1.01c7bcp-1f, 0x1.eb2d0ap-4f},
	{-0x1.012e4p-2f, 0x1.ef96cp-1f, -0x1.53bd16p-14f},
	{-0x1.4babcap-1f, 0x1.83749ap-1f, 0x1.6744b2p-4f},
	{-0x1.f03644p-1f, 0x1.295b78p-3f, 0x1.97c1bep-3f},
	{-0x1.a8bf8p-2f, -0x1.c726aep-1f, 0x1.8d91eep-3f},
	{0x1.00cb2ap-2f, -0x1.ec1f86p-1f, -0x1.d77c88p-4f},
	{0x1.ea1db8p-2f, -0x1.af685ap-1f, 0x1.f99dccp-3f},
	{0x1.c7b3d8p-1f, -0x1.95a64p-2f, 0x1.ce04cp-3f},
	{0x1.0c506ap-1f, 0x1.86540cp-1f, 0x1.84d1eap-2f},
	{0x1.e9f6aap-4f, 0x1.e41638p-1f, 0x1.362e0ap-2f},
	{-0x1.858e22p-1f, 0x1.f5d638p-2f, 0x1.b39218p-2f},
	{-0x1.bd5476p-1f, -0x1.9e00d2p-3f, 0x1.ccecc8p-2f},
	{-0x1.6b3f42p-1f, -0x1.3470ecp-1f, 0x1.767be6p-2f},
	{0x1.3c5bdp-6f, -0x1.eaf124p-1f, 0x1.21fb82p-2f},
	{0x1.4091e2p-1f, -0x1.211d58p-1f, 0x1.134d8cp-1f},
	{0x1.8a35f8p-1f, -0x1.0367e4p-3f, 0x1.403666p-1f},
	{0x1.87440ap-1f, 0x1.671e6cp-2f, 0x1.15271cp-1f},
	{-0x1.ec4e72p-10f, 0x1.7b9474p-1f, 0x1.579a28p-1f},
	{-0x1.7bc7f8p-2f, 0x1.a30122p-1f, 0x1.c1897ap-2f},
	{-0x1.6d857ap-1f, 0x1.077ab4p-3f, 0x1.606b38p-1f},
	{-0x1.2e3fbcp-2f, -0x1.7a322ap-1f, 0x1.364778p-1f},
	{0x1.7d53cep-3f, -0x1.7a0b8p-1f, 0x1.4bdec6p-1f},
	{0x1.8cd2d4p-2f, -0x1.6f64dp-2f, 0x1.b2c732p-1f},
	{0x1.ec9108p-2f, 0x1.ff5e84p-4f, 0x1.bc4cep-1f},
	{0x1.91361ep-2f, 0x1.171194p-1f, 0x1.7b80aap-1f},
	{-0x1.cf7878p-9f, 0x1.765f52p-2f, 0x1.dc8d5cp-1f},
	{-0x1.ae9708p-2f, 0x1.f0999ep-2f, 0x1.889b0ep-1f},
	{-0x1.6b6bb2p-2f, 0x1.3eff1ap-6f, 0x1.de91p-1f},
	{-0x1.187e18p-1f, -0x1.6fd438p-2f, 0x1.82d688p-1f},
	{-0x1.b4e336p-4f, -0x1.c7cc3ap-2f, 0x1.c737dap-1f},
	{0x1.638434p-4f, -0x1.e5d7ccp-5f, 0x1.fd29bap-1f},
};

// Mode 4: 245 normals (0x846F78).
Vector3D<float> const Normals4[245] = {
	{0x1.0d9ba2p-1f, -0x1.70407cp-2f, -0x1.8a66fep-1f},
	{0x1.342fe8p-3f, 0x1.be7296p-2f, 0x1.c64a16p-1f},
	{0x1.a822bcp-2f, 0x1.79fc9p-1f, -0x1.109354p-1f},
	{0x1.33d296p-4f, 0x1.d51e96p-1f, -0x1.92f124p-2f},
	{-0x1.43bc9p-2f, 0x1.dc896ep-1f, -0x1.786876p-3f},
	{-0x1.8c3202p-1f, 0x1.3f25a2p-1f, -0x1.ccd74ap-4f},
	{-0x1.cd3b2ap-1f, 0x1.b6d268p-2f, -0x1.1cf356p-4f},
	{-0x1.ff7554p-1f, -0x1.677f6cp-7f, 0x1.6de54cp-5f},
	{-0x1.f5a33cp-1f, -0x1.42e87ep-3f, -0x1.f92296p-4f},
	{-0x1.d29282p-1f, -0x1.731162p-2f, -0x1.90a138p-3f},
	{-0x1.3f85f8p-1f, -0x1.711f2ep-1f, -0x1.34884p-2f},
	{-0x1.3d9dfep-2f, -0x1.9e6278p-1f, -0x1.feb8d8p-2f},
	{0x1.2c437p-3f, -0x1.a1b308p-1f, -0x1.1e6b84p-1f},
	{-0x1.6edb3p-1f, -0x1.6382a2p-1f, -0x1.11f926p-4f},
	{0x1.02089ep-1f, -0x1.d3c57ap-4f, -0x1.b65796p-1f},
	{0x1.d26c3cp-2f, 0x1.bec8f8p-1f, -0x1.68e15p-3f},
	{-0x1.4855dap-8f, -0x1.d478c8p-4f, -0x1.fca234p-1f},
	{-0x1.acbfb2p-4f, -0x1.4f90dap-2f, -0x1.e0c006p-1f},
	{0x1.1eee52p-1f, 0x1.815358p-1f, -0x1.620ddcp-2f},
	{-0x1.f03d14p-5f, 0x1.a4ac6cp-1f, -0x1.223316p-1f},
	{-0x1.3598e2p-2f, 0x1.98114ep-1f, -0x1.0bb29ap-1f},
	{-0x1.57d47cp-1f, 0x1.576b3cp-1f, -0x1.426b72p-2f},
	{-0x1.8e8a94p-1f, -0x1.06e008p-3f, 0x1.3aa066p-1f},
	{-0x1.d91d14p-1f, 0x1.1d102cp-2f, -0x1.0c45ccp-2f},
	{-0x1.6648a6p-1f, -0x1.19d9f4p-1f, -0x1.d23466p-2f},
	{-0x1.22f166p-1f, -0x1.08cdp-1f, -0x1.47af2p-1f},
	{0x1.bb2bbap-5f, -0x1.dda05ap-1f, -0x1.6cb0cp-2f},
	{0x1.844aa6p-1f, 0x1.25523cp-1f, -0x1.3e596cp-2f},
	{0x1.da7b0cp-9f, 0x1.3858bcp-2f, -0x1.e798b8p-1f},
	{-0x1.f27bb2p-5f, -0x1.f9492p-1f, -0x1.3232d2p-3f},
	{0x1.453cdep-1f, 0x1.748e48p-5f, -0x1.8abe48p-1f},
	{0x1.0b1ceap-1f, 0x1.ee336ap-3f, -0x1.a2f684p-1f},
	{0x1.13dea4p-2f, 0x1.45566cp-1f, -0x1.728112p-1f},
	{0x1.762d84p-5f, 0x1.587336p-1f, -0x1.7a16c6p-1f},
	{-0x1.71afcp-3f, 0x1.596ca4p-1f, -0x1.6e72b8p-1f},
	{-0x1.96a982p-2f, 0x1.45f5aep-1f, -0x1.527418p-1f},
	{-0x1.1aa044p-1f, 0x1.e3daf8p-2f, -0x1.5fc372p-1f},
	{-0x1.8b59dep-1f, 0x1.54562ep-4f, -0x1.428a1ep-1f},
	{-0x1.56f284p-1f, -0x1.e99b7p-4f, -0x1.7736cep-1f},
	{-0x1.14b684p-1f, -0x1.46163p-2f, -0x1.8ebc84p-1f},
	{-0x1.8b66fap-2f, -0x1.0babp-1f, -0x1.851deep-1f},
	{-0x1.0bbdbep-2f, -0x1.608bdap-1f, -0x1.5a5072p-1f},
	{-0x1.3e0bd4p-6f, -0x1.64679cp-1f, -0x1.6f73cp-1f},
	{0x1.36dacap-2f, -0x1.ed6884p-2f, -0x1.a4dc44p-1f},
	{0x1.5d271cp-1f, -0x1.8f9fccp-3f, -0x1.68e8a8p-1f},
	{-0x1.f5885ep-3f, -0x1.dd701ep-4f, -0x1.eccf4ap-1f},
	{0x1.99fd16p-1f, -0x1.787ceap-6f, -0x1.3274ap-1f},
	{-0x1.7b295ep-2f, 0x1.878316p-4f, -0x1.d9155ap-1f},
	{-0x1.529b6cp-2f, -0x1.4e6a76p-2f, -0x1.c55864p-1f},
	{-0x1.4e464ap-3f, -0x1.0e1ed6p-1f, -0x1.aad7fap-1f},
	{0x1.02d8c2p-3f, -0x1.40a958p-2f, -0x1.e1ec7p-1f},
	{0x1.65efeap-2f, -0x1.16c26ap-2f, -0x1.cb01cap-1f},
	{0x1.eb5a2p-3f, -0x1.5f8a0ap-4f, -0x1.ef1994p-1f},
	{0x1.9039acp-2f, 0x1.4df9bep-4f, -0x1.d56bcap-1f},
	{0x1.0564b6p-2f, 0x1.13254ep-2f, -0x1.db89b6p-1f},
	{0x1.2b828p-3f, 0x1.ebf7fp-2f, -0x1.bac062p-1f},
	{-0x1.4dd724p-2f, 0x1.e9f05ep-2f, -0x1.a1756cp-1f},
	{-0x1.e0f452p-2f, -0x1.cce0bap-4f, -0x1.c0535cp-1f},
	{0x1.a30a92p-1f, -0x1.08b978p-2f, -0x1.06bbbap-1f},
	{-0x1.e5b39ep-2f, 0x1.2b407p-2f, -0x1.a92e84p-1f},
	{0x1.8ed19ep-1f, 0x1.95579ap-2f, -0x1.f20b3ep-2f},
	{0x1.3f894p-1f, 0x1.93393ap-2f, -0x1.59889p-1f},
	{0x1.7b5568p-1f, 0x1.a173b8p-3f, -0x1.47a7ecp-1f},
	{0x1.ebbe02p-2f, 0x1.21ac58p-1f, -0x1.57312cp-1f},
	{0x1.861284p-2f, 0x1.b2b94ep-2f, -0x1.a48ba8p-1f},
	{-0x1.7ea812p-4f, 0x1.009354p-1f, -0x1.b87b9ap-1f},
	{-0x1.e4524p-3f, 0x1.2f4e88p-2f, -0x1.d9cc54p-1f},
	{-0x1.0d602p-3f, 0x1.80db28p-4f, -0x1.f94446p-1f},
	{-0x1.a5a9ecp-1f, 0x1.2ee02ap-2f, -0x1.ef9f44p-2f},
	{0x1.38dda4p-1f, -0x1.3fa4c6p-1f, -0x1.f2580cp-2f},
	{0x1.1ca7d6p-4f, -0x1.0a68b2p-1f, -0x1.b3c7b4p-1f},
	{0x1.cfeac4p-3f, -0x1.546b06p-1f, -0x1.6c6dc6p-1f},
	{0x1.e29e9p-2f, -0x1.234762p-1f, -0x1.5910e4p-1f},
	{0x1.8dbf48p-2f, -0x1.7c3936p-1f, -0x1.1753a4p-1f},
	{0x1.913ddap-1f, -0x1.ec443ap-2f, -0x1.92d384p-2f},
	{0x1.ecbee8p-1f, 0x1.15dd4cp-3f, -0x1.e1fea8p-3f},
	{0x1.c0d2a2p-1f, 0x1.60535cp-3f, -0x1.cc3116p-2f},
	{0x1.444daap-1f, 0x1.2df95ap-1f, -0x1.007b56p-1f},
	{0x1.754d1ep-3f, 0x1.99efd8p-1f, -0x1.24358ap-1f},
	{0x1.6a808cp-3f, 0x1.873c92p-1f, 0x1.3d9792p-1f},
	{-0x1.168944p-1f, 0x1.59dd1ap-1f, -0x1.fdaa92p-2f},
	{-0x1.5bccdp-1f, 0x1.25579ap-2f, -0x1.59edcp-1f},
	{-0x1.2e47bap-1f, 0x1.763f58p-4f, -0x1.9a967p-1f},
	{-0x1.a61284p-1f, -0x1.10a35p-3f, -0x1.19b26p-1f},
	{-0x1.6e7c8ep-1f, -0x1.56922ep-2f, -0x1.39d606p-1f},
	{0x1.64f00ep-3f, -0x1.c8f3aap-1f, 0x1.aa08cp-2f},
	{-0x1.5208e2p-4f, -0x1.ac9b62p-1f, -0x1.14dd94p-1f},
	{0x1.222186p-2f, -0x1.c301eap-1f, -0x1.844a2p-2f},
	{0x1.59ab2ap-1f, -0x1.b4ddb6p-2f, -0x1.34215cp-1f},
	{0x1.affc12p-1f, -0x1.0650c6p-1f, -0x1.47ffdep-3f},
	{0x1.f4613p-1f, -0x1.93af74p-4f, -0x1.800a7cp-3f},
	{0x1.b14d94p-1f, 0x1.0b9baap-1f, -0x1.a5abcp-4f},
	{0x1.5ab23ap-1f, 0x1.715182p-1f, -0x1.29fc6ep-3f},
	{0x1.48ab0cp-2f, 0x1.bde58ep-1f, -0x1.7d206cp-2f},
	{-0x1.6e8c04p-3f, 0x1.d2b474p-1f, -0x1.7b1f26p-2f},
	{-0x1.c9e6acp-2f, 0x1.a7455ap-1f, -0x1.5dab5cp-2f},
	{-0x1.680a3ap-1f, 0x1.fc3d68p-2f, -0x1.04a644p-1f},
	{-0x1.f45112p-1f, 0x1.045aa2p-4f, -0x1.9f138cp-3f},
	{-0x1.c19f8p-1f, -0x1.a6d938p-2f, 0x1.ee7ff6p-3f},
	{-0x1.abf20ap-1f, -0x1.6f27bcp-2f, -0x1.a9b49ap-2f},
	{-0x1.ff2778p-2f, -0x1.6309a6p-1f, -0x1.0a07f6p-1f},
	{-0x1.82a3cep-3f, -0x1.d8f628p-1f, -0x1.5538fp-2f},
	{0x1.89bc78p-3f, -0x1.f05016p-1f, -0x1.39218ap-3f},
	{0x1.08294ap-1f, -0x1.915c42p-1f, -0x1.61ae7p-2f},
	{0x1.cfd566p-1f, -0x1.342cc2p-2f, -0x1.310518p-2f},
	{0x1.fb7308p-1f, -0x1.059fb2p-3f, 0x1.2ffb04p-5f},
	{0x1.fd8256p-1f, 0x1.93250cp-4f, -0x1.1f3e8ap-8f},
	{0x1.852ed8p-1f, 0x1.4ae4d2p-1f, 0x1.13ef6cp-4f},
	{0x1.a44ae8p-3f, 0x1.eb4e12p-1f, -0x1.8a6d26p-3f},
	{-0x1.5e354p-5f, 0x1.f582bap-1f, -0x1.930728p-3f},
	{-0x1.c08788p-2f, 0x1.cc4028p-1f, 0x1.16441p-7f},
	{-0x1.a4dc66p-1f, 0x1.ec52e8p-2f, -0x1.389092p-2f},
	{-0x1.ccc1ecp-1f, 0x1.4eaf26p-4f, -0x1.b69dfap-2f},
	{-0x1.da6ce4p-1f, -0x1.282d7cp-3f, -0x1.636d22p-2f},
	{-0x1.965a9ap-1f, -0x1.1d96eap-1f, -0x1.f15592p-3f},
	{-0x1.b9b3dp-2f, -0x1.b21016p-1f, -0x1.3bf6ap-2f},
	{-0x1.67ec78p-8f, -0x1.ee147ap-1f, 0x1.0c7c52p-2f},
	{0x1.2d01e2p-1f, -0x1.9ba94cp-1f, -0x1.6c4c5ap-4f},
	{0x1.6623f2p-1f, -0x1.55dafp-1f, -0x1.04e11ep-2f},
	{0x1.c752bap-1f, 0x1.706e1ap-2f, -0x1.2110e4p-2f},
	{0x1.8fdb9p-1f, 0x1.938822p-3f, 0x1.2f72b4p-1f},
	{0x1.0a4d4cp-1f, 0x1.036da8p-1f, 0x1.600778p-1f},
	{0x1.9d96a6p-2f, 0x1.634edcp-1f, 0x1.312ec6p-1f},
	{-0x1.3d67bap-3f, 0x1.cc68aap-1f, 0x1.a2e87ep-2f},
	{-0x1.508e9cp-1f, 0x1.1307bp-1f, 0x1.0e9d3p-1f},
	{-0x1.7e0d46p-1f, 0x1.561bf4p-2f, 0x1.26d2ccp-1f},
	{-0x1.3ff9b6p-1f, -0x1.92967p-5f, 0x1.8ee82ap-1f},
	{0x1.45c6c2p-2f, -0x1.04d402p-2f, 0x1.d38cfcp-1f},
	{-0x1.1c9e88p-1f, 0x1.9f0564p-2f, 0x1.7395c4p-1f},
	{-0x1.96c00ep-1f, 0x1.972abep-4f, 0x1.32c51ap-1f},
	{-0x1.47dd66p-1f, -0x1.61014cp-1f, 0x1.5a9e6ep-2f},
	{-0x1.03821ap-3f, -0x1.77db4cp-1f, 0x1.5590cp-1f},
	{0x1.aff3aep-4f, -0x1.8fc73ep-1f, 0x1.3b497cp-1f},
	{0x1.a1c8eap-2f, -0x1.ec753ep-2f, 0x1.8d5714p-1f},
	{0x1.63e8dep-1f, -0x1.1719f8p-1f, 0x1.dfe5p-2f},
	{0x1.f24618p-1f, -0x1.a9435ap-8f, 0x1.d6da02p-3f},
	{0x1.e4cf4ap-1f, 0x1.452114p-2f, -0x1.a0253ap-5f},
	{0x1.208df4p-1f, 0x1.a6b69ep-1f, 0x1.bd5dc4p-6f},
	{0x1.4d977p-2f, 0x1.e40e7cp-1f, 0x1.c768ep-8f},
	{-0x1.5fe3bp-3f, 0x1.f85ea2p-1f, -0x1.0014f8p-7f},
	{-0x1.57440ap-1f, 0x1.7ad948p-1f, 0x1.c0aaeap-5f},
	{-0x1.a55dc4p-1f, 0x1.1c23fap-1f, 0x1.f0ef56p-4f},
	{-0x1.eeb0dap-1f, 0x1.e2be06p-4f, 0x1.d59ee8p-3f},
	{-0x1.e8546ap-1f, -0x1.2dc6e2p-2f, 0x1.e2e0ap-5f},
	{-0x1.ba90eep-1f, -0x1.01659p-1f, -0x1.482be8p-7f},
	{-0x1.0fabfcp-1f, -0x1.af1b6ap-1f, -0x1.8ecfa6p-4f},
	{-0x1.4d0aaap-3f, -0x1.f7d8aep-1f, 0x1.25fa66p-4f},
	{0x1.4d9b5ep-4f, -0x1.fdf528p-1f, 0x1.2a822p-5f},
	{0x1.7df19ep-1f, -0x1.54f91ap-1f, 0x1.8f81e8p-11f},
	{0x1.e2554cp-1f, -0x1.512be4p-2f, -0x1.069404p-4f},
	{0x1.e1209ep-1f, -0x1.1fd60ep-2f, 0x1.8ef4ep-3f},
	{0x1.8adc9p-1f, 0x1.19f16cp-1f, 0x1.470718p-2f},
	{0x1.485ec4p-1f, 0x1.761dp-1f, 0x1.df4666p-3f},
	{0x1.4a7936p-4f, 0x1.fe4e48p-1f, 0x1.43b70ep-7f},
	{-0x1.7ec56ep-5f, 0x1.f40a8ep-1f, 0x1.ad844ep-3f},
	{-0x1.0fe932p-1f, 0x1.a45a3ep-1f, 0x1.ad2ed8p-3f},
	{-0x1.6441dep-1f, 0x1.4fddecp-1f, 0x1.2b7414p-2f},
	{-0x1.f3c644p-1f, 0x1.bbd1eep-3f, -0x1.e8ab5p-7f},
	{-0x1.ec5ed4p-1f, -0x1.272d1ap-3f, 0x1.ddd3bap-3f},
	{-0x1.8b4e98p-1f, -0x1.3a2ffp-1f, 0x1.528848p-3f},
	{-0x1.cc63f2p-2f, -0x1.ac100ep-1f, 0x1.41f8e4p-2f},
	{-0x1.921ff2p-2f, -0x1.d4488cp-1f, 0x1.8a3a4cp-4f},
	{0x1.8ff69p-2f, -0x1.d6c4c6p-1f, 0x1.6fbd28p-5f},
	{0x1.2a413ep-1f, -0x1.99307ap-1f, 0x1.2f5d36p-3f},
	{0x1.bb9cd8p-1f, -0x1.f59146p-2f, 0x1.8cc144p-4f},
	{0x1.cf2606p-1f, 0x1.c8b22p-4f, 0x1.a55326p-2f},
	{0x1.e836p-1f, 0x1.dbcfd4p-3f, 0x1.88d196p-3f},
	{0x1.fd3f18p-2f, 0x1.8aa6bp-1f, 0x1.97bbb6p-2f},
	{0x1.8d727ap-3f, 0x1.e9a2c6p-1f, 0x1.bfb72p-3f},
	{0x1.b10668p-2f, 0x1.c3b9aep-1f, 0x1.a7853p-3f},
	{-0x1.7ec4a4p-2f, 0x1.b2fa5p-1f, 0x1.7d1b2ep-2f},
	{-0x1.11a998p-1f, 0x1.6d946cp-1f, 0x1.cf0d84p-2f},
	{-0x1.c37ed4p-1f, 0x1.e5b424p-3f, 0x1.a1615ep-2f},
	{-0x1.cf5558p-1f, -0x1.cd0354p-7f, 0x1.b37ef6p-2f},
	{-0x1.80ef78p-1f, -0x1.068ff4p-1f, 0x1.a867aep-2f},
	{-0x1.00850ap-1f, -0x1.65556p-1f, 0x1.060526p-1f},
	{-0x1.e1ab4cp-3f, -0x1.da1294p-1f, 0x1.2ea5f8p-2f},
	{0x1.d4f50ap-3f, -0x1.e86ad2p-1f, 0x1.8cf0fap-3f},
	{0x1.77d22p-1f, -0x1.45115ap-1f, 0x1.edb1eap-3f},
	{0x1.d3d76ep-1f, -0x1.031594p-4f, -0x1.9af294p-2f},
	{0x1.cfbc8p-1f, -0x1.4ab9b2p-3f, 0x1.9147aep-2f},
	{0x1.b7c5acp-1f, 0x1.5eaa2ap-2f, 0x1.85e31p-2f},
	{0x1.3fbca2p-1f, 0x1.3714dcp-1f, 0x1.f68e3ep-2f},
	{0x1.2834d2p-2f, 0x1.b7077cp-1f, 0x1.b3b85ep-2f},
	{0x1.1e96c4p-4f, 0x1.cde918p-1f, 0x1.b3e31ap-2f},
	{-0x1.250c5ep-2f, 0x1.e1a36ep-1f, 0x1.7512ecp-3f},
	{-0x1.25e508p-1f, 0x1.9c388ep-1f, -0x1.31c8eap-3f},
	{0x1.c7b678p-4f, 0x1.9871e6p-4f, -0x1.fa40dap-1f},
	{-0x1.38b8f2p-2f, -0x1.e371dap-1f, -0x1.f8769ep-4f},
	{-0x1.33cc08p-1f, -0x1.94434ep-1f, 0x1.f879c4p-4f},
	{-0x1.299ed8p-2f, -0x1.9fd0dp-1f, 0x1.0307dp-1f},
	{-0x1.09e98ep-4f, -0x1.c11b82p-1f, 0x1.e7342ep-2f},
	{0x1.a219a8p-2f, -0x1.b9746p-1f, 0x1.32fbe4p-2f},
	{0x1.21d778p-1f, -0x1.737d64p-1f, 0x1.90a782p-2f},
	{0x1.adc11ep-1f, -0x1.b5a4fp-2f, 0x1.57ee0cp-2f},
	{0x1.a346dcp-1f, -0x1.525edep-5f, 0x1.2517e8p-1f},
	{0x1.708788p-1f, 0x1.a8f4fap-2f, 0x1.1ced2cp-1f},
	{0x1.c373f4p-1f, 0x1.cd1394p-2f, 0x1.2011d4p-3f},
	{0x1.9b777ep-2f, -0x1.cbe37ep-1f, -0x1.6cdaf4p-3f},
	{-0x1.ba8826p-5f, 0x1.952b0ap-1f, 0x1.37cc3ap-1f},
	{-0x1.2cd318p-2f, 0x1.872a38p-1f, 0x1.262046p-1f},
	{-0x1.cd9dfep-2f, 0x1.387f66p-1f, 0x1.4d7dep-1f},
	{-0x1.46c4e8p-1f, 0x1.7e596cp-3f, 0x1.7e6624p-1f},
	{-0x1.bee8d2p-1f, -0x1.074c4cp-2f, 0x1.a8a936p-2f},
	{-0x1.2cacf4p-1f, -0x1.0b1d92p-1f, 0x1.3cd706p-1f},
	{-0x1.6a2552p-2f, -0x1.48b0dp-1f, 0x1.5c4f1ap-1f},
	{0x1.553048p-5f, -0x1.38f8c6p-1f, 0x1.94a538p-1f},
	{0x1.64b3c4p-2f, -0x1.8ef112p-1f, 0x1.0acbeap-1f},
	{0x1.ff25a2p-2f, -0x1.3eb096p-1f, 0x1.34a59cp-1f},
	{0x1.947d5ep-1f, -0x1.371f7ap-2f, 0x1.10a3d8p-1f},
	{0x1.51fafcp-1f, 0x1.f18656p-5f, 0x1.7f55dep-1f},
	{0x1.35b834p-1f, 0x1.2d388ap-2f, 0x1.7adc0ap-1f},
	{0x1.8af428p-2f, 0x1.847348p-2f, 0x1.ae9bcp-1f},
	{0x1.eae42ap-3f, 0x1.a9bae4p-3f, 0x1.e58bc6p-1f},
	{0x1.9da166p-7f, 0x1.08bc9cp-2f, 0x1.ee8d1p-1f},
	{-0x1.9be1a8p-4f, 0x1.d41e58p-2f, 0x1.c472cp-1f},
	{0x1.80c0fp-5f, 0x1.41d64ap-1f, 0x1.8d79bp-1f},
	{-0x1.b8b86cp-2f, -0x1.c8184p-2f, 0x1.91f83cp-1f},
	{-0x1.bcb6c8p-2f, -0x1.91dffcp-3f, 0x1.c21e82p-1f},
	{-0x1.06cbdap-2f, -0x1.58f3aap-2f, 0x1.cfd264p-1f},
	{-0x1.0d0cc4p-3f, -0x1.45729cp-3f, 0x1.f4ffcap-1f},
	{0x1.a3582ap-4f, -0x1.ab8e08p-3f, 0x1.f1f794p-1f},
	{0x1.90c458p-3f, -0x1.ccee9ep-2f, 0x1.be1588p-1f},
	{0x1.412ff4p-1f, -0x1.b14db6p-2f, 0x1.4ebb12p-1f},
	{0x1.5ff802p-1f, -0x1.5f66e8p-3f, 0x1.694f26p-1f},
	{0x1.1a8ac6p-2f, -0x1.5c3deep-6f, 0x1.ec011ep-1f},
	{0x1.d6644ep-2f, 0x1.427d88p-3f, 0x1.bf9442p-1f},
	{0x1.243e96p-2f, 0x1.2a9718p-1f, 0x1.856798p-1f},
	{-0x1.9fd546p-1f, 0x1.d759acp-2f, 0x1.6f1066p-2f},
	{-0x1.833616p-3f, 0x1.484e62p-1f, 0x1.7cc5fcp-1f},
	{-0x1.5b020cp-2f, 0x1.e7ea6p-2f, 0x1.9f5c6cp-1f},
	{-0x1.d78c86p-1f, 0x1.6384bap-2f, 0x1.69efd8p-3f},
	{0x1.4cea28p-5f, 0x1.90d5a6p-6f, 0x1.ff6c6ap-1f},
	{-0x1.7a6f82p-1f, -0x1.6a3ca8p-2f, 0x1.257928p-1f},
	{-0x1.34ff86p-1f, -0x1.257e68p-2f, 0x1.7cf56ep-1f},
	{-0x1.82689p-3f, -0x1.18181ep-1f, 0x1.a1904cp-1f},
	{-0x1.aab8a6p-6f, -0x1.975e2p-2f, 0x1.d58d58p-1f},
	{0x1.125398p-2f, -0x1.4c4f1ap-1f, 0x1.6c8e48p-1f},
	{0x1.09578ap-1f, -0x1.23ba78p-2f, 0x1.9cdeap-1f},
	{0x1.f94b38p-2f, -0x1.1084e8p-4f, 0x1.bc04eap-1f},
	{-0x1.501084p-2f, 0x1.1f3beap-3f, 0x1.de47fep-1f},
	{-0x1.501084p-2f, 0x1.1f3beap-3f, 0x1.de47fep-1f},
	{-0x1.501084p-2f, 0x1.1f3beap-3f, 0x1.de47fep-1f},
	{-0x1.501084p-2f, 0x1.1f3beap-3f, 0x1.de47fep-1f},
	{-0x1.501084p-2f, 0x1.1f3beap-3f, 0x1.de47fep-1f},
};

} // namespace

// 0x8469E0: mode 0 has no table (its voxels carry no normal byte).
Vector3D<float> const * const NormalTables[5] = {nullptr, Normals1, Normals2, Normals3, Normals4};
int const NormalCounts[5] = {0, 16, 36, 64, 245};

// Entries 16 to 31 are never read (DrawSection's index is at most 15).
SpanDrawer const SpanDrawers[32] = {
	Spans, SpansReversed, DepthSpans, DepthSpansReversed,
	ShadedSpans, ShadedSpansReversed, DepthShadedSpans, DepthShadedSpansReversed,
	ColorSpans, ColorSpansReversed, DepthColorSpans, DepthColorSpansReversed,
	ColorSpans, ColorSpansReversed, DepthColorSpans, DepthColorSpansReversed,
	SplitSpans, SplitSpansReversed, DepthSpans, DepthSpansReversed,
	SplitShadedSpans, SplitShadedSpansReversed, DepthShadedSpans, DepthShadedSpansReversed,
	SplitColorSpans, SplitColorSpansReversed, DepthColorSpans, DepthColorSpansReversed,
	SplitColorSpans, SplitColorSpansReversed, DepthColorSpans, DepthColorSpansReversed,
};

namespace {

// 32-bit sums and differences that wrap as the executable's do.
int Plus(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) + static_cast<unsigned>(b));
}

int Minus(int a, int b)
{
	return static_cast<int>(static_cast<unsigned>(a) - static_cast<unsigned>(b));
}

// The x87 compare after fcomp and `test ah, 1`: below, or unordered.
bool Below(float a, float b)
{
	return !(a >= b);
}

// After `test ah, 0x41` / jne: strictly above, not unordered.
bool Above(float a, float b)
{
	return a > b;
}

// The normals mode's count; a mode past the four tables reads the words
// after them in the executable (here: none).
int CountOf(int normalsMode)
{
	return normalsMode >= 0 && normalsMode < 5 ? NormalCounts[normalsMode] : 0;
}

// A column table entry: four bytes, little-endian, at `index` (the
// executable reads them as an int array).
int TableEntry(unsigned char const * table, int index)
{
	int value;
	std::memcpy(&value, table + static_cast<std::ptrdiff_t>(index) * 4, sizeof value);
	return value;
}

// The byte `offset` past the end of Remap (0xB43178 on): the globals after
// the table in the executable, as far as they are laid out here. They are
// RemapUnknown, RemapLast, UseBuffer and UseShades (0xB43178), then
// VoxelRampQuaternion (0xB43188), then VoxelFacingLight (0xB432D8 to
// 0xB43ED8), so shades 32 to 44 and the first 0x60 colors of 45.
// Modelling: past 0xB43ED8 the host does not lay out the executable's
// globals (start-up doubles, the slope matrices and on, to 0xB50F78 for
// shade 255), so those bytes are 0 here.
unsigned char PastRemap(unsigned offset)
{
	static_assert(sizeof(Quaternion) == 16 && sizeof(Vector3D<float>) == 12, "the executable's sizes");
	int const header[4] = {RemapUnknown, RemapLast, UseBuffer, UseShades}; // 0xB43178
	struct Span
	{
		void const * Data;
		unsigned Bytes;
	};
	Span const spans[] = {
		{header, sizeof header},
		{VoxelRampQuaternion, sizeof VoxelRampQuaternion}, // 0xB43188
		{VoxelFacingLight, sizeof VoxelFacingLight},       // 0xB432D8
	};
	for (Span const & span : spans) {
		if (offset < span.Bytes) {
			return static_cast<unsigned char const *>(span.Data)[offset];
		}
		offset -= span.Bytes;
	}
	return 0;
}

// Remap[shade][color]. A shade past the 32 levels (DoubleShades reaches 32
// when the light, the view and a normal line up; a scaled matrix, as a
// building's VoxelBarrelScale gives, reaches more, the byte wrapping past
// 255) reads the globals after the table in the executable.
unsigned char Remapped(unsigned shade, unsigned char color)
{
	if (shade < 32) {
		return Remap[shade][color];
	}
	if constexpr (Fixes::Enabled) {
		// FIX VoxelShadeBound: the executable reads a shade past the 32
		// levels from the globals after the shade table (a color from
		// whatever bytes are there); this draws color 0.
		return 0;
	}
	return PastRemap((shade - 32) * 256 + color);
}

// (A + 128 - center) * 256, the 8.8 buffer position of a corner's axis.
unsigned short Position(float corner, float center)
{
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(FPU::Chop_Add(corner, 128.0f), center), 256.0f)));
}

// (to - from) / size * 256, one step of `size` along an edge.
unsigned short Stride(float to, float from, double size)
{
	return static_cast<unsigned short>(
		FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Divide(FPU::Chop_Subtract(to, from), size), 256.0f)));
}

// Clears the original's rectangle of a buffer: rows y to y + height, each
// width + 1 bytes (a 32-bit count) from row * 256 + x, unbounded as the
// executable's rep stos is. A rectangle not inside the 64 KB writes before
// or after it into the globals there: Begin clears the depths by
// DirtyRect, inside the buffer or not, and a UseBuffer type's voxel drawn
// more than about 246 pixels wide or tall leaves one that is not. A width
// below -1 makes the count wrap to four billion (a fault).
void ClearRows(unsigned char * buffer, int x, int y, int width, int height)
{
	int const bottom = Plus(y, height);
	if (y > bottom) {
		return;
	}
	if constexpr (!Fixes::Enabled) {
		std::size_t const bytes = static_cast<unsigned>(width) + 1u;
		unsigned rows = static_cast<unsigned>(bottom) - static_cast<unsigned>(y) + 1u;
		unsigned char * at = buffer + x + static_cast<std::ptrdiff_t>(y) * 256;
		do {
			std::memset(at, 0, bytes);
			at += 256;
		} while (--rows != 0);
		return;
	}
	// FIX VoxelClearRowsBound: the executable clears the rows unbounded (a
	// rectangle not inside the buffer writes the globals before and after
	// it, a width below -1 four billion bytes); this cuts the writes to
	// the buffer.
	long long const count = (static_cast<unsigned>(width) + 1ull) & 0xFFFFFFFFull;
	if (count == 0) {
		return;
	}
	auto clear = [buffer](long long from, long long to) {
		from = from < 0 ? 0 : from;
		to = to > 0x10000 ? 0x10000 : to;
		if (from < to) {
			std::memset(buffer + from, 0, static_cast<std::size_t>(to - from));
		}
	};
	// Only rows starting before the buffer's end, or ending after its start.
	long long first = y;
	long long const lowest = (-static_cast<long long>(x) - count) / 256 - 1;
	first = first < lowest ? lowest : first;
	long long last = bottom;
	long long const highest = (0x10000 - static_cast<long long>(x)) / 256 + 1;
	last = last > highest ? highest : last;
	if (first > last) {
		return;
	}
	if (count >= 256) {
		// Rows this long meet: one run.
		clear(first * 256 + x, last * 256 + x + count);
		return;
	}
	for (long long row = first; row <= last; ++row) {
		clear(row * 256 + x, row * 256 + x + count);
	}
}

enum class Voxels { Plain, Shaded, Color };

// The hand-written drawers' step table: `count` entries of (i * StepU,
// i * StepV), V in the high word. The executable counts down a 32-bit
// register from `count`, so a count of 0 would write four billion entries;
// the whole table is written instead.
void FillPackedSteps(SpanParams const * params, unsigned count)
{
	if (count == 0) {
		count = 256;
	}
	unsigned u = 0;
	unsigned v = 0;
	for (unsigned i = 0; i < count; ++i) {
		Steps[i] = (u & 0xFFFF) | (v & 0xFFFF) << 16;
		u += static_cast<unsigned>(static_cast<short>(params->StepU));
		v += static_cast<unsigned>(static_cast<short>(params->StepV));
	}
}

// One column of the hand-written drawers: U and V moved as one word from
// (params->U, params->V), one pixel a voxel at the high bytes of U and V,
// `left` counted in eight bits as the executable does. The spans are
// trusted, as they are in the executable.
template <Voxels kind, bool reversed>
void PackedColumn(SpanParams const * params, unsigned char const * data, std::ptrdiff_t at)
{
	unsigned position = params->U | static_cast<unsigned>(params->V) << 16;
	unsigned const step = params->StepU | static_cast<unsigned>(params->StepV) << 16;
	unsigned char left = params->SizeZ;
	auto plot = [&position, step, &left](unsigned char color) {
		unsigned const pixel = (position >> 16 & 0xFF00) | (position >> 8 & 0xFF);
		--left;
		position += step;
		Pixels[pixel] = color;
	};
	while (left != 0) {
		if constexpr (!reversed) {
			unsigned char const skip = data[at++];
			left = static_cast<unsigned char>(left - skip);
			position += Steps[skip];
			for (unsigned char n = data[at++]; n != 0; --n) {
				if constexpr (kind == Voxels::Plain) {
					plot(data[at]);
					at += 2;
				} else if constexpr (kind == Voxels::Shaded) {
					plot(Remapped(Shades[data[at + 1]], data[at]));
					at += 2;
				} else {
					plot(data[at]);
					at += 1;
				}
			}
			++at;
		} else {
			for (unsigned char n = data[at--]; n != 0; --n) {
				if constexpr (kind == Voxels::Plain) {
					plot(data[at - 1]);
					at -= 2;
				} else if constexpr (kind == Voxels::Shaded) {
					plot(Remapped(Shades[data[at]], data[at - 1]));
					at -= 2;
				} else {
					plot(data[at]);
					at -= 1;
				}
			}
			--at;
			unsigned char const skip = data[at--];
			left = static_cast<unsigned char>(left - skip);
			position += Steps[skip];
		}
	}
}

// The hand-written drawers' walk over the columns: each column's start
// written to params->U / V, a column drawn when its table entry is not
// negative, U and V moved as one word. Their row and column counters are
// eight bits counted down, so a section 0 columns wide or deep would run
// 256 times over its tables; nothing is drawn then.
template <Voxels kind, bool reversed>
void PackedSpans(SpanParams * params)
{
	unsigned const count = kind == Voxels::Color ? static_cast<unsigned char>(255 - params->SizeZ) : params->SizeZ;
	FillPackedSteps(params, count);
	if (params->SizeX == 0 || params->SizeY == 0) {
		return;
	}
	unsigned char const * const table = reversed ? params->Ends : params->Starts;
	unsigned position = params->U | static_cast<unsigned>(params->V) << 16;
	unsigned const column = params->ColumnU | static_cast<unsigned>(params->ColumnV) << 16;
	unsigned const row = params->RowU | static_cast<unsigned>(params->RowV) << 16;
	for (unsigned rows = params->SizeY; rows != 0; --rows) {
		int const rowIndex = params->Index;
		unsigned const rowPosition = position;
		for (unsigned columns = params->SizeX; columns != 0; --columns) {
			params->U = static_cast<unsigned short>(position);
			params->V = static_cast<unsigned short>(position >> 16);
			int const offset = TableEntry(table, params->Index);
			if (offset >= 0) {
				PackedColumn<kind, reversed>(params, params->Data, offset);
			}
			position += column;
			params->Index += params->ColumnStep;
		}
		position = rowPosition + row;
		params->Index = rowIndex + params->RowStep;
	}
}

// A depth-tested pixel pair: drawn where the depth's high byte is above
// the buffer's. The executable writes the second pixel and depth at 0xFFFF
// into what follows the buffers (Shadows[0] and Min.X); dropped here.
void DepthPlot(unsigned short u, unsigned short v, unsigned short z, unsigned char color)
{
	unsigned const pixel = (u >> 8) | (v & 0xFF00);
	unsigned char const depth = static_cast<unsigned char>(z >> 8);
	if (depth > Depths[pixel]) {
		Depths[pixel] = depth;
		Pixels[pixel] = color;
		if (pixel + 1 < 0x10000) {
			Pixels[pixel + 1] = color;
			Depths[pixel + 1] = depth;
		}
	}
}

// One column of the depth-testing drawers: U, V and Z apart in 16 bits,
// `left` a full int (the spans are trusted, as in the executable).
template <Voxels kind, bool reversed>
void DepthColumn(SpanParams const * params, unsigned char const * data, std::ptrdiff_t at, unsigned short & u,
	unsigned short & v, unsigned short & z)
{
	int left = params->SizeZ;
	if (left == 0) {
		return;
	}
	auto skipped = [params, &u, &v, &z, &left](unsigned char skip) {
		z = static_cast<unsigned short>(z + static_cast<unsigned short>(skip * params->StepZ));
		u = static_cast<unsigned short>(u + (Steps[skip] & 0xFFFF));
		v = static_cast<unsigned short>(v + (Steps[skip] >> 16));
		left -= skip;
	};
	auto plot = [params, &u, &v, &z](unsigned char color) {
		DepthPlot(u, v, z, color);
		u = static_cast<unsigned short>(u + params->StepU);
		v = static_cast<unsigned short>(v + params->StepV);
		z = static_cast<unsigned short>(z + params->StepZ);
	};
	do {
		if constexpr (!reversed) {
			skipped(data[at++]);
			unsigned n = data[at++];
			if (n != 0) {
				left -= static_cast<int>(n);
				do {
					if constexpr (kind == Voxels::Plain) {
						plot(data[at]);
						at += 2;
					} else if constexpr (kind == Voxels::Shaded) {
						plot(Remapped(Shades[data[at + 1]], data[at]));
						at += 2;
					} else {
						plot(data[at]);
						at += 1;
					}
				} while (--n != 0);
			}
			++at;
		} else {
			unsigned n = data[at--];
			if (n != 0) {
				left -= static_cast<int>(n);
				do {
					if constexpr (kind == Voxels::Plain) {
						plot(data[at - 1]);
						at -= 2;
					} else if constexpr (kind == Voxels::Shaded) {
						plot(Remapped(Shades[data[at]], data[at - 1]));
						at -= 2;
					} else {
						plot(data[at]);
						at -= 1;
					}
				} while (--n != 0);
			}
			unsigned char const skip = data[at - 1];
			at -= 2;
			skipped(skip);
		}
	} while (left != 0);
}

// The depth-testing drawers' walk: Steps filled for the section's height,
// a column drawn when its table entry is not -1, each column and row
// started again from the saved U, V and Z.
template <Voxels kind, bool reversed>
void DepthSpansOf(SpanParams * params)
{
	Steps[0] = 0;
	for (unsigned i = 1; i < params->SizeZ; ++i) {
		unsigned const u = (Steps[i - 1] + params->StepU) & 0xFFFF;
		unsigned const v = ((Steps[i - 1] >> 16) + params->StepV) & 0xFFFF;
		Steps[i] = u | v << 16;
	}
	unsigned char const * const table = reversed ? params->Ends : params->Starts;
	unsigned short u = params->U;
	unsigned short v = params->V;
	unsigned short z = params->Z;
	for (unsigned row = 0; row < params->SizeY; ++row) {
		unsigned short const rowU = u;
		unsigned short const rowV = v;
		unsigned short const rowZ = z;
		int const rowIndex = params->Index;
		for (unsigned column = 0; column < params->SizeX; ++column) {
			unsigned short const columnU = u;
			unsigned short const columnV = v;
			unsigned short const columnZ = z;
			int const offset = TableEntry(table, params->Index);
			if (offset != -1) {
				DepthColumn<kind, reversed>(params, params->Data, offset, u, v, z);
			}
			u = static_cast<unsigned short>(columnU + params->ColumnU);
			v = static_cast<unsigned short>(columnV + params->ColumnV);
			z = static_cast<unsigned short>(columnZ + params->ColumnZ);
			params->Index += params->ColumnStep;
		}
		u = static_cast<unsigned short>(rowU + params->RowU);
		v = static_cast<unsigned short>(rowV + params->RowV);
		z = static_cast<unsigned short>(rowZ + params->RowZ);
		params->Index = rowIndex + params->RowStep;
	}
}

// One voxel of the Split drawers, written with no depth test at pixel
// (V & 0xFF00) | U >> 8. The shaded ones also write the pixel after it
// (0xB2FF79 + index); the color ones the pixel at ((V & 0xFF00) + 1) | U
// >> 8, its index | 1 (the same pixel twice when U's high byte is odd).
// Modelling: the shaded drawers' second pixel at index 0xFFFF is the byte
// after Pixels in the executable (Shadows[0]'s first, as DepthPlot's);
// dropped here.
template <Voxels kind>
void SplitPlot(unsigned short u, unsigned short v, unsigned char color)
{
	unsigned const high = u >> 8;
	unsigned const pixel = (v & 0xFF00u) | high;
	Pixels[pixel] = color;
	if constexpr (kind == Voxels::Shaded) {
		if (pixel + 1 < 0x10000) {
			Pixels[pixel + 1] = color;
		}
	} else if constexpr (kind == Voxels::Color) {
		Pixels[((v & 0xFF00u) + 1) | high] = color;
	}
}

// One column of the Split drawers: U and V apart in 16 bits (the
// executable adds the words into 32-bit registers and reads only their
// low words), `left` a full int, the spans trusted as in the executable.
// The same walk as DepthColumn's without Z.
template <Voxels kind, bool reversed>
void SplitColumn(SpanParams const * params, unsigned char const * data, std::ptrdiff_t at, unsigned short & u,
	unsigned short & v)
{
	int left = params->SizeZ;
	if (left == 0) {
		return;
	}
	auto skipped = [&u, &v, &left](unsigned char skip) {
		u = static_cast<unsigned short>(u + (Steps[skip] & 0xFFFF));
		v = static_cast<unsigned short>(v + (Steps[skip] >> 16));
		left -= skip;
	};
	auto plot = [params, &u, &v](unsigned char color) {
		SplitPlot<kind>(u, v, color);
		u = static_cast<unsigned short>(u + params->StepU);
		v = static_cast<unsigned short>(v + params->StepV);
	};
	do {
		if constexpr (!reversed) {
			skipped(data[at++]);
			unsigned n = data[at++];
			if (n != 0) {
				left -= static_cast<int>(n);
				do {
					if constexpr (kind == Voxels::Plain) {
						plot(data[at]);
						at += 2;
					} else if constexpr (kind == Voxels::Shaded) {
						plot(Remapped(Shades[data[at + 1]], data[at]));
						at += 2;
					} else {
						plot(data[at]);
						at += 1;
					}
				} while (--n != 0);
			}
			++at;
		} else {
			unsigned n = data[at--];
			if (n != 0) {
				left -= static_cast<int>(n);
				do {
					if constexpr (kind == Voxels::Plain) {
						plot(data[at - 1]);
						at -= 2;
					} else if constexpr (kind == Voxels::Shaded) {
						plot(Remapped(Shades[data[at]], data[at - 1]));
						at -= 2;
					} else {
						plot(data[at]);
						at -= 1;
					}
				} while (--n != 0);
			}
			unsigned char const skip = data[at - 1];
			at -= 2;
			skipped(skip);
		}
	} while (left != 0);
}

// The Split drawers' walk: Steps[0] zeroed (two words) and entries 1 to
// SizeZ - 1 filled, each the last plus (StepU, StepV) in 16 bits (the
// entries past them keep what the last drawer left); then per row and
// column the table entry (Ends when reversed) at Index, the column drawn
// when it is not -1, U and V started again from the column's and row's
// saved values plus (ColumnU, ColumnV) or (RowU, RowV), Index moved by
// ColumnStep and set to the row's plus RowStep. The counters are full
// ints against SizeX and SizeY (nothing drawn when either is 0).
template <Voxels kind, bool reversed>
void SplitSpansOf(SpanParams * params)
{
	Steps[0] = 0;
	for (unsigned i = 1; i < params->SizeZ; ++i) {
		unsigned const u = (Steps[i - 1] + params->StepU) & 0xFFFF;
		unsigned const v = ((Steps[i - 1] >> 16) + params->StepV) & 0xFFFF;
		Steps[i] = u | v << 16;
	}
	unsigned char const * const table = reversed ? params->Ends : params->Starts;
	unsigned short u = params->U;
	unsigned short v = params->V;
	for (unsigned row = 0; row < params->SizeY; ++row) {
		unsigned short const rowU = u;
		unsigned short const rowV = v;
		int const rowIndex = params->Index;
		for (unsigned column = 0; column < params->SizeX; ++column) {
			unsigned short const columnU = u;
			unsigned short const columnV = v;
			int const offset = TableEntry(table, params->Index);
			if (offset != -1) {
				SplitColumn<kind, reversed>(params, params->Data, offset, u, v);
			}
			u = static_cast<unsigned short>(columnU + params->ColumnU);
			v = static_cast<unsigned short>(columnV + params->ColumnV);
			params->Index = Plus(params->Index, params->ColumnStep);
		}
		u = static_cast<unsigned short>(rowU + params->RowU);
		v = static_cast<unsigned short>(rowV + params->RowV);
		params->Index = Plus(rowIndex, params->RowStep);
	}
}

// The draw shared by Draw and DrawInto: the center of the extent, the
// shadows, the sections sorted by Max.Z into `order` and drawn (nearest
// last when depth-testing), then the area drawn.
DrawnArea DrawAll(SectionEntry ** order)
{
	Vector3D<float> center;
	center.X = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Add(Min.X, Max.X), 0.5f));
	center.Y = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Add(Min.Y, Max.Y), 0.5f));
	center.Z = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Add(Min.Z, Max.Z), 0.5f));
	for (int i = 0; i < ShadowCount; ++i) {
		DrawShadow(Shadows[i].Voxel, &Shadows[i], &center);
	}
	int const count = SectionCount;
	for (int i = 0; i < count; ++i) {
		order[i] = &Sections[i];
	}
	for (int i = 0; i < count - 1; ++i) {
		for (int j = i + 1; j < count; ++j) {
			if (Above(order[i]->Max.Z, order[j]->Max.Z)) {
				SectionEntry * const swap = order[i];
				order[i] = order[j];
				order[j] = swap;
			}
		}
	}
	if (UseBuffer != 0) {
		for (int i = count - 1; i >= 0; --i) {
			DrawSection(order[i]->Voxel, order[i], &center);
		}
	} else {
		for (int i = 0; i < SectionCount; ++i) {
			DrawSection(order[i]->Voxel, order[i], &center);
		}
	}
	int const width = FPU::Ftol(FPU::Chop_Subtract(Max.X, Min.X));
	int const height = FPU::Ftol(FPU::Chop_Subtract(Max.Y, Min.Y));
	DrawnArea area;
	area.Rect.X = Minus(124, width / 2);
	area.Rect.Y = Minus(124, height / 2);
	area.Rect.Width = Plus(width, 8);
	area.Rect.Height = Plus(height, 8);
	DirtyRect = area.Rect;
	area.Offset.X = Minus(FPU::Ftol(center.X), area.Rect.Width / 2);
	area.Offset.Y = Minus(FPU::Ftol(center.Y), area.Rect.Height / 2);
	return area;
}

} // namespace

// gamemd 0x753C70 VoxelDraw::GetSurface() (?)
BSurface * GetSurface()
{
	return &BSurface::VoxelSurface;
}

unsigned char IdentityRemap[256]; // 0xB1D4E0 (.bss)

// gamemd 0x753BD0 VoxelDraw::BuildIdentityRemap() (?)
void BuildIdentityRemap()
{
	for (int i = 0; i < 0x100; ++i) {
		IdentityRemap[i] = static_cast<unsigned char>(i);
	}
}

// gamemd 0x753C60 VoxelDraw::GetPixels() (?)
unsigned char * GetPixels()
{
	return Pixels; // 0xB2FF78
}

// gamemd 0x754720 VoxelDraw::ClearAllPixels() (?)
void ClearAllPixels()
{
	std::memset(Pixels, 0, sizeof Pixels); // rep stosd, 0x4000 words
}

// gamemd 0x754740 VoxelDraw::ClearPixels(int, int, int, int) (?)
void ClearPixels(int x, int y, int width, int height)
{
	if (x < 0 || y < 0 || Plus(x, width) > 255 || Plus(y, height) > 255) {
		std::memset(Pixels, 0, sizeof Pixels);
		return;
	}
	ClearRows(Pixels, x, y, Plus(width, -1), height); // `width` bytes a row
}

// gamemd 0x7547C0 VoxelDraw::ClearPixelsIn(RectangleStruct const *) (?)
void ClearPixelsIn(RectangleStruct const * rect)
{
	int const x = rect->X;
	int const y = rect->Y;
	if (x < 0 || y < 0 || Plus(x, rect->Width) > 255 || Plus(y, rect->Height) > 255) {
		std::memset(Pixels, 0, sizeof Pixels);
		return;
	}
	ClearRows(Pixels, x, y, rect->Width, rect->Height);
}

// gamemd 0x754840 VoxelDraw::ClearAllDepths() (?)
void ClearAllDepths()
{
	std::memset(Depths, 0, sizeof Depths); // rep stosd, 0x4000 words
}

// gamemd 0x754860 VoxelDraw::ClearDepths(int, int, int, int) (?)
void ClearDepths(int x, int y, int width, int height)
{
	ClearRows(Depths, x, y, Plus(width, -1), height);
}

// gamemd 0x7548B0 VoxelDraw::ClearDepthsIn(RectangleStruct const *) (?)
void ClearDepthsIn(RectangleStruct const * rect)
{
	ClearRows(Depths, rect->X, rect->Y, rect->Width, rect->Height);
}

// gamemd 0x753E00 VoxelDraw::Begin() (?)
void Begin()
{
	SectionCount = 0;
	ShadowCount = 0;
	if (ClearAll != 0) {
		ClearAll = 0;
		std::memset(Pixels, 0, sizeof Pixels);
		std::memset(Depths, 0, sizeof Depths);
	} else {
		int const x = DirtyRect.X;
		int const y = DirtyRect.Y;
		if (x < 0 || y < 0 || Plus(x, DirtyRect.Width) > 255 || Plus(y, DirtyRect.Height) > 255) {
			std::memset(Pixels, 0, sizeof Pixels);
		} else {
			ClearRows(Pixels, x, y, DirtyRect.Width, DirtyRect.Height);
		}
		// The depths by the same rectangle, inside the buffer or not (see
		// ClearRows: past it as the executable writes, cut to it under
		// Fixes).
		if (UseBuffer != 0) {
			ClearRows(Depths, x, y, DirtyRect.Width, DirtyRect.Height);
		}
	}
	Min = Vector3D<float>{10000.0f, 10000.0f, 10000.0f};
	Max = Vector3D<float>{-10000.0f, -10000.0f, -10000.0f};
}

// gamemd 0x753F90 VoxelDraw::AddShadow(VoxLib *, int, int, Matrix3D const *, Matrix3D const *, Vector3D<float> const *, Surface *, int, int) (?)
void AddShadow(VoxLib * voxel, int headerIndex, int offset, Matrix3D const * view, Matrix3D const * matrix,
	Vector3D<float> const * shift, Surface * ground, int x, int y)
{
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(headerIndex, offset);
	if (ShadowCount >= MaxEntries) {
		return;
	}
	ShadowEntry & entry = Shadows[ShadowCount];
	entry.Voxel = voxel;
	entry.HeaderIndex = headerIndex;
	entry.TailerOffset = offset;
	entry.Ground = ground;
	entry.X = x;
	entry.Y = y;
	for (int i = 0; i < 4; ++i) {
		Vector3D<float> flat;
		Matrix3D_MatrixApply(&flat, matrix, &tailer->Bounds[i]);
		flat.Z = 0.0f;
		Vector3D<float> turned;
		Matrix3D_MatrixApply(&turned, view, &flat);
		Vector3D<float> & corner = entry.Corners[i];
		corner.X = FPU::Chop_To_Float(FPU::Chop_Add(shift->X, turned.X));
		corner.Y = FPU::Chop_To_Float(FPU::Chop_Add(turned.Y, shift->Y));
		corner.Z = FPU::Chop_To_Float(FPU::Chop_Add(shift->Z, turned.Z));
		corner.Y = -corner.Y;
		if (Below(corner.X, Min.X)) {
			Min.X = corner.X;
		}
		if (Below(corner.Y, Min.Y)) {
			Min.Y = corner.Y;
		}
		if (Above(corner.X, Max.X)) {
			Max.X = corner.X;
		}
		if (Above(corner.Y, Max.Y)) {
			Max.Y = corner.Y;
		}
	}
	++ShadowCount;
}

// gamemd 0x7540F0 VoxelDraw::AddSection(VoxLib *, int, int, Matrix3D const *) (?)
void AddSection(VoxLib * voxel, int headerIndex, int offset, Matrix3D const * matrix)
{
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(headerIndex, offset);
	if (SectionCount >= MaxEntries) {
		return;
	}
	SectionEntry & entry = Sections[SectionCount];
	entry.Voxel = voxel;
	entry.HeaderIndex = headerIndex;
	entry.TailerOffset = offset;
	entry.Min = Vector3D<float>{10000.0f, 10000.0f, 10000.0f};
	entry.Max = Vector3D<float>{-10000.0f, -10000.0f, -10000.0f};
	// NearCorner keeps the slot's last value when no corner is below
	// 10000 in Z.
	for (int i = 0; i < 8; ++i) {
		Vector3D<float> & corner = entry.Corners[i];
		Matrix3D_MatrixApply(&corner, matrix, &tailer->Bounds[i]);
		corner.Y = -corner.Y;
		if (Below(corner.X, entry.Min.X)) {
			entry.Min.X = corner.X;
		}
		if (Above(corner.X, entry.Max.X)) {
			entry.Max.X = corner.X;
		}
		if (Below(corner.Y, entry.Min.Y)) {
			entry.Min.Y = corner.Y;
		}
		if (Above(corner.Y, entry.Max.Y)) {
			entry.Max.Y = corner.Y;
		}
		if (Below(corner.Z, entry.Min.Z)) {
			entry.NearCorner = i;
			entry.Min.Z = corner.Z;
		}
		if (Above(corner.Z, entry.Max.Z)) {
			entry.Max.Z = corner.Z;
		}
	}
	if (Below(entry.Min.X, Min.X)) {
		Min.X = entry.Min.X;
	}
	if (Below(entry.Min.Y, Min.Y)) {
		Min.Y = entry.Min.Y;
	}
	if (Below(entry.Min.Z, Min.Z)) {
		Min.Z = entry.Min.Z;
	}
	if (Above(entry.Max.X, Max.X)) {
		Max.X = entry.Max.X;
	}
	if (Above(entry.Max.Y, Max.Y)) {
		Max.Y = entry.Max.Y;
	}
	if (Above(entry.Max.Z, Max.Z)) {
		Max.Z = entry.Max.Z;
	}
	++SectionCount;
}

// gamemd 0x754510 VoxelDraw::Draw() (?)
DrawnArea Draw()
{
	return DrawAll(Order);
}

// gamemd 0x7542F0 VoxelDraw::DrawInto(RectangleStruct *, int *, int *) (?)
void DrawInto(RectangleStruct * rect, int * x, int * y)
{
	DrawnArea const area = DrawAll(OtherOrder);
	*rect = area.Rect;
	*x = area.Offset.X;
	*y = area.Offset.Y;
}

// gamemd 0x756590 VoxelDraw::DrawSection(VoxLib const *, SectionEntry const *, Vector3D<float> const *) (?)
void DrawSection(VoxLib const * voxel, SectionEntry const * entry, Vector3D<float> const * center)
{
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(entry->HeaderIndex, entry->TailerOffset);
	CornerRow const & row = CornerTable[entry->NearCorner];
	SpanParams params;
	params.SizeX = static_cast<unsigned char>(tailer->size_X);
	params.SizeY = static_cast<unsigned char>(tailer->size_Y);
	params.SizeZ = static_cast<unsigned char>(tailer->size_Z);
	// The tailers' offsets stay relative to the body here (voxlib.h).
	params.Starts = voxel->BodyData + tailer->span_start_off;
	params.Ends = voxel->BodyData + tailer->span_end_off;
	params.Data = voxel->BodyData + tailer->span_data_off;
	int const sizeX = params.SizeX;
	int const sizeY = params.SizeY;
	params.ColumnStep = row.ColumnSign;
	params.RowStep = row.RowSign * sizeX;
	params.Index = row.LastY * (sizeY - 1) * sizeX + row.LastX * (sizeX - 1);
	Vector3D<float> const & start = entry->Corners[row.Start];
	Vector3D<float> const & column = entry->Corners[row.Column];
	Vector3D<float> const & next = entry->Corners[row.Row];
	Vector3D<float> const & up = entry->Corners[row.Up];
	params.U = Position(start.X, center->X);
	params.V = Position(start.Y, center->Y);
	params.Z = Position(start.Z, center->Z);
	double const sizeZ = params.SizeZ;
	params.ColumnU = Stride(column.X, start.X, sizeX);
	params.RowU = Stride(next.X, start.X, sizeY);
	params.StepU = Stride(up.X, start.X, sizeZ);
	params.ColumnV = Stride(column.Y, start.Y, sizeX);
	params.RowV = Stride(next.Y, start.Y, sizeY);
	params.StepV = Stride(up.Y, start.Y, sizeZ);
	// Z's steps only for the depth-testing drawers (the executable leaves
	// them unset otherwise; they are 0 here).
	if (UseBuffer != 0) {
		params.ColumnZ = Stride(column.Z, start.Z, sizeX);
		params.RowZ = Stride(next.Z, start.Z, sizeY);
		params.StepZ = Stride(up.Z, start.Z, sizeZ);
	}
	int index = row.Reversed;
	if (UseBuffer != 0) {
		index |= 2;
	}
	if (UseShades != 0) {
		index |= 4;
	}
	if (tailer->NormalsMode == 0) {
		index |= 8;
	}
	SpanDrawers[index](&params);
}

// gamemd 0x756860 VoxelDraw::DrawShadow(VoxLib const *, ShadowEntry *, Vector3D<float> const *) (?)
void DrawShadow(VoxLib const * voxel, ShadowEntry * entry, Vector3D<float> const * center)
{
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(entry->HeaderIndex, entry->TailerOffset);
	unsigned char const * const ends = voxel->BodyData + tailer->span_end_off;
	unsigned const sizeX = static_cast<unsigned char>(tailer->size_X);
	unsigned const sizeY = static_cast<unsigned char>(tailer->size_Y);
	Vector3D<float> const & start = entry->Corners[2];
	Vector3D<float> const & column = entry->Corners[1];
	Vector3D<float> const & next = entry->Corners[3];
	unsigned short u = Position(start.X, center->X);
	unsigned short v = Position(start.Y, center->Y);
	entry->X = FPU::Ftol(FPU::Chop_Add(entry->X, center->X));
	entry->Y = FPU::Ftol(FPU::Chop_Add(entry->Y, center->Y));
	unsigned short const columnU = Stride(column.X, start.X, sizeX);
	unsigned short const rowU = Stride(next.X, start.X, sizeY);
	unsigned short const columnV = Stride(column.Y, start.Y, sizeX);
	unsigned short const rowV = Stride(next.Y, start.Y, sizeY);
	int index = 0;
	for (unsigned row = 0; row < sizeY; ++row) {
		int const rowIndex = index;
		unsigned short const rowStartU = u;
		unsigned short const rowStartV = v;
		for (unsigned columns = 0; columns < sizeX; ++columns) {
			if (TableEntry(ends, index) != -1) {
				unsigned const pixel = (u >> 8) | (v & 0xFF00);
				unsigned char first = 1;
				unsigned char second = 1;
				if (entry->Ground != nullptr) {
					int const x = (entry->X + (u >> 8)) & 0xFFFF;
					int const y = (entry->Y + (v >> 8)) & 0xFFFF;
					Point2D const here{x, y};
					unsigned const a = entry->Ground->GetPixel(&here);
					Point2D const right{x + 1, y};
					unsigned const b = entry->Ground->GetPixel(&right);
					first = a == 0;
					second = b == 0;
				}
				Pixels[pixel] = first;
				// At 0xFFFF the executable writes the second into Shadows[0].
				if (pixel + 1 < 0x10000) {
					Pixels[pixel + 1] = second;
				}
			}
			u = static_cast<unsigned short>(u + columnU);
			v = static_cast<unsigned short>(v + columnV);
			++index;
		}
		u = static_cast<unsigned short>(rowStartU + rowU);
		v = static_cast<unsigned short>(rowStartV + rowV);
		index = rowIndex + static_cast<int>(sizeX);
	}
}

// gamemd 0x758670 VoxelDraw::SingleShades(Vector3D<float> const *, int) (?)
void SingleShades(Vector3D<float> const * light, int normalsMode)
{
	int const count = CountOf(normalsMode);
	Vector3D<float> const * const normals = count != 0 ? NormalTables[normalsMode] : nullptr;
	for (int i = 0; i < count; ++i) {
		Vector3D<float> const & n = normals[i];
		double const dot = FPU::Chop_Add(FPU::Chop_Add(double(n.X) * light->X, double(n.Z) * light->Z),
			double(light->Y) * n.Y);
		Shades[i] = !(dot >= 0.0) ? 0 : static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(dot, 16.0f)));
	}
	Shades[253] = 16;
	Shades[254] = 16;
	Shades[255] = 16;
}

// gamemd 0x7586F0 VoxelDraw::DoubleShades(Vector3D<float> const *, Vector3D<float> const *, float, int) (?)
void DoubleShades(Vector3D<float> const * light, Vector3D<float> const * view, float intensity, int normalsMode)
{
	float const hx = FPU::Chop_To_Float(FPU::Chop_Add(light->X, view->X));
	float const hy = FPU::Chop_To_Float(FPU::Chop_Add(view->Y, light->Y));
	double const hzSum = FPU::Chop_Add(view->Z, light->Z);
	float const hz = FPU::Chop_To_Float(hzSum);
	double const square = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(hzSum, hz), double(hx) * hx), double(hy) * hy);
	double const length = Math::sqrt(square);
	Vector3D<float> half{hx, hy, hz};
	if (length != 0.0 && length == length) {
		half.X = FPU::Chop_To_Float(FPU::Chop_Divide(hx, length));
		half.Y = FPU::Chop_To_Float(FPU::Chop_Divide(hy, length));
		half.Z = FPU::Chop_To_Float(FPU::Chop_Divide(hz, length));
	}
	int const count = CountOf(normalsMode);
	Vector3D<float> const * const normals = count != 0 ? NormalTables[normalsMode] : nullptr;
	for (int i = 0; i < count; ++i) {
		Vector3D<float> const & n = normals[i];
		double diffuse = FPU::Chop_Add(FPU::Chop_Add(double(n.Z) * light->Z, double(n.Y) * light->Y),
			double(n.X) * light->X);
		double const facing = FPU::Chop_Add(FPU::Chop_Add(double(half.X) * n.X, double(half.Y) * n.Y),
			double(half.Z) * n.Z);
		double const scaled = FPU::Chop_Multiply(facing, intensity);
		float specular = FPU::Chop_To_Float(
			FPU::Chop_Divide(facing, FPU::Chop_Add(FPU::Chop_Subtract(intensity, scaled), facing)));
		if (!(specular >= 0.0f)) {
			specular = 0.0f;
		}
		if (!(diffuse >= 0.0)) {
			diffuse = 0.0;
		}
		double const sum = FPU::Chop_Add(diffuse, specular);
		Shades[i] = !(sum >= 0.0) ? 0 : static_cast<unsigned char>(FPU::Ftol(FPU::Chop_Multiply(sum, 16.0f)));
	}
	Shades[253] = 16;
	Shades[254] = 16;
	Shades[255] = 16;
}

// gamemd 0x758880 VoxelDraw::NearestNormal(Vector3D<float> const *, int) (?)
int NearestNormal(Vector3D<float> const * direction, int normalsMode)
{
	double const x = direction->X;
	double const y = direction->Y;
	double const z = direction->Z;
	double const square = FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Multiply(x, x), FPU::Chop_Multiply(y, y)),
		FPU::Chop_Multiply(z, z));
	if (!(Math::sqrt(square) >= 0.2f)) { // 0x4CAC40; 0x7F6964, fcomp's "below" (unordered too)
		return 0xFF;
	}
	int const count = CountOf(normalsMode); // 0x8469F4
	Vector3D<float> const * const normals = count != 0 ? NormalTables[normalsMode] : nullptr; // 0x8469E0
	float best = 0.0f;
	int nearest = 0;
	for (int i = 0; i < count; ++i) {
		Vector3D<float> const & n = normals[i];
		double const dot = FPU::Chop_Add(FPU::Chop_Add(double(n.X) * x, double(n.Z) * z), double(n.Y) * y);
		if (dot > best) { // neither below, equal nor unordered
			best = FPU::Chop_To_Float(dot);
			nearest = i;
		}
	}
	return nearest;
}

// gamemd 0x753BF0 VoxelDraw::MakePalette16(int, int, int, int, int, int) (?)
void MakePalette16(int firstRight, int firstLeft, int secondRight, int secondLeft, int thirdRight, int thirdLeft)
{
	// x86 shifts take their count modulo 32; a byte shifted right by 8 or
	// more is 0.
	auto part = [](unsigned char byte, int right, int left) {
		return static_cast<unsigned>(byte >> (right & 31)) << (left & 31);
	};
	for (int i = 0; i < 256; ++i) {
		unsigned const word = part(Palette[i][0], firstRight, firstLeft) | part(Palette[i][2], thirdRight, thirdLeft)
			| part(Palette[i][1], secondRight, secondLeft);
		Palette16[i] = static_cast<unsigned short>(word);
	}
}

// gamemd 0x7DF7C0 VoxelDraw::Spans(SpanParams *) (?)
void Spans(SpanParams * params)
{
	PackedSpans<Voxels::Plain, false>(params);
}

// gamemd 0x7DF8C0 VoxelDraw::SpansReversed(SpanParams *) (?)
void SpansReversed(SpanParams * params)
{
	PackedSpans<Voxels::Plain, true>(params);
}

// gamemd 0x7DF9C0 VoxelDraw::ShadedSpans(SpanParams *) (?)
void ShadedSpans(SpanParams * params)
{
	PackedSpans<Voxels::Shaded, false>(params);
}

// gamemd 0x7DFAE0 VoxelDraw::ShadedSpansReversed(SpanParams *) (?)
void ShadedSpansReversed(SpanParams * params)
{
	PackedSpans<Voxels::Shaded, true>(params);
}

// The step table filled for 255 - SizeZ entries, not SizeZ (the entries
// past it keep what the last drawer left).
// gamemd 0x7DFC00 VoxelDraw::ColorSpans(SpanParams *) (?)
void ColorSpans(SpanParams * params)
{
	PackedSpans<Voxels::Color, false>(params);
}

// gamemd 0x7DFD00 VoxelDraw::ColorSpansReversed(SpanParams *) (?)
void ColorSpansReversed(SpanParams * params)
{
	PackedSpans<Voxels::Color, true>(params);
}

// gamemd 0x757120 VoxelDraw::DepthSpans(SpanParams *) (?)
void DepthSpans(SpanParams * params)
{
	DepthSpansOf<Voxels::Plain, false>(params);
}

// gamemd 0x757360 VoxelDraw::DepthSpansReversed(SpanParams *) (?)
void DepthSpansReversed(SpanParams * params)
{
	DepthSpansOf<Voxels::Plain, true>(params);
}

// gamemd 0x757980 VoxelDraw::DepthShadedSpans(SpanParams *) (?)
void DepthShadedSpans(SpanParams * params)
{
	DepthSpansOf<Voxels::Shaded, false>(params);
}

// gamemd 0x757BF0 VoxelDraw::DepthShadedSpansReversed(SpanParams *) (?)
void DepthShadedSpansReversed(SpanParams * params)
{
	DepthSpansOf<Voxels::Shaded, true>(params);
}

// gamemd 0x7581F0 VoxelDraw::DepthColorSpans(SpanParams *) (?)
void DepthColorSpans(SpanParams * params)
{
	DepthSpansOf<Voxels::Color, false>(params);
}

// gamemd 0x758430 VoxelDraw::DepthColorSpansReversed(SpanParams *) (?)
void DepthColorSpansReversed(SpanParams * params)
{
	DepthSpansOf<Voxels::Color, true>(params);
}

// gamemd 0x756DD0 VoxelDraw::SplitSpans(SpanParams *) (?)
void SplitSpans(SpanParams * params)
{
	SplitSpansOf<Voxels::Plain, false>(params);
}

// gamemd 0x756F80 VoxelDraw::SplitSpansReversed(SpanParams *) (?)
void SplitSpansReversed(SpanParams * params)
{
	SplitSpansOf<Voxels::Plain, true>(params);
}

// gamemd 0x7575A0 VoxelDraw::SplitShadedSpans(SpanParams *) (?)
void SplitShadedSpans(SpanParams * params)
{
	SplitSpansOf<Voxels::Shaded, false>(params);
}

// gamemd 0x757790 VoxelDraw::SplitShadedSpansReversed(SpanParams *) (?)
void SplitShadedSpansReversed(SpanParams * params)
{
	SplitSpansOf<Voxels::Shaded, true>(params);
}

// gamemd 0x757E70 VoxelDraw::SplitColorSpans(SpanParams *) (?)
void SplitColorSpans(SpanParams * params)
{
	SplitSpansOf<Voxels::Color, false>(params);
}

// gamemd 0x758030 VoxelDraw::SplitColorSpansReversed(SpanParams *) (?)
void SplitColorSpansReversed(SpanParams * params)
{
	SplitSpansOf<Voxels::Color, true>(params);
}

} // namespace VoxelDraw

namespace Drawing {

// gamemd 0x753C80 Drawing::SetupVoxelSingleLighting(VoxLib const *, int, int, Matrix3D const *, Vector3D<float> const *)
void SetupVoxelSingleLighting(VoxLib const * voxel, int headerIndex, int offset, Matrix3D const * matrix,
	Vector3D<float> const * light)
{
	Matrix3D inverse;
	Matrix3D_TransposeMatrix(&inverse, matrix);
	Vector3D<float> local;
	Matrix3D_RotateVector(&local, &inverse, light);
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(headerIndex, offset);
	VoxelDraw::SingleShades(&local, static_cast<unsigned char>(tailer->NormalsMode));
}

// gamemd 0x753D00 Drawing::SetupVoxelDoubleLighting(VoxLib const *, int, int, Matrix3D const *, Matrix3D const *, Vector3D<float> const *, float)
void SetupVoxelDoubleLighting(VoxLib const * voxel, int headerIndex, int offset, Matrix3D const * matrix,
	Matrix3D const * transform, Vector3D<float> const * light, float intensity)
{
	Matrix3D inverse;
	Matrix3D_TransposeMatrix(&inverse, matrix);
	Matrix3D inverseTransform;
	Matrix3D_TransposeMatrix(&inverseTransform, transform);
	Vector3D<float> local;
	Matrix3D_RotateVector(&local, &inverse, light);
	Vector3D<float> const forward{0.0f, 0.0f, 1.0f};
	Vector3D<float> view;
	Matrix3D_RotateVector(&view, &inverseTransform, &forward);
	VoxelSectionTailer const * const tailer = voxel->leaSectionTailer(headerIndex, offset);
	VoxelDraw::DoubleShades(&local, &view, intensity, static_cast<unsigned char>(tailer->NormalsMode));
}

} // namespace Drawing

#include "game/globals.h"

namespace VoxelDraw {

// gamemd 0x754C00 VoxelDraw::SetLightAngle(float) (?)
void SetLightAngle(float angle)
{
	Matrix3D turn;
	Matrix3D_MakeIdentity(&turn); // 0x5AE860
	LightAngle = angle;           // 0x88746C
	Matrix3D_RotateY(&turn, angle); // 0x5AF080
	// -0.70710599 is the float 0xBF3504E6.
	Vector3D<float> const down{-0x1.6a09ccp-1f, -0x1.6a09ccp-1f, 0.0f};
	Vector3D<float> light;
	Matrix3D_MatrixApply(&light, &turn, &down); // 0x5AFB80
	Unsorted::VoxelLightSource = light; // 0x887470
	// fld / fmul by the float -6.0 (0x7F6950) / fstp: the product of two
	// floats is exact before the store, which rounds toward zero.
	ShadowShift.Y = 0.0f;
	ShadowShift.Z = 0.0f;
	ShadowShift.X = FPU::Chop_To_Float(FPU::Chop_Multiply(static_cast<double>(light.X), -6.0));
}


// gamemd 0x758930 VoxelDraw::ResetShades() (?)
// gamemd 0x758940 VoxelDraw::ResetShades() (?) (no function starts there: part of 0x758930)
void ResetShades()
{
	// rep stos of 0x40 dwords of 0x10101010 from 0xB45990; 0x758940 is
	// the rep stos, a data word (0x873C3C) points at it.
	for (unsigned char & shade : Shades) {
		shade = 0x10;
	}
}

} // namespace VoxelDraw
