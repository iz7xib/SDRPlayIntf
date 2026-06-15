#include "rsp_device.h"
#include "debug_log.h"

#include <cstring>

// ---------------------------------------------------------------------------
// Internal helpers
// ---------------------------------------------------------------------------

// Find a device in the enumerated list matching the given serial number.
// Returns index into devs array, or -1 if not found.
static int findDeviceBySerial(const sdrplay_api_DeviceT* devs, unsigned int ndevs,
                              const char* serial)
{
    for (unsigned int i = 0; i < ndevs; ++i) {
        if (devs[i].devAvail && strcmp(devs[i].SerNo, serial) == 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Find the first available RSP2 (hwVer=2) or RSPduo (hwVer=5) device.
// Returns index into devs array, or -1 if none found.
static int findCompatibleDevice(const sdrplay_api_DeviceT* devs, unsigned int ndevs)
{
    for (unsigned int i = 0; i < ndevs; ++i) {
        debugLog("  Device[%d]: SerNo=%s, hwVer=%d, devAvail=%d",
                 i, devs[i].SerNo, devs[i].hwVer, devs[i].devAvail);
        if (!devs[i].devAvail)
            continue;
        // Accept any SDRplay device: RSP1(1), RSP1A(255), RSP2(2), RSPduo(5), RSPdx(4), RSPdxR2(6)
        if (devs[i].hwVer > 0) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// Report an error via the SkimSrv error callback if available.
static void reportError(PErrorProcFunc pErrorProc, const char* message)
{
    debugLog("ERROR: %s", message);
    if (pErrorProc) {
        pErrorProc(0, const_cast<char*>(message));
    }
}

// ---------------------------------------------------------------------------
// openAndSelectDevice
// ---------------------------------------------------------------------------

RspDeviceResult openAndSelectDevice(
    ISdrplayApi* api,
    const IniConfig& config,
    sdrplay_api_DeviceT& outDevice,
    PErrorProcFunc pErrorProc)
{
    if (!api) {
        reportError(pErrorProc, "ISdrplayApi pointer is null");
        return RspDeviceResult::OpenFailed;
    }

    // Step 1: Open API session
    sdrplay_api_ErrT err = api->Open();
    if (err != sdrplay_api_Success) {
        if (err == sdrplay_api_ServiceNotResponding) {
            reportError(pErrorProc, "SDRPlay API service not responding");
        } else {
            reportError(pErrorProc, "Failed to open SDRPlay API");
        }
        // Nothing to clean up after Open failure
        return RspDeviceResult::OpenFailed;
    }
    debugLog("SDRPlay API opened successfully");

    // Step 2: Enumerate devices
    sdrplay_api_DeviceT devs[SDRPLAY_MAX_DEVICES]{};
    unsigned int ndevs = 0;

    err = api->GetDevices(devs, &ndevs, SDRPLAY_MAX_DEVICES);
    if (err != sdrplay_api_Success) {
        reportError(pErrorProc, "Failed to enumerate SDRPlay devices");
        api->Close();
        return RspDeviceResult::GetDevicesFailed;
    }
    debugLog("Device enumeration: found %u device(s)", ndevs);

    // Step 3: Select device by serial or by hardware type
    int selectedIdx = -1;

    if (!config.rspSerial.empty()) {
        // Select by serial number
        selectedIdx = findDeviceBySerial(devs, ndevs, config.rspSerial.c_str());
        if (selectedIdx < 0) {
            char msg[128];
            _snprintf_s(msg, _TRUNCATE,
                "No SDRPlay device found with serial: %s", config.rspSerial.c_str());
            reportError(pErrorProc, msg);
            api->Close();
            return RspDeviceResult::SerialNotFound;
        }
        debugLog("Selected device by serial: %s (hwVer=%d)",
                 devs[selectedIdx].SerNo, devs[selectedIdx].hwVer);
    } else {
        // Select first available RSP2 or RSPduo
        selectedIdx = findCompatibleDevice(devs, ndevs);
        if (selectedIdx < 0) {
            reportError(pErrorProc, "No compatible RSP2 or RSPduo device available");
            api->Close();
            return RspDeviceResult::NoCompatibleDevice;
        }
        debugLog("Selected first compatible device: %s (hwVer=%d)",
                 devs[selectedIdx].SerNo, devs[selectedIdx].hwVer);
    }

    // Configure RSPduo-specific fields before SelectDevice
    if (devs[selectedIdx].hwVer == SDRPLAY_RSPduo_ID) {
        devs[selectedIdx].tuner = sdrplay_api_Tuner_A;
        devs[selectedIdx].rspDuoMode = sdrplay_api_RspDuoMode_Single_Tuner;
        debugLog("RSPduo: configured Tuner A, Single Tuner mode");
    }

    // Step 4: Select device
    err = api->SelectDevice(&devs[selectedIdx]);
    if (err != sdrplay_api_Success) {
        reportError(pErrorProc, "Failed to select SDRPlay device");
        api->Close();
        return RspDeviceResult::SelectDeviceFailed;
    }
    debugLog("Device selected successfully");

    outDevice = devs[selectedIdx];
    return RspDeviceResult::Success;
}

// ---------------------------------------------------------------------------
// configureDevice
// ---------------------------------------------------------------------------

bool configureDevice(
    ISdrplayApi* api,
    sdrplay_api_DeviceT& device,
    sdrplay_api_DeviceParamsT*& outParams,
    const IniConfig& config,
    int rateID)
{
    if (!api) {
        debugLog("ERROR: configureDevice called with null API pointer");
        return false;
    }

    // Validate rateID
    if (rateID < 0 || rateID >= DECIMATION_TABLE_SIZE) {
        debugLog("ERROR: Invalid rateID %d (must be 0-2)", rateID);
        return false;
    }

    outParams = nullptr;  // Not used in the bridge-based path

    // Get decimation configuration for the requested RateID
    const DecimationConfig& decConfig = DECIMATION_TABLE[rateID];

    // Clamp gain/LNA
    int gRdB = clampGainReduction(config.gainReduction);
    if (gRdB != config.gainReduction)
        debugLog("GainReduction clamped from %d to %d", config.gainReduction, gRdB);
    int lna = clampLnaState(config.lnaState);
    if (lna != config.lnaState)
        debugLog("LNAstate clamped from %d to %d", config.lnaState, lna);

    // Antenna: 0=A, 1=B
    int antenna = 0;
    if (config.antenna == "Antenna_B")
        antenna = 1;
    int hiZ = (config.antenna == "Hi_Z" || config.hiZ) ? 1 : 0;

    // Initial frequency - use receiver 0's stored frequency or a default.
    // SkimSrv will call SetRxFrequency afterwards, so a default is fine here.
    double freqHz = 7000000.0;  // 7 MHz default

    // Delegate all SDK parameter struct manipulation to the real SDK bridge.
    // This uses the correct SDK memory layout, avoiding ABI mismatches.
    bool ok = api->ConfigureDevice(device.dev, static_cast<unsigned char>(device.hwVer),
                                   static_cast<double>(decConfig.nativeRate),
                                   decConfig.sdkDecimation,
                                   gRdB, lna, antenna, hiZ, freqHz);
    if (!ok) {
        debugLog("ERROR: ConfigureDevice (SDK bridge) failed");
        return false;
    }

    debugLog("Configured: native=%d Hz, sdkDecim=%d, swDecim=%d, output=%d Hz, gain=%d, lna=%d, antenna=%d, hiZ=%d",
             decConfig.nativeRate, decConfig.sdkDecimation, decConfig.swDecimation,
             decConfig.outputRate, gRdB, lna, antenna, hiZ);

    return true;
}
