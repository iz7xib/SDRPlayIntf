#pragma once
// rsp_device.h - RSP Device Manager for SDRPlayIntf DLL
// Handles device enumeration, selection, configuration (antenna, gain, decimation),
// and lifecycle. Uses ISdrplayApi for dependency injection.

#include "../SDRplayStreaming/isdrplay_api.h"
#include "../SDRplayStreaming/sdrplay_api_types.h"
#include "ini_config.h"
#include "skimsrv_types.h"

// Result codes for device open/select operations
enum class RspDeviceResult {
    Success,
    OpenFailed,
    GetDevicesFailed,
    NoCompatibleDevice,
    SerialNotFound,
    SelectDeviceFailed,
    GetDeviceParamsFailed,
    InitFailed
};

// Clamp gain reduction to [20, 59]
inline int clampGainReduction(int value) {
    if (value < 20) return 20;
    if (value > 59) return 59;
    return value;
}

// Clamp LNA state to [0, 8]
inline int clampLnaState(int value) {
    if (value < 0) return 0;
    if (value > 8) return 8;
    return value;
}

// Opens the SDRPlay API, enumerates devices, and selects the appropriate one.
// On success, outDevice is populated with the selected device structure.
// On failure, all partially-acquired resources are released before returning.
//
// Device selection logic:
//   - If config.rspSerial is non-empty, selects the device with matching serial
//   - Otherwise, selects the first available RSP2 (hwVer=2) or RSPduo (hwVer=5)
//
// Error reporting via pErrorProc callback (if non-null).
RspDeviceResult openAndSelectDevice(
    ISdrplayApi* api,
    const IniConfig& config,
    sdrplay_api_DeviceT& outDevice,
    PErrorProcFunc pErrorProc = nullptr);

// Configures the selected device parameters:
//   - Native sample rate and decimation factor based on rateID
//   - RSP2 antenna port (Antenna_A, Antenna_B, Hi_Z) and HiZ enable
//   - RSPduo Tuner A selection
//   - Gain reduction and LNA state (clamped to valid ranges)
//
// Returns true on success. On failure, does not release resources (caller's responsibility).
// outParams is set to the device parameters structure on success.
bool configureDevice(
    ISdrplayApi* api,
    sdrplay_api_DeviceT& device,
    sdrplay_api_DeviceParamsT*& outParams,
    const IniConfig& config,
    int rateID);

