#pragma once

// The multiplayer/session state (global instance at 0xA8B238). Only the one
// flag the converted method reads is declared; name from YRpp's
// SessionClass.h. Converted from gamemd 0x69BBE0.
class SessionClass
{
public:
	// Non-zero while an in-game frame is running (set by the resume routine
	// at 0x69BAB0, cleared by the pause routine at 0x69BB40); the owner-draw
	// painter uses it to pick the dialog backdrop.
	bool IsInGameFrameActive() const;

	bool InGameFrameActive;  // +0x30D8
};
