#pragma once

// The embedded web browser dialog of the online lobby (RTTI WebBrowser,
// vtable 0x7F743C, 18 slots; 0x414 bytes, made by 0x773E90). Wave 14a,
// dialog pass: only the fields IsWebBrowserVisible reads are named; the
// vtable and the functions are not declared (a placeholder word stands
// for the vtable pointer).
class WebBrowser
{
public:
	// The dialog while it is up (0x773E90 sets it and clears it again).
	static WebBrowser * Instance; // 0xB72D0C

	void * VTablePlaceholder = nullptr;  // +0x000  0x7F743C in the executable
	int RefCount = 1;                    // +0x004
	void * Browser = nullptr;            // +0x008  the WOLBrowser COM object (CoCreateInstance)
	unsigned char Unknown_00C[0x400] = {}; // +0x00C
	bool IsShown = false;                // +0x40C  (?) named by behavior
	void * Window = nullptr;             // +0x410  HWND
};
