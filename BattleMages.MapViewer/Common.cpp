#include "Common.h"
#include <iostream>
#include <stdarg.h>
#include <Windows.h>

void ErrorBox(const char* fmt, ...)
{
    static char msg[1024] = {};

    va_list args;
    va_start(args, fmt);
    vsprintf(msg, fmt, args);
    va_end(args);
    MessageBoxA(0, msg, 0, MB_ICONERROR);
}

void InfoBox(const char* fmt, ...)
{
    static char msg[1024] = {};

    va_list args;
    va_start(args, fmt);
    vsprintf(msg, fmt, args);
    va_end(args);
    MessageBoxA(0, msg, 0, MB_ICONINFORMATION);
}
