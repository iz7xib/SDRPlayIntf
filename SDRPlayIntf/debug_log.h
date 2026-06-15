#pragma once
// debug_log.h - Conditional file logger for SDRPlayIntf DLL
// Active only when Debug=true in INI configuration.
// Thread-safe via CRITICAL_SECTION.
// Log format: [YYYY-MM-DD HH:MM:SS.mmm] [THREAD-ID] message

#include <windows.h>

// Initialize the debug logger.
// hDll: DLL module handle (used to determine log file directory)
// enabled: if false, all logging calls become no-ops
void debugLogInit(HMODULE hDll, bool enabled);

// Shut down the debug logger, closing the file and destroying the critical section.
void debugLogShutdown();

// Write a formatted message to the log file.
// No-op if logging is disabled.
// Format uses printf-style specifiers.
void debugLog(const char* format, ...);
