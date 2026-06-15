#include "debug_log.h"

#include <cstdio>
#include <cstdarg>

// ---------------------------------------------------------------------------
// Module-level state
// ---------------------------------------------------------------------------

static CRITICAL_SECTION s_csLog;
static FILE*            s_logFile = nullptr;
static bool             s_enabled = false;
static bool             s_initialized = false;

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

void debugLogInit(HMODULE hDll, bool enabled)
{
    if (s_initialized)
        return;

    InitializeCriticalSection(&s_csLog);
    s_initialized = true;
    s_enabled = enabled;

    if (!s_enabled)
        return;

    // Use relative path (working directory = SkimSrv folder)
    fopen_s(&s_logFile, ".\\SDRPlayIntf.log", "a");

    if (s_logFile) {
        debugLog("=== SDRPlayIntf debug logging started ===");
    }
}

void debugLogShutdown()
{
    if (!s_initialized)
        return;

    if (s_logFile) {
        debugLog("=== SDRPlayIntf debug logging stopped ===");
        fclose(s_logFile);
        s_logFile = nullptr;
    }

    s_enabled = false;
    DeleteCriticalSection(&s_csLog);
    s_initialized = false;
}

void debugLog(const char* format, ...)
{
    if (!s_enabled || !s_logFile)
        return;

    EnterCriticalSection(&s_csLog);

    // Timestamp: [YYYY-MM-DD HH:MM:SS.mmm]
    SYSTEMTIME st;
    GetLocalTime(&st);

    fprintf(s_logFile, "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [%lu] ",
        st.wYear, st.wMonth, st.wDay,
        st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        GetCurrentThreadId());

    // User message
    va_list args;
    va_start(args, format);
    vfprintf(s_logFile, format, args);
    va_end(args);

    fprintf(s_logFile, "\n");
    fflush(s_logFile);

    LeaveCriticalSection(&s_csLog);
}
