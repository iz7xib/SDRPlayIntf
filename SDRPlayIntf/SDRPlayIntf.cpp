// SDRPlayIntf.cpp - Exported DLL functions for SkimSrv hardware interface
// Implements the 6 __stdcall functions expected by CW Skimmer Server and wires
// together the internal components: INI config, RSP device manager, streaming
// engine, frequency rotator, and debug logger.

#include <windows.h>
#include <cstring>

#include "skimsrv_types.h"
#include "ini_config.h"
#include "rsp_device.h"
#include "streaming_engine.h"
#include "freq_rotator.h"
#include "debug_log.h"
#include "../SDRplayStreaming/sdrplay_api_real.h"
#include "../SDRplayStreaming/isdrplay_api.h"

// ---------------------------------------------------------------------------
// Global State
// ---------------------------------------------------------------------------

// DLL module handle, captured in DllMain for INI path resolution
static HMODULE g_hDll = nullptr;

// INI configuration loaded at DLL attach
static IniConfig g_config;

// Real SDRPlay API implementation (production)
static SdrplayApiReal g_realApi;

// Global DLL state singleton
static SkimIntfState g_state;

// Maximum number of virtual receivers reported to SkimSrv.
// This is a fixed upper bound; the actual number is set by StartRx.
static constexpr int MAX_RECV_COUNT = 24;

// ---------------------------------------------------------------------------
// DllMain
// ---------------------------------------------------------------------------

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID /*lpReserved*/)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        g_hDll = hModule;
        // Load INI configuration
        g_config = loadIniConfig(g_hDll);
        // Initialize debug logger (no-op if debug is false)
        debugLogInit(g_hDll, g_config.debug);
        debugLog("DllMain: DLL_PROCESS_ATTACH");
        // Set up global state references
        g_state.config = &g_config;
        g_state.api = &g_realApi;
        g_state.state = DllState::Idle;
        break;

    case DLL_PROCESS_DETACH:
        debugLog("DllMain: DLL_PROCESS_DETACH");
        debugLogShutdown();
        break;

    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
        break;
    }
    return TRUE;
}

// ---------------------------------------------------------------------------
// Exported Functions (C linkage, __stdcall)
// ---------------------------------------------------------------------------

