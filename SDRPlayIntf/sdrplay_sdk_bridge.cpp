// sdrplay_sdk_bridge.cpp - Bridge implementation using the REAL SDRplay SDK header.
// This file includes ONLY <sdrplay_api.h> (not our stub types) to avoid conflicts.
// It receives function pointers (resolved via GetProcAddress) and uses the real
// SDK parameter structures with correct memory layout.

#include "sdrplay_sdk_bridge.h"
#include <sdrplay_api.h>
#include <cstdio>
#include "debug_log.h"

// Function pointer types matching the real SDK
typedef sdrplay_api_ErrT (*GetDeviceParams_t)(HANDLE, sdrplay_api_DeviceParamsT**);
typedef sdrplay_api_ErrT (*Update_t)(HANDLE, sdrplay_api_TunerSelectT,
                                     sdrplay_api_ReasonForUpdateT,
                                     sdrplay_api_ReasonForUpdateExtension1T);
typedef sdrplay_api_ErrT (*Init_t)(HANDLE, sdrplay_api_CallbackFnsT*, void*);
typedef sdrplay_api_ErrorInfoT* (*GetLastError_t)(sdrplay_api_DeviceT*);

// Stream callback type compatible with our streamACallback.
typedef void (*StreamCb_t)(short*, short*, sdrplay_api_StreamCbParamsT*,
                           unsigned int, unsigned int, void*);

// Minimal event callback - required by the SDK (must be non-null).
static void __cdecl bridgeEventCallback(sdrplay_api_EventT /*eventId*/,
                                        sdrplay_api_TunerSelectT /*tuner*/,
                                        sdrplay_api_EventParamsT* /*params*/,
                                        void* /*cbContext*/)
{
    // No-op: we don't need to handle events for basic streaming.
}

extern "C" {

int sdkConfigureDevice(void* getDeviceParamsFn,
                       void* dev,
                       unsigned char hwVer,
                       double nativeRate,
                       int decimationFactor,
                       int gainReduction,
                       int lnaState,
                       int antenna,
                       int hiZ,
                       double freqHz)
{
    GetDeviceParams_t getParams = reinterpret_cast<GetDeviceParams_t>(getDeviceParamsFn);
    if (!getParams || !dev)
        return 0;

    sdrplay_api_DeviceParamsT* devparams = nullptr;
    sdrplay_api_ErrT ret = getParams(dev, &devparams);
    if (ret != sdrplay_api_Success || devparams == nullptr)
        return 0;

    // Device-level: native sample rate
    if (devparams->devParams) {
        devparams->devParams->fsFreq.fsHz = nativeRate;
    }

    // Channel A parameters
    sdrplay_api_RxChannelParamsT* chParams = devparams->rxChannelA;
    if (!chParams)
        return 0;

    // Frequency
    chParams->tunerParams.rfFreq.rfHz = freqHz;

    // Bandwidth and IF
    chParams->tunerParams.bwType = sdrplay_api_BW_0_200;
    chParams->tunerParams.ifType = sdrplay_api_IF_Zero;

    // Gain
    chParams->tunerParams.gain.gRdB = gainReduction;
    chParams->tunerParams.gain.LNAstate = (unsigned char)lnaState;
    chParams->tunerParams.gain.minGr = sdrplay_api_NORMAL_MIN_GR;

    // AGC - match JR8PPG (AGC with 5Hz loop bandwidth)
    chParams->ctrlParams.agc.enable = sdrplay_api_AGC_5HZ;

    // Decimation
    chParams->ctrlParams.decimation.enable = 1;
    chParams->ctrlParams.decimation.decimationFactor = (unsigned char)decimationFactor;
    chParams->ctrlParams.decimation.wideBandSignal = 0;

    // NOTE: Do NOT set adsbMode - leave the SDK default. Setting ADSB_DECIMATION
    // forces ADS-B mode which requires specific sample rates and breaks normal RX.

    // Hardware-specific antenna/port configuration
    if (hwVer == SDRPLAY_RSP2_ID) {
        chParams->rsp2TunerParams.antennaSel =
            (antenna == 1) ? sdrplay_api_Rsp2_ANTENNA_B : sdrplay_api_Rsp2_ANTENNA_A;
        chParams->rsp2TunerParams.amPortSel =
            (hiZ != 0) ? sdrplay_api_Rsp2_AMPORT_1 : sdrplay_api_Rsp2_AMPORT_2;
    }
    else if (hwVer == SDRPLAY_RSPduo_ID) {
        chParams->rspDuoTunerParams.tuner1AmPortSel =
            (hiZ != 0) ? sdrplay_api_RspDuo_AMPORT_1 : sdrplay_api_RspDuo_AMPORT_2;
    }

    return 1;
}

int sdkSetFrequency(void* getDeviceParamsFn,
                    void* updateFn,
                    void* dev,
                    unsigned char hwVer,
                    double freqHz)
{
    GetDeviceParams_t getParams = reinterpret_cast<GetDeviceParams_t>(getDeviceParamsFn);
    Update_t update = reinterpret_cast<Update_t>(updateFn);
    if (!getParams || !update || !dev)
        return 0;

    sdrplay_api_DeviceParamsT* devparams = nullptr;
    sdrplay_api_ErrT ret = getParams(dev, &devparams);
    if (ret != sdrplay_api_Success || devparams == nullptr)
        return 0;

    if (!devparams->rxChannelA)
        return 0;

    devparams->rxChannelA->tunerParams.rfFreq.rfHz = freqHz;

    ret = update(dev, sdrplay_api_Tuner_A,
                 sdrplay_api_Update_Tuner_Frf,
                 sdrplay_api_Update_Ext1_None);

    return (ret == sdrplay_api_Success) ? 1 : 0;
}

int sdkInitStreaming(void* initFn,
                     void* getLastErrorFn,
                     void* dev,
                     void* deviceStruct,
                     void* streamCb,
                     void* cbContext,
                     int* errOut,
                     char* errMsg,
                     int errMsgLen)
{
    Init_t initfunc = reinterpret_cast<Init_t>(initFn);
    if (!initfunc || !dev) {
        if (errOut) *errOut = -1;
        return 0;
    }

    sdrplay_api_CallbackFnsT cbFns;
    cbFns.StreamACbFn = reinterpret_cast<StreamCb_t>(streamCb);
    cbFns.StreamBCbFn = nullptr;
    cbFns.EventCbFn = bridgeEventCallback;  // Required by SDK - must be non-null

    debugLog("bridge: calling sdrplay_api_Init...");
    sdrplay_api_ErrT ret = initfunc(dev, &cbFns, cbContext);
    debugLog("bridge: sdrplay_api_Init returned %d", (int)ret);
    if (errOut) *errOut = static_cast<int>(ret);

    // On failure, retrieve detailed error info
    if (ret != sdrplay_api_Success && errMsg && errMsgLen > 0) {
        errMsg[0] = '\0';
        GetLastError_t getLastErr = reinterpret_cast<GetLastError_t>(getLastErrorFn);
        if (getLastErr) {
            // Use the real device struct pointer if available, else NULL.
            sdrplay_api_DeviceT* devStruct = reinterpret_cast<sdrplay_api_DeviceT*>(deviceStruct);
            sdrplay_api_ErrorInfoT* info = getLastErr(devStruct);
            if (info) {
                _snprintf_s(errMsg, errMsgLen, _TRUNCATE,
                            "%s (in %s, line %d)", info->message, info->function, info->line);
            }
        }
    }

    return (ret == sdrplay_api_Success) ? 1 : 0;
}

} // extern "C"
