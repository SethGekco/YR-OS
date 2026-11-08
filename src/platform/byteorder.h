#pragma once

// Platform shim, not a conversion: stands in for the WinSock htonl/ntohl
// (WS2_32 ordinals 8 and 14) the executable imports. The game only ever ran
// little-endian, where both are the same byte swap; the swap is unconditional
// so that data written by the original is read back the same way on any host.
inline unsigned Platform_SwapBytes32(unsigned value)
{
	return (value >> 24) | ((value >> 8) & 0x0000FF00u) | ((value << 8) & 0x00FF0000u) | (value << 24);
}
