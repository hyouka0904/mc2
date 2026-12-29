#ifndef STRING_UTILS_H
#define STRING_UTILS_H

#include <memory.h>
#include "platform_stdlib.h" // alloca
#include <string.h>
#include <ctype.h> // for tolower
#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <wchar.h>

void StringFree(char* s)
{
	free(s);
}
void StringFree(wchar_t* s)
{
	free(s);
}

char* StringDup(const char* s)
{
	if( ! s )
		return NULL;

	int size = (int)strlen(s) + 1;
	char* ss = (char*)malloc(size);
	memcpy(ss, s, size);
	return ss;
}

wchar_t* StringDup(const wchar_t* s)
{
	if( ! s )
		return NULL;

	int size = (int)wcslen(s) + 1;
	wchar_t* ss = (wchar_t*)malloc(size * sizeof(wchar_t));
	memcpy(ss, s, size * sizeof(wchar_t));
	return ss;
}

inline char* StringDupSafe(const char* s)
{
	if( s == NULL)
		return NULL;
	else
		return StringDup(s);
}

inline wchar_t* StringDupSafe(const wchar_t* s)
{
	if( s == NULL )
		return NULL;
	else
		return StringDup(s);
}

// this function assume that szPath and szLowerPath are valid pointers
inline int StringToLower(const char* const szPath, char* szLowerPath, int nLen)
{
	int i, l = (int)strlen(szPath);
	if(l > (nLen - 1))
		l = nLen - 1;
	for(i = 0; i < l; ++i)
		szLowerPath[i] = tolower(szPath[i]);
	szLowerPath[i] = 0;
	
	return l;
}

inline int StringToLowerSafe(const char* const szPath, char* szLowerPath, int nLen)
{
	if(szPath == NULL || szLowerPath == NULL)
		return -1;
	else
		return StringToLower(szPath, szLowerPath, nLen);
}

inline const char* StringGetExtention(const char* pstr)
{
    assert(pstr);
    const char* ext = strrchr(pstr, '.');
    size_t len = strlen(ext);
    if(len > 1)
        return ++ext;
    return 0;
}

static int VSNPrintf(char* buf, size_t buf_size, const char* format, va_list ap) {

	int count = -1;

#ifdef PLATFORM_WINDOWS
	if(buf_size != 0)
		count = _vsnprintf_s(buf, buf_size, _TRUNCATE, format, ap);
	// if formated tring turned out to take more than buf_size
	// return real length of formatted string
	if(count == -1)
		count = _vscprintf(format, ap);
#else
	count = vsnprintf(buf, buf_size, format, ap);
#endif

	return count;
}

// aka POSIX snprintf
int StringFormat(char* buf, size_t buf_size, const char* format, ...) {
	va_list ap;

	va_start(ap, format);	
	int count = vsnprintf(buf, buf_size, format, ap);
	va_end(ap);

	return count;
}


#endif //_STRING_UTILS_H_
