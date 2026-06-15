#include "ini_config.h"

// Section and key names for the INI file
static const char* const INI_SECTION = "SDRPlay";
static const char* const INI_FILENAME = "SDRPlayIntf.ini";

// Default values
static constexpr int DEFAULT_GAIN_REDUCTION    = 40;
static constexpr int DEFAULT_LNA_STATE         = 4;
static const char*   DEFAULT_ANTENNA           = "Antenna_A";
static constexpr int DEFAULT_ROTATION_INTERVAL = 2;  // minutes (like JR8PPG)

// Valid ranges
static constexpr int GAIN_REDUCTION_MIN = 20;
static constexpr int GAIN_REDUCTION_MAX = 59;
static constexpr int LNA_STATE_MIN      = 0;
static constexpr int LNA_STATE_MAX      = 8;

IniConfig loadIniConfig(HMODULE hDll)
{
    IniConfig config;

    // Use relative path like JR8PPG - the working directory is the SkimSrv folder
    const char* iniPath = ".\\SDRPlayIntf.ini";

    // Read GainReduction (int, default 40, valid range 20-59)
    int gainReduction = GetPrivateProfileIntA(
        INI_SECTION, "GainReduction", DEFAULT_GAIN_REDUCTION, iniPath);
    if (gainReduction < GAIN_REDUCTION_MIN || gainReduction > GAIN_REDUCTION_MAX) {
        gainReduction = DEFAULT_GAIN_REDUCTION;
    }
    config.gainReduction = gainReduction;

    // Read LNAstate (int, default 4, valid range 0-8)
    int lnaState = GetPrivateProfileIntA(
        INI_SECTION, "LNAstate", DEFAULT_LNA_STATE, iniPath);
    if (lnaState < LNA_STATE_MIN || lnaState > LNA_STATE_MAX) {
        lnaState = DEFAULT_LNA_STATE;
    }
    config.lnaState = lnaState;

    // Read Antenna (string, default "Antenna_A")
    char antennaBuffer[64] = {};
    GetPrivateProfileStringA(
        INI_SECTION, "Antenna", DEFAULT_ANTENNA,
        antennaBuffer, sizeof(antennaBuffer), iniPath);
    config.antenna = antennaBuffer;

    // Read RotationInterval (int, default 200, must be > 0)
    int rotationInterval = GetPrivateProfileIntA(
        INI_SECTION, "RotationInterval", DEFAULT_ROTATION_INTERVAL, iniPath);
    if (rotationInterval <= 0) {
        rotationInterval = DEFAULT_ROTATION_INTERVAL;
    }
    config.rotationInterval = rotationInterval;

    // Read RSPSerial (string, default empty)
    char serialBuffer[64] = {};
    GetPrivateProfileStringA(
        INI_SECTION, "RSPSerial", "",
        serialBuffer, sizeof(serialBuffer), iniPath);
    config.rspSerial = serialBuffer;

    // Read HIZ (bool, default false; read as int 0/1)
    int hiZ = GetPrivateProfileIntA(
        INI_SECTION, "HIZ", 0, iniPath);
    config.hiZ = (hiZ != 0);

    // Read Debug (bool, default false; read as int 0/1)
    int debug = GetPrivateProfileIntA(
        INI_SECTION, "Debug", 0, iniPath);
    config.debug = (debug != 0);

    return config;
}
