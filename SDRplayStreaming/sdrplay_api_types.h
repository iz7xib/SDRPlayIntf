#pragma once
// sdrplay_api_types.h - Minimal type stubs for the SDRplay API v3.x
// These definitions provide the subset of the SDRplay API structures needed
// by the DLL's internal state. When the real SDRplay API SDK is available,
// this file can be replaced with #include <sdrplay_api.h>.

#include <cstdint>

// Error type returned by SDRplay API functions
typedef enum {
    sdrplay_api_Success             = 0,
    sdrplay_api_Fail                = 1,
    sdrplay_api_InvalidParam        = 2,
    sdrplay_api_OutOfRange          = 3,
    sdrplay_api_GainUpdateError     = 4,
    sdrplay_api_RfUpdateError       = 5,
    sdrplay_api_FsUpdateError       = 6,
    sdrplay_api_HwError             = 7,
    sdrplay_api_AliasingError       = 8,
    sdrplay_api_AlreadyInitialised  = 9,
    sdrplay_api_NotInitialised      = 10,
    sdrplay_api_NotEnabled          = 11,
    sdrplay_api_HwVerError          = 12,
    sdrplay_api_OutOfMemError       = 13,
    sdrplay_api_ServiceNotResponding = 14
} sdrplay_api_ErrT;

// Hardware version identifiers
constexpr unsigned char SDRPLAY_RSP2_ID   = 2;
constexpr unsigned char SDRPLAY_RSPduo_ID = 5;

// Maximum devices returned by GetDevices
constexpr unsigned int SDRPLAY_MAX_DEVICES = 6;

// RSP2-specific antenna selection values
enum sdrplay_api_Rsp2_AntennaSelectT {
    sdrplay_api_Rsp2_ANTENNA_A = 5,
    sdrplay_api_Rsp2_ANTENNA_B = 6,
    sdrplay_api_Rsp2_ANTENNNA_A = 5   // Alias used in some SDK versions
};

// RSPduo tuner selection
enum sdrplay_api_TunerSelectT {
    sdrplay_api_Tuner_A    = 1,
    sdrplay_api_Tuner_B    = 2,
    sdrplay_api_Tuner_Both = 3
};

// RSPduo mode
enum sdrplay_api_RspDuoModeT {
    sdrplay_api_RspDuoMode_Unknown       = 0,
    sdrplay_api_RspDuoMode_Single_Tuner  = 1,
    sdrplay_api_RspDuoMode_Dual_Tuner    = 2,
    sdrplay_api_RspDuoMode_Master        = 4,
    sdrplay_api_RspDuoMode_Slave         = 8
};

// Forward-compatible device structure - matches real SDK v3.15 layout EXACTLY.
// Verified via raw byte dump:
//   SerNo[64] @ 0, hwVer @ 64, tuner @ 68, rspDuoMode @ 72,
//   valid(devAvail) @ 76, rspDuoSampleFreq @ 80, dev @ 88
struct sdrplay_api_DeviceT {
    char            SerNo[64]{};                                          // offset 0
    unsigned char   hwVer = 0;                                            // offset 64
    sdrplay_api_TunerSelectT tuner = sdrplay_api_Tuner_A;                 // offset 68
    sdrplay_api_RspDuoModeT  rspDuoMode = sdrplay_api_RspDuoMode_Unknown; // offset 72
    unsigned char   devAvail = 0;                                         // offset 76 (SDK 'valid')
    double          rspDuoSampleFreq = 0.0;                               // offset 80
    void*           dev = nullptr;                                        // offset 88
};

// Tuner parameter sub-structure
struct sdrplay_api_RfFreqT {
    double rfHz = 0.0;
};

// Gain parameters for a tuner channel
struct sdrplay_api_GainValuesT {
    float curr = 0.0f;
    float max  = 0.0f;
    float min  = 0.0f;
};

struct sdrplay_api_GainT {
    int   gRdB = 40;             // Gain reduction in dB (20-59)
    int   LNAstate = 4;          // LNA state (0-8)
    int   syncUpdate = 0;
    int   minGr = 20;
    sdrplay_api_GainValuesT gainVals{};
};

// Decimation control parameters
struct sdrplay_api_DecimationT {
    unsigned char enable = 0;            // 0 = disabled, 1 = enabled
    unsigned char decimationFactor = 1;  // 1, 2, 4, 8, 16, 32
    unsigned char wideBandSignal = 0;
};

// RSP2-specific tuner parameters
struct sdrplay_api_Rsp2TunerParamsT {
    unsigned char biasTEnable = 0;
    sdrplay_api_Rsp2_AntennaSelectT antennaSel = sdrplay_api_Rsp2_ANTENNA_A;
    unsigned char amPortSel = 0;    // 0 = normal, 1 = Hi-Z
};

// RSPduo-specific tuner parameters
struct sdrplay_api_RspDuoTunerParamsT {
    unsigned char biasTEnable = 0;
    sdrplay_api_TunerSelectT tuner1AmPortSel = sdrplay_api_Tuner_A;
};

struct sdrplay_api_TunerParamsT {
    sdrplay_api_RfFreqT rfFreq{};
    sdrplay_api_GainT   gain{};
};

// Receive channel parameters
struct sdrplay_api_RxChannelParamsT {
    sdrplay_api_TunerParamsT        tunerParams{};
    sdrplay_api_DecimationT         decimation{};
    sdrplay_api_Rsp2TunerParamsT    rsp2TunerParams{};
    sdrplay_api_RspDuoTunerParamsT  rspDuoTunerParams{};
};

// Device-level sampling frequency
struct sdrplay_api_FsFreqT {
    double fsHz = 0.0;
};

// Device-level parameters
struct sdrplay_api_DevParamsT {
    sdrplay_api_FsFreqT fsFreq{};
};

// Top-level device params structure returned by GetDeviceParams
struct sdrplay_api_DeviceParamsT {
    sdrplay_api_DevParamsT*        devParams = nullptr;
    sdrplay_api_RxChannelParamsT*  rxChannelA = nullptr;
};
