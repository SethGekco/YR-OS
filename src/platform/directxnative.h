#pragma once

// Platform shim, not a conversion (wave 28e): how the DirectX shims'
// Windows paths hand the real objects to one another. On Windows the
// objects of platform/ddraw.h, ddrawpalette.h and dsound.h that the default
// calls make are adapters, each holding one reference to the real COM
// object it forwards to (mingw's ddraw.h and dsound.h); a shim that takes
// such an object (a palette given to a surface, a surface given to Direct3D
// or Bink, the DirectSound object given to Bink) asks the shim that made it
// for the real one here. An object that is not an adapter (a test's double)
// has no real object: null. No SDK header here; the real interfaces are
// only named. Empty on the host.

#ifdef _WIN32

struct IDirectDraw;
struct IDirectDrawSurface;
struct IDirectDrawPalette;
struct IDirectSound;
struct IDirectSoundBuffer;

namespace Platform {

class IDirectDraw;
class IDirectDrawSurface;
class IDirectDrawPalette;
class IDirectSound;
class IDirectSoundBuffer;

namespace Native {

// platform/ddraw.cpp: the adapter taking over the reference `native` (null
// stays null), and the real object behind `object` (null for a double).
Platform::IDirectDraw * Adopt(::IDirectDraw * native);
::IDirectDraw * Of(Platform::IDirectDraw * object);
Platform::IDirectDrawSurface * Adopt(::IDirectDrawSurface * native);
::IDirectDrawSurface * Of(Platform::IDirectDrawSurface * surface);

// platform/ddrawpalette.cpp, as above.
Platform::IDirectDrawPalette * Adopt(::IDirectDrawPalette * native);
::IDirectDrawPalette * Of(Platform::IDirectDrawPalette * palette);

// platform/dsound.cpp: the real object behind the DirectSound object or a
// sound buffer.
::IDirectSound * Of(Platform::IDirectSound * object);
::IDirectSoundBuffer * Of(Platform::IDirectSoundBuffer * buffer);

} // namespace Native

} // namespace Platform

#endif
