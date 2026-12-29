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

char* StringDup(const char* s)
{
	if( ! s )
		return NULL;

	int size = (int)strlen(s) + 1;
	char* ss = (char*)malloc(size);
	memcpy(ss, s, size);
	return ss;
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
