#pragma once

// GetWindowTextA (0x7E150C): `window`'s title copied into `buffer`, at most
// `size` - 1 characters and a terminating 0; the number copied. Without a
// handler nothing is written and the answer is 0.
namespace Platform {

int Get_Window_Text(void * window, char * buffer, int size);
extern int (*WindowTextHandler)(void * window, char * buffer, int size);

} // namespace Platform
