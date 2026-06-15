#pragma once
// sdrplay_sdk_bridge.h - Bridge to the real SDRplay SDK
// Declares plain-C functions (no SDK types in signature) that internally
// use the real <sdrplay_api.h> structures. This isolates the real SDK
// header from our stub types to avoid redefinition conflicts.

extern "C" {

// Configure the device using the real SDK parameter structures.
// getDeviceParamsFn: function pointer to sdrplay_api_GetDeviceParams (from GetProcAddress)
// Returns 1 on success, 0 on failure.
int sdkConfigureDevice(void* getDeviceParamsFn,
                       void* dev,
                       unsigned char hwVer,
                       double nativeRate,
                       int decimationFactor,
                       int gainReduction,
                       int lnaState,
                       int antenna,
                       int hiZ,
                       double freqHz);

// Update the RF frequency using the real SDK structures.
// getDeviceParamsFn: pointer to sdrplay_api_GetDeviceParams
// updateFn: pointer to sdrplay_api_Update
// Returns 1 on success, 0 on failure.
int sdkSetFrequency(void* getDeviceParamsFn,
                    void* updateFn,
                    void* dev,
                    unsigned char hwVer,
                    double freqHz);

// Initialize streaming using the real SDK callback structure.
// initFn: pointer to sdrplay_api_Init
// getLastErrorFn: pointer to sdrplay_api_GetLastError (for diagnostics, may be null)
// streamCb: pointer to the stream callback (our streamACallback, compatible signature)
// cbContext: user context passed to callbacks
// errMsg/errMsgLen: buffer to receive the detailed error message
// Returns 1 on success, 0 on failure (and writes the error code to *errOut).
int sdkInitStreaming(void* initFn,
                     void* getLastErrorFn,
                     void* dev,
                     void* deviceStruct,
                     void* streamCb,
                     void* cbContext,
                     int* errOut,
                     char* errMsg,
                     int errMsgLen);

} // extern "C"
