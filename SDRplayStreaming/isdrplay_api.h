#pragma once
// isdrplay_api.h - Virtual interface for SDRplay API dependency injection
// Allows unit and property tests to run without SDRplay hardware by substituting
// a mock implementation for the real SDK calls.

#include "sdrplay_api_types.h"

/// Callback function pointer types matching the SDRplay API v3.x signatures.
/// These are used by Init() to register the streaming and gain-change callbacks.
typedef void (*sdrplay_api_StreamCallback_t)(
    short* xi, short* xq,
    void* params,               // sdrplay_api_StreamCbParamsT* in real SDK
    unsigned int numSamples,
    unsigned int reset,
    void* cbContext);

typedef void (*sdrplay_api_GainCallback_t)(
    unsigned int gRdB,
    unsigned int lnaGRdB,
    void* cbContext);

/// Aggregated callback structure passed to Init().
struct sdrplay_api_CallbackFnsT {
    sdrplay_api_StreamCallback_t StreamACbFn = nullptr;
    sdrplay_api_StreamCallback_t StreamBCbFn = nullptr;
    sdrplay_api_GainCallback_t   GainChangeCbFn = nullptr;
};

/// Pure-virtual interface wrapping all SDRplay API v3.x functions used by this DLL.
/// The production code uses SdrplayApiReal; tests inject a mock implementation.
struct ISdrplayApi {
    virtual ~ISdrplayApi() = default;

    /// Opens an SDRplay API session (wraps sdrplay_api_Open).
    virtual sdrplay_api_ErrT Open() = 0;

    /// Closes the SDRplay API session (wraps sdrplay_api_Close).
    virtual sdrplay_api_ErrT Close() = 0;

    /// Retrieves the API version number (wraps sdrplay_api_ApiVersion).
    virtual sdrplay_api_ErrT ApiVersion(float* ver) = 0;

    /// Enumerates connected SDRplay devices (wraps sdrplay_api_GetDevices).
    /// @param devs     Output array of device structures.
    /// @param ndevs    Output: number of devices found.
    /// @param maxDevs  Maximum entries in devs array.
    virtual sdrplay_api_ErrT GetDevices(sdrplay_api_DeviceT* devs,
                                        unsigned int* ndevs,
                                        unsigned int maxDevs) = 0;

    /// Selects a device for use (wraps sdrplay_api_SelectDevice).
    virtual sdrplay_api_ErrT SelectDevice(sdrplay_api_DeviceT* dev) = 0;

    /// Retrieves device parameters after selection (wraps sdrplay_api_GetDeviceParams).
    virtual sdrplay_api_ErrT GetDeviceParams(sdrplay_api_DeviceT* dev,
                                             sdrplay_api_DeviceParamsT** params) = 0;

    /// High-level device configuration using the real SDK structures internally.
    /// Sets native sample rate, decimation, gain, antenna, HiZ for the given device.
    /// This avoids ABI mismatches between stub and real SDK parameter structs.
    /// @param dev            Opaque device handle.
    /// @param hwVer          Hardware version (2=RSP2, 5=RSPduo, etc).
    /// @param nativeRate     Native sample rate in Hz.
    /// @param decimationFactor  Decimation factor.
    /// @param gainReduction  Gain reduction in dB.
    /// @param lnaState       LNA state.
    /// @param antenna        Antenna selection (0=A, 1=B, 2=C).
    /// @param hiZ            HiZ enable (0/1).
    /// @param freqHz         Initial RF frequency in Hz.
    /// Returns true on success.
    virtual bool ConfigureDevice(void* dev, unsigned char hwVer,
                                 double nativeRate, int decimationFactor,
                                 int gainReduction, int lnaState,
                                 int antenna, int hiZ, double freqHz) {
        // Default: no-op success (used by mocks)
        (void)dev; (void)hwVer; (void)nativeRate; (void)decimationFactor;
        (void)gainReduction; (void)lnaState; (void)antenna; (void)hiZ; (void)freqHz;
        return true;
    }

    /// Updates the RF frequency on the device (wraps GetDeviceParams + Update).
    /// @param dev     Opaque device handle.
    /// @param freqHz  New RF frequency in Hz.
    /// Returns true on success.
    virtual bool SetFrequencyHz(void* dev, double freqHz) {
        (void)dev; (void)freqHz;
        return true;
    }

    /// Initializes streaming with callbacks (wraps sdrplay_api_Init).
    /// @param dev          Opaque device handle (from DeviceT.dev).
    /// @param callbackFns  Stream and gain-change callback functions.
    /// @param cbContext    User context pointer passed to callbacks.
    virtual sdrplay_api_ErrT Init(void* dev,
                                  sdrplay_api_CallbackFnsT* callbackFns,
                                  void* cbContext) = 0;

    /// Stops streaming and unregisters callbacks (wraps sdrplay_api_Uninit).
    /// @param dev  Opaque device handle.
    virtual sdrplay_api_ErrT Uninit(void* dev) = 0;

    /// Releases a previously selected device (wraps sdrplay_api_ReleaseDevice).
    virtual sdrplay_api_ErrT ReleaseDevice(sdrplay_api_DeviceT* dev) = 0;
};