extern "C" {

// GetSdrInfo - Populate device information for SkimSrv
__declspec(dllexport) void __stdcall GetSdrInfo(PSdrInfo pInfo)
{
    if (!pInfo)
        return;

    debugLog("GetSdrInfo: called");

    // Populate device name (pointer to static string)
    static char display_name[64] = "SDRPlay RSP2";
    pInfo->DeviceName = display_name;

    // Maximum virtual receivers
    pInfo->MaxRecvCount = MAX_RECV_COUNT;

    // Exact sample rates: 48K, 96K, 192K (float, not double)
    pInfo->ExactRates[0] = 48000.0f;
    pInfo->ExactRates[1] = 96000.0f;
    pInfo->ExactRates[2] = 192000.0f;

    // Transition to Configured state (INI was read at DLL load)
    if (g_state.state == DllState::Idle)
        g_state.state = DllState::Configured;

    debugLog("GetSdrInfo: DeviceName=\"SDRPlay RSP2\", MaxRecvCount=%d, Rates=[48000, 96000, 192000]",
             MAX_RECV_COUNT);
}

// StartRx - Start streaming from the SDRPlay device
__declspec(dllexport) void __stdcall StartRx(PSdrSettings pSettings)
{
    // Null-check pSettings
    if (!pSettings)
    {
        debugLog("StartRx: pSettings is NULL, returning");
        return;
    }

    // If already streaming, return (idempotent)
    if (g_state.state == DllState::Streaming)
    {
        debugLog("StartRx: already streaming, returning");
        return;
    }

    debugLog("StartRx: called with RecvCount=%d, RateID=%d",
             pSettings->RecvCount, pSettings->RateID);

    // Step 1: Store callbacks from pSettings
    g_state.pIQProc = pSettings->pIQProc;
    g_state.pErrorProc = pSettings->pErrorProc;
    g_state.tHandle = pSettings->THandle;

    // Step 2: Store RecvCount and RateID (mask high bytes per JR8PPG)
    g_state.recvCount = pSettings->RecvCount;
    g_state.rateID = pSettings->RateID & 0xFF;

    // Step 3: Calculate sampleRate and blockSize from DECIMATION_TABLE
    int rateID = g_state.rateID;
    if (rateID < 0 || rateID >= DECIMATION_TABLE_SIZE)
        rateID = 0; // Default to RateID 0 if out of range

    g_state.sampleRate = DECIMATION_TABLE[rateID].outputRate;
    g_state.blockSize = DECIMATION_TABLE[rateID].blockSize;
    g_state.swDecimation = DECIMATION_TABLE[rateID].swDecimation;
    g_state.swDecimCounter = 0;

    debugLog("StartRx: sampleRate=%d, blockSize=%d", g_state.sampleRate, g_state.blockSize);

    // Step 4: Open API and select device
    RspDeviceResult devResult = openAndSelectDevice(
        g_state.api, g_config, g_state.device, g_state.pErrorProc);

    if (devResult != RspDeviceResult::Success)
    {
        debugLog("StartRx: openAndSelectDevice failed (result=%d)",
                 static_cast<int>(devResult));
        return;
    }

    // Step 5: Configure device (sample rate, decimation, gain, antenna)
    bool configured = configureDevice(
        g_state.api, g_state.device, g_state.deviceParams, g_config, rateID);

    if (!configured)
    {
        debugLog("StartRx: configureDevice failed, cleaning up");
        if (g_state.pErrorProc)
            g_state.pErrorProc(0, const_cast<char*>("Failed to configure SDRPlay device"));
        g_state.api->ReleaseDevice(&g_state.device);
        g_state.api->Close();
        return;
    }

    // Step 6: Initialize CRITICAL_SECTIONs
    InitializeCriticalSection(&g_state.csCallback);
    InitializeCriticalSection(&g_state.csRotation);

    // Step 7: Allocate receiver block buffers
    g_state.receivers.resize(g_state.recvCount);
    for (int i = 0; i < g_state.recvCount; ++i)
    {
        g_state.receivers[i].buffer.resize(g_state.blockSize);
        g_state.receivers[i].writeIndex = 0;
        g_state.receivers[i].frequency = 0;
    }
    g_state.activeReceiver = 0;

    debugLog("StartRx: allocated %d receiver buffers (blockSize=%d)",
             g_state.recvCount, g_state.blockSize);

    // Step 8: Set stopRequested = false
    g_state.stopRequested.store(false, std::memory_order_release);
    g_state.settling.store(false, std::memory_order_release);

    // Step 9: Initialize streaming engine
    streamingEngineInit(&g_state);

    // Step 10: Register streamACallback with SDRPlay API via Init()
    sdrplay_api_CallbackFnsT callbacks{};
    callbacks.StreamACbFn = streamACallback;
    callbacks.StreamBCbFn = nullptr;
    callbacks.GainChangeCbFn = nullptr;

    sdrplay_api_ErrT err = g_state.api->Init(
        g_state.device.dev, &callbacks, &g_state);

    if (err != sdrplay_api_Success)
    {
        debugLog("StartRx: sdrplay_api_Init failed (err=%d)", static_cast<int>(err));
        if (g_state.pErrorProc)
            g_state.pErrorProc(0, const_cast<char*>("Failed to initialize SDRPlay streaming"));

        // Cleanup on failure
        streamingEngineShutdown();
        g_state.receivers.clear();
        DeleteCriticalSection(&g_state.csRotation);
        DeleteCriticalSection(&g_state.csCallback);
        g_state.api->ReleaseDevice(&g_state.device);
        g_state.api->Close();
        return;
    }

    // Step 11: Set state = Streaming
    g_state.state = DllState::Streaming;
    debugLog("StartRx: streaming started successfully");

    // Step 12: If RecvCount > 1, start frequency rotation
    if (g_state.recvCount > 1)
    {
        startRotation(&g_state);
        debugLog("StartRx: frequency rotation started for %d receivers", g_state.recvCount);
    }
}

// StopRx - Stop streaming and release all resources
__declspec(dllexport) void __stdcall StopRx()
{
    // If not streaming, return (idempotent)
    if (g_state.state != DllState::Streaming)
    {
        debugLog("StopRx: not streaming, returning");
        return;
    }

    debugLog("StopRx: called");

    // Step 1: Stop rotation timer
    stopRotation(&g_state);

    // Step 2: Set stopRequested = true
    g_state.stopRequested.store(true, std::memory_order_release);

    // Step 3: Enter csCallback and leave (ensures any in-progress pIQProc completes)
    EnterCriticalSection(&g_state.csCallback);
    LeaveCriticalSection(&g_state.csCallback);

    // Step 4: Uninit API to stop streaming (Callback_Thread stops)
    sdrplay_api_ErrT err = g_state.api->Uninit(g_state.device.dev);
    if (err != sdrplay_api_Success)
    {
        debugLog("StopRx: Uninit returned error %d", static_cast<int>(err));
    }

    // Step 5: Release device
    g_state.api->ReleaseDevice(&g_state.device);

    // Step 6: Close API session
    g_state.api->Close();

    // Step 7: Shutdown streaming engine
    streamingEngineShutdown();

    // Step 8: Delete CRITICAL_SECTIONs
    DeleteCriticalSection(&g_state.csRotation);
    DeleteCriticalSection(&g_state.csCallback);

    // Step 9: Deallocate receiver buffers
    g_state.receivers.clear();
    g_state.receivers.shrink_to_fit();

    // Step 10: Reset state
    g_state.deviceParams = nullptr;
    g_state.pIQProc = nullptr;
    g_state.pErrorProc = nullptr;
    g_state.recvCount = 0;
    g_state.activeReceiver = 0;

    // Step 11: Transition to Configured state
    g_state.state = DllState::Configured;

    debugLog("StopRx: streaming stopped, state=Configured");
}

// SetRxFrequency - Store frequency for a virtual receiver
__declspec(dllexport) void __stdcall SetRxFrequency(int Frequency, int Receiver)
{
    debugLog("SetRxFrequency: freq=%d, receiver=%d", Frequency, Receiver);
    setRxFrequency(&g_state, Frequency, Receiver);
}

// SetCtrlBits - No-op (SDRPlay hardware does not use control bits)
__declspec(dllexport) void __stdcall SetCtrlBits(unsigned char /*Bits*/)
{
    // Intentional no-op per requirement 9.1
}

// ReadPort - Always returns 0 (SDRPlay hardware has no readable ports)
__declspec(dllexport) int __stdcall ReadPort(int /*PortNumber*/)
{
    // Always return 0 per requirement 9.2
    return 0;
}

} // extern "C"
