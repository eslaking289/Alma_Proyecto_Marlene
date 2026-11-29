#ifndef EVENTTOKEN_BRIDGE_H
#define EVENTTOKEN_BRIDGE_H
#include <windows.h>

/* WebView2.h uses this WinRT token type, which MinGW may not expose. */
#ifndef __eventtoken_h__
#define __eventtoken_h__
typedef struct EventRegistrationToken {
    INT64 value;
} EventRegistrationToken;
#endif
#endif
