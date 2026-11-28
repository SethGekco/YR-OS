#include "platform/d3d.h"

namespace Platform {

ClassID const IID_IDirectDraw2{0xB3A6F3E0, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}};
ClassID const IID_IDirect3D2{0x6AAE1EC1, 0x662A, 0x11D0, {0x88, 0x9D, 0x00, 0xAA, 0x00, 0xBB, 0xB7, 0x6A}};
ClassID const IID_IDirect3DHALDevice{0x84E63DE0, 0x46AA, 0x11CF, {0x81, 0x6F, 0x00, 0x00, 0xC0, 0x20, 0x15, 0x6E}};
ClassID const IID_IDirect3DTexture2{0x93281502, 0x8CF8, 0x11D0, {0x89, 0xAB, 0x00, 0xA0, 0xC9, 0x05, 0x41, 0x29}};

namespace {

int NoDirectDraw2(IDirectDraw * object, ClassID const & interfaceId, void ** object2)
{
	(void)object;
	(void)interfaceId;
	*object2 = nullptr;
	return E_NOINTERFACE;
}

int NoSurfaceInterface(IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object)
{
	(void)surface;
	(void)interfaceId;
	*object = nullptr;
	return E_NOINTERFACE;
}

int NoAttach(IDirectDrawSurface * surface, IDirectDrawSurface * attached)
{
	(void)surface;
	(void)attached;
	return DDERR_UNSUPPORTED;
}

int NoDetach(IDirectDrawSurface * surface, unsigned flags, IDirectDrawSurface * attached)
{
	(void)surface;
	(void)flags;
	(void)attached;
	return DDERR_UNSUPPORTED;
}

} // namespace

int (*QueryDirectDraw)(IDirectDraw * object, ClassID const & interfaceId, void ** object2) = NoDirectDraw2;
int (*QuerySurface)(IDirectDrawSurface * surface, ClassID const & interfaceId, void ** object) = NoSurfaceInterface;
int (*AddAttachedSurface)(IDirectDrawSurface * surface, IDirectDrawSurface * attached) = NoAttach;
int (*DeleteAttachedSurface)(IDirectDrawSurface * surface, unsigned flags, IDirectDrawSurface * attached) = NoDetach;

IDirectDraw2 * DirectDraw2 = nullptr;            // 0x8A0E00
IDirect3D2 * Direct3D = nullptr;                 // 0x8A0DF4
IDirect3DDevice2 * Direct3DDevice = nullptr;     // 0x8A0DF8
IDirect3DViewport2 * Direct3DViewport = nullptr; // 0x8A0DFC

} // namespace Platform
