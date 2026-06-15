#pragma once
// ini_config.h - INI configuration reader for SDRPlayIntf DLL
// Reads hardware parameters from SDRPlayIntf.ini located in the DLL directory.

#include <string>
#include <windows.h>

// Configuration parameters read from SDRPlayIntf.ini [SDRPlay] section
struct IniConfig {
    int         gainReduction    = 40;          // 20-59 dB
    int         lnaState         = 4;           // 0-8
    std::string antenna          = "Antenna_A"; // Antenna_A, Antenna_B, Hi_Z
    int         rotationInterval = 2;           // minutes, must be > 0 (like JR8PPG)
    std::string rspSerial;                      // empty = first available device
    bool        hiZ              = false;
    bool        debug            = false;
};

// Load configuration from SDRPlayIntf.ini in the same directory as the DLL.
// Uses GetModuleFileName(hDll) to determine the DLL path.
// Returns an IniConfig with defaults applied for missing or out-of-range values.
IniConfig loadIniConfig(HMODULE hDll);
