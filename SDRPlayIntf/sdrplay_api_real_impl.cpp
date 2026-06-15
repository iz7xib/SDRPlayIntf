// sdrplay_api_real_impl.cpp - Real SDRplay API implementation via LoadLibrary
// Dynamically loads sdrplay_api.dll and resolves function pointers at runtime.
// This avoids type conflicts between our stub types and the real SDK headers.

#include "../SDRplayStreaming/sdrplay_api_real.h"
#include "debug_log.h"
#include "sdrplay_sdk_bridge.h"
#include <windows.h>
#include <cstring>

// Function pointer types matching the SDRplay API v3.x
typedef int (*pfn_sdrplay_api_Open)();
typedef int (*pfn_sdrplay_api_Close)();
typedef int (*pfn_sdrplay_api_ApiVersion)(float*);
typedef int (*pfn_sdrplay_api_GetDevices)(void*, unsigned int*, unsigned int);
typedef int (*pfn_sdrplay_api_SelectDevice)(void*);
typedef int (*pfn_sdrplay_api_GetDeviceParams)(void*, void**);
typedef int (*pfn_sdrplay_api_Init)(void*, void*, void*);
typedef int (*pfn_sdrplay_api_Uninit)(void*);
typedef int (*pfn_sdrplay_api_ReleaseDevice)(void*);

// Module handle and function pointers
static HMODULE s_hApiDll = nullptr;
static pfn_sdrplay_api_Open           s_Open = nullptr;
static pfn_sdrplay_api_Close          s_Close = nullptr;
static pfn_sdrplay_api_ApiVersion     s_ApiVersion = nullptr;
static pfn_sdrplay_api_GetDevices     s_GetDevices = nullptr;
static pfn_sdrplay_api_SelectDevice   s_SelectDevice = nullptr;
static pfn_sdrplay_api_GetDeviceParams s_GetDeviceParams = nullptr;
static pfn_sdrplay_api_Init           s_Init = nullptr;
static pfn_sdrplay_api_Uninit         s_Uninit = nullptr;
static pfn_sdrplay_api_ReleaseDevice  s_ReleaseDevice = nullptr;

// Additional API functions needed for proper device management
typedef int (*pfn_sdrplay_api_LockDeviceApi)();
typedef int (*pfn_sdrplay_api_UnlockDeviceApi)();
typedef int (*pfn_sdrplay_api_Update)(void*, int, int, int);

static pfn_sdrplay_api_LockDeviceApi   s_LockDeviceApi = nullptr;
static pfn_sdrplay_api_UnlockDeviceApi s_UnlockDeviceApi = nullptr;
static pfn_sdrplay_api_Update          s_Update = nullptr;
typedef void* (*pfn_sdrplay_api_GetLastError)(void*);
static pfn_sdrplay_api_GetLastError    s_GetLastError = nullptr;
typedef const char* (*pfn_sdrplay_api_GetErrorString)(int);
static pfn_sdrplay_api_GetErrorString  s_GetErrorString = nullptr;

// Cache the last selected device struct pointer (for GetLastError diagnostics)
static sdrplay_api_DeviceT* s_lastSelectedDevice = nullptr;

static bool ensureLoaded()
{
    if (s_hApiDll)
        return true;

    // Try loading from default search path first
    s_hApiDll = LoadLibraryA("sdrplay_api.dll");

    // If not found, try the standard installation path for x86
    if (!s_hApiDll) {
        s_hApiDll = LoadLibraryA("C:\\Program Files\\SDRplay\\API\\x86\\sdrplay_api.dll");
    }

    if (!s_hApiDll) {
        debugLog("sdrplay_api_real: Failed to load sdrplay_api.dll, error=%lu", GetLastError());
        return false;
    }

    s_Open = (pfn_sdrplay_api_Open)GetProcAddress(s_hApiDll, "sdrplay_api_Open");
    s_Close = (pfn_sdrplay_api_Close)GetProcAddress(s_hApiDll, "sdrplay_api_Close");
    s_ApiVersion = (pfn_sdrplay_api_ApiVersion)GetProcAddress(s_hApiDll, "sdrplay_api_ApiVersion");
    s_GetDevices = (pfn_sdrplay_api_GetDevices)GetProcAddress(s_hApiDll, "sdrplay_api_GetDevices");
    s_SelectDevice = (pfn_sdrplay_api_SelectDevice)GetProcAddress(s_hApiDll, "sdrplay_api_SelectDevice");
    s_GetDeviceParams = (pfn_sdrplay_api_GetDeviceParams)GetProcAddress(s_hApiDll, "sdrplay_api_GetDeviceParams");
    s_Init = (pfn_sdrplay_api_Init)GetProcAddress(s_hApiDll, "sdrplay_api_Init");
    s_Uninit = (pfn_sdrplay_api_Uninit)GetProcAddress(s_hApiDll, "sdrplay_api_Uninit");
    s_ReleaseDevice = (pfn_sdrplay_api_ReleaseDevice)GetProcAddress(s_hApiDll, "sdrplay_api_ReleaseDevice");

    if (!s_Open || !s_Close || !s_GetDevices || !s_SelectDevice ||
        !s_GetDeviceParams || !s_Init || !s_Uninit || !s_ReleaseDevice) {
        debugLog("sdrplay_api_real: Failed to resolve one or more API functions");
        FreeLibrary(s_hApiDll);
        s_hApiDll = nullptr;
        return false;
    }

    // Optional but important functions
    s_LockDeviceApi = (pfn_sdrplay_api_LockDeviceApi)GetProcAddress(s_hApiDll, "sdrplay_api_LockDeviceApi");
    s_UnlockDeviceApi = (pfn_sdrplay_api_UnlockDeviceApi)GetProcAddress(s_hApiDll, "sdrplay_api_UnlockDeviceApi");
    s_Update = (pfn_sdrplay_api_Update)GetProcAddress(s_hApiDll, "sdrplay_api_Update");
    s_GetLastError = (pfn_sdrplay_api_GetLastError)GetProcAddress(s_hApiDll, "sdrplay_api_GetLastError");
    s_GetErrorString = (pfn_sdrplay_api_GetErrorString)GetProcAddress(s_hApiDll, "sdrplay_api_GetErrorString");

    debugLog("sdrplay_api_real: sdrplay_api.dll loaded successfully");
    return true;
}

