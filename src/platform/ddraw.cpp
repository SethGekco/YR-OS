#include "platform/ddraw.h"

namespace Platform {

IDirectDraw * DirectDraw = nullptr;       // 0x8A0094
IDirectDrawClipper * Clipper = nullptr;   // 0x8A0DCC
DDPixelFormat PrimaryPixelFormat;          // 0x8A0948

} // namespace Platform
