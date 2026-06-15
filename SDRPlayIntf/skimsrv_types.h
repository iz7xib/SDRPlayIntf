#pragma once
// skimsrv_types.h - SkimSrv interface types and internal DLL state definitions
// Defines the structures expected by CW Skimmer Server (SkimSrv) and internal
// state for the SDRPlayIntf DLL.

#include <vector>
#include <atomic>
#include <string>

#include <windows.h>

#include "../SDRplayStreaming/sdrplay_api_types.h"

// Forward declarations
struct ISdrplayApi;
struct IniConfig;

// ---------------------------------------------------------------------------
// SkimSrv Interface Structures
// ---------------------------------------------------------------------------

// Complex IQ sample as delivered to SkimSrv
#pragma pack(push, 16)
typedef struct { float Re, Im; } Cmplx;
typedef Cmplx *CmplxA;
typedef CmplxA *CmplxAA;
#pragma pack(pop)

// Device information structure populated by GetSdrInfo
struct SdrInfo {
    char   *DeviceName;             // Pointer to null-terminated device name
    int     MaxRecvCount;           // Maximum virtual receivers
    float   ExactRates[3];          // {48000.0f, 96000.0f, 192000.0f}
};
typedef SdrInfo* PSdrInfo;

// Callback types provided by SkimSrv
typedef void (__stdcall *PIQProcFunc)(int RxHandle, CmplxAA Data);
typedef void (__stdcall *PAudioProcFunc)(int RxHandle, CmplxA InIq, CmplxA OutLR, int OutCount);
typedef void (__stdcall *PStatusBitProcFunc)(int RxHandle, unsigned char Bits);
typedef void (__stdcall *PLoadProgressProcFunc)(int RxHandle, int Current, int Total);
typedef void (__stdcall *PErrorProcFunc)(int RxHandle, char *ErrText);

// Settings structure passed to StartRx
struct SdrSettings {
    int                     THandle;
    int                     RecvCount;      // Number of virtual receivers
    int                     RateID;         // 0=48K, 1=96K, 2=192K
    BOOL                    LowLatency;     // 32-bit boolean

    PIQProcFunc             pIQProc;
    PAudioProcFunc          pAudioProc;
    PStatusBitProcFunc      pStatusBitProc;
    PLoadProgressProcFunc   pLoadProgressProc;
    PErrorProcFunc          pErrorProc;
};
typedef SdrSettings* PSdrSettings;

// ---------------------------------------------------------------------------
// DLL Internal State
// ---------------------------------------------------------------------------

// DLL lifecycle state machine
enum class DllState {
    Idle,           // DLL loaded, no API session
    Configured,     // GetSdrInfo called, INI read
    Streaming,      // StartRx active, Callback_Thread running
    Error           // Unrecoverable error occurred
};

// Per-receiver block accumulation buffer
struct ReceiverBlock {
    std::vector<Cmplx>  buffer;         // capacity = BlockSize
    int                 writeIndex = 0;  // current fill position
    int                 frequency = 0;   // center frequency in Hz
};

// Global DLL state (singleton per process)
struct SkimIntfState {
    DllState                    state = DllState::Idle;
    IniConfig*                  config = nullptr;       // Owned elsewhere; set after INI load
    ISdrplayApi*                api = nullptr;
    sdrplay_api_DeviceT         device{};
    sdrplay_api_DeviceParamsT*  deviceParams = nullptr;

    // SkimSrv callbacks
    PIQProcFunc                 pIQProc = nullptr;
    PErrorProcFunc              pErrorProc = nullptr;
    int                         tHandle = 0;

    // Receiver configuration
    int                         recvCount = 0;
    int                         rateID = 0;
    int                         sampleRate = 48000;
    int                         blockSize = 512;
    int                         swDecimation = 1;   // Software decimation factor
    int                         swDecimCounter = 0; // Counts samples for SW decimation

    // Per-receiver block buffers
    std::vector<ReceiverBlock>  receivers;

    // Rotation state
    int                         activeReceiver = 0;
    HANDLE                      rotationTimer = nullptr;
    HANDLE                      timerQueue = nullptr;
    std::atomic<bool>           settling{false};
    int                         settlingCountdown = 0;

    // Synchronization
    CRITICAL_SECTION            csCallback;     // Protects block delivery
    CRITICAL_SECTION            csRotation;     // Protects frequency state
    std::atomic<bool>           stopRequested{false};
};

// ---------------------------------------------------------------------------
// Decimation Configuration Table
// ---------------------------------------------------------------------------

// Maps RateID to native sample rate, decimation factor, and output block size.
// Native rate / decimation factor = output rate
// BlockSize = output rate / 93.75 (BLOCKS_PER_SEC)
struct DecimationConfig {
    int outputRate;         // Target output sample rate (Hz)
    int nativeRate;         // Hardware native sample rate (Hz)
    int sdkDecimation;      // SDK decimation factor (must be 1,2,4,8,16,32)
    int swDecimation;       // Additional software decimation factor applied in callback
    int blockSize;          // outputRate / 93.75
};

// Decimation table indexed by RateID (0, 1, 2)
// SDK decimation is capped at 32 (max supported). For 48 kHz we use SDK decim 32
// (-> 96 kHz) plus software decimation by 2.
// RateID 0: 48,000  Hz  = 3072000 / 32 (SDK) / 2 (SW)
// RateID 1: 96,000  Hz  = 3072000 / 32 (SDK)
// RateID 2: 192,000 Hz  = 3072000 / 16 (SDK)
constexpr int DECIMATION_TABLE_SIZE = 3;

inline const DecimationConfig DECIMATION_TABLE[DECIMATION_TABLE_SIZE] = {
    { 48000,  3072000, 32, 2, 512  },   // RateID 0
    { 96000,  3072000, 32, 1, 1024 },   // RateID 1
    { 192000, 3072000, 16, 1, 2048 },   // RateID 2
};

// Blocks delivered per second per virtual receiver
constexpr double BLOCKS_PER_SEC = 93.75;
