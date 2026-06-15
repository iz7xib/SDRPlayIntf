#pragma once
// sdrplay_api_real.h - Real implementation of ISdrplayApi
// Forwards all calls to the actual SDRplay API v3.x SDK functions.
// Requires the SDRplay API SDK to be installed and sdrplay_api.lib linked.

#include "isdrplay_api.h"

/// Production implementation that forwards to the real sdrplay_api.h functions.
/// When the SDRplay SDK is not available (e.g., CI builds), the .cpp file can
/// be compiled with SDRPLAY_API_STUB defined to provide no-op stubs.
class SdrplayApiReal : public ISdrplayApi {
public:
    SdrplayApiReal() = default;
    ~SdrplayApiReal() override = default;

    sdrplay_api_ErrT Open() override;
    sdrplay_api_ErrT Close() override;
    sdrplay_api_ErrT ApiVersion(float* ver) override;
    sdrplay_api_ErrT GetDevices(sdrplay_api_DeviceT* devs,
                                unsigned int* ndevs,
                                unsigned int maxDevs) override;
    sdrplay_api_ErrT SelectDevice(sdrplay_api_DeviceT* dev) override;
    sdrplay_api_ErrT GetDeviceParams(sdrplay_api_DeviceT* dev,
                                     sdrplay_api_DeviceParamsT** params) override;
    bool ConfigureDevice(void* dev, unsigned char hwVer,
                         double nativeRate, int decimationFactor,
                         int gainReduction, int lnaState,
                         int antenna, int hiZ, double freqHz) override;
    bool SetFrequencyHz(void* dev, double freqHz) override;
    sdrplay_api_ErrT Init(void* dev,
                          sdrplay_api_CallbackFnsT* callbackFns,
                          void* cbContext) override;
    sdrplay_api_ErrT Uninit(void* dev) override;
    sdrplay_api_ErrT ReleaseDevice(sdrplay_api_DeviceT* dev) override;
};
