#pragma once
#include "string_concatenations_inline.h"
 
int XRCORE_API _strconcatSingle(char*& destPtr, char* pDestEnd, const char* Str);
 
// Giperion XRay Oxygen - ultimate version of strconcat
template<typename StringReceiverType, typename... ArgList>
char* xr_strconcat(StringReceiverType & receiver, ArgList... args)
{
	static_assert(std::is_array< StringReceiverType>::value); // must be array...
	static_assert(std::is_same<typename std::remove_extent< StringReceiverType>::type, char>::value); // ... of chars

	char* pStrCursor = &receiver[0];
	char* pStrEnd = &receiver[0] + sizeof(StringReceiverType);
	int dummy[] = { _strconcatSingle(pStrCursor, pStrEnd, args)... };
	(void)dummy;

	*pStrCursor = '\0';
	return &receiver[0];
}
  

template<typename... Args>
LPSTR strconcat(int dest_sz, char* dest, const Args*... strings)
{
    static_assert((std::is_convertible_v<Args*, const char*> && ...),
        "All arguments must be C-style strings (const char*)");

    const char* all[] = { strings... };
    constexpr size_t count = sizeof...(Args);

    char* out = dest;
    char* end = dest + dest_sz;

    for (size_t i = 0; i < count; ++i)
    {
        const char* src = all[i];
        while (*src && out < end)
            *out++ = *src++;
    }

    if (out < end)
        *out = '\0';
    else if (dest_sz > 0)
        dest[dest_sz - 1] = '\0';

    return dest;
}