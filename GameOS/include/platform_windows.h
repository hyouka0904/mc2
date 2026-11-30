#ifndef PLATFORM_WINDOWS_H
#define PLATFORM_WINDOWS_H

#define NOMINMAX

#ifdef PLATFORM_WINDOWS
	#include<windows.h>
	// Game text is UTF-8 (Traditional Chinese, file names): MessageBoxA would
	// show it in the ANSI code page, so boxes go through MessageBoxW.
	int platform_MessageBoxUtf8(HWND hwnd, LPCSTR message, LPCSTR caption, UINT type);
	#undef MessageBox
	#define MessageBox platform_MessageBoxUtf8
#else

	#include"platform_windef.h"
	#include"platform_winbase.h"
	#include"platform_winuser.h"
	#include"platform_winnls.h"
	#include"platform_mmsystem.h"
#endif // PLATFORM_WINDOWS_H

#endif /* _WINDOWS_ */
