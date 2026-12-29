#ifndef STRING_UTILS_H
#define STRING_UTILS_H

void StringFree(char* s);
char* StringDup(const char* s);

// this function assume that szPath and szLowerPath are valid pointers

// aka C99 snprintf
int StringFormat(char* buf, size_t buf_size, const char* format, ...);

#endif // STRING_UTILS_H