sdrplay_api_ErrT SdrplayApiReal::Open() {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    sdrplay_api_ErrT err = static_cast<sdrplay_api_ErrT>(s_Open());
    debugLog("sdrplay_api_Open() returned %d", static_cast<int>(err));
    return err;
}

sdrplay_api_ErrT SdrplayApiReal::Close() {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    return static_cast<sdrplay_api_ErrT>(s_Close());
}

sdrplay_api_ErrT SdrplayApiReal::ApiVersion(float* ver) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    return static_cast<sdrplay_api_ErrT>(s_ApiVersion(ver));
}

sdrplay_api_ErrT SdrplayApiReal::GetDevices(sdrplay_api_DeviceT* devs,
                                            unsigned int* ndevs,
                                            unsigned int maxDevs) {
    if (!ensureLoaded()) return sdrplay_api_Fail;

    // Lock the device API before enumeration (required by SDK)
    if (s_LockDeviceApi) {
        s_LockDeviceApi();
    }

    // Our sdrplay_api_DeviceT now matches the SDK v3.15 layout exactly,
    // so we can pass our struct array directly.
    unsigned int sdkNdevs = 0;
    int ret = s_GetDevices(devs, &sdkNdevs, maxDevs);
    debugLog("sdrplay_api_GetDevices() returned %d, found %u devices", ret, sdkNdevs);

    if (s_UnlockDeviceApi) s_UnlockDeviceApi();

    if (ndevs) *ndevs = sdkNdevs;
    return static_cast<sdrplay_api_ErrT>(ret);
}

sdrplay_api_ErrT SdrplayApiReal::SelectDevice(sdrplay_api_DeviceT* dev) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    s_lastSelectedDevice = dev;  // Cache for GetLastError diagnostics
    return static_cast<sdrplay_api_ErrT>(s_SelectDevice(dev));
}

sdrplay_api_ErrT SdrplayApiReal::GetDeviceParams(sdrplay_api_DeviceT* dev,
                                                  sdrplay_api_DeviceParamsT** params) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    return static_cast<sdrplay_api_ErrT>(s_GetDeviceParams(dev->dev, reinterpret_cast<void**>(params)));
}

bool SdrplayApiReal::ConfigureDevice(void* dev, unsigned char hwVer,
                                     double nativeRate, int decimationFactor,
                                     int gainReduction, int lnaState,
                                     int antenna, int hiZ, double freqHz) {
    if (!ensureLoaded()) return false;
    int ok = sdkConfigureDevice(reinterpret_cast<void*>(s_GetDeviceParams),
                                dev, hwVer, nativeRate, decimationFactor,
                                gainReduction, lnaState, antenna, hiZ, freqHz);
    debugLog("ConfigureDevice via SDK bridge returned %d", ok);
    return ok != 0;
}

bool SdrplayApiReal::SetFrequencyHz(void* dev, double freqHz) {
    if (!ensureLoaded()) return false;
    if (!s_Update) {
        debugLog("SetFrequencyHz: sdrplay_api_Update not available");
        return false;
    }
    int ok = sdkSetFrequency(reinterpret_cast<void*>(s_GetDeviceParams),
                             reinterpret_cast<void*>(s_Update),
                             dev, 2 /*hwVer unused in bridge*/, freqHz);
    return ok != 0;
}

sdrplay_api_ErrT SdrplayApiReal::Init(void* dev,
                                      sdrplay_api_CallbackFnsT* callbackFns,
                                      void* cbContext) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    // Use the bridge to build the real SDK callback struct (with required EventCbFn)
    // and call Init. Extract our stream callback from the passed struct.
    void* streamCb = callbackFns ? reinterpret_cast<void*>(callbackFns->StreamACbFn) : nullptr;
    int err = 0;
    char errMsg[1024] = {};
    debugLog("Init: about to call sdkInitStreaming (dev=%p, streamCb=%p, ctx=%p)",
             dev, streamCb, cbContext);
    int ok = sdkInitStreaming(reinterpret_cast<void*>(s_Init),
                              reinterpret_cast<void*>(s_GetLastError),
                              dev,
                              reinterpret_cast<void*>(s_lastSelectedDevice),
                              streamCb, cbContext, &err, errMsg, sizeof(errMsg));
    debugLog("sdkInitStreaming returned ok=%d, err=%d", ok, err);
    if (!ok) {
        if (s_GetErrorString) {
            const char* es = s_GetErrorString(err);
            debugLog("sdrplay_api_Init error string: %s", es ? es : "(null)");
        }
        if (errMsg[0]) {
            debugLog("sdrplay_api_Init error detail: %s", errMsg);
        }
    }
    return static_cast<sdrplay_api_ErrT>(err);
}

sdrplay_api_ErrT SdrplayApiReal::Uninit(void* dev) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    return static_cast<sdrplay_api_ErrT>(s_Uninit(dev));
}

sdrplay_api_ErrT SdrplayApiReal::ReleaseDevice(sdrplay_api_DeviceT* dev) {
    if (!ensureLoaded()) return sdrplay_api_Fail;
    return static_cast<sdrplay_api_ErrT>(s_ReleaseDevice(dev));
}
