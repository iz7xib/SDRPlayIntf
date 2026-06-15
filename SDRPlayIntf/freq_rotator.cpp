#include "freq_rotator.h"
#include "skimsrv_types.h"
#include "ini_config.h"
#include "debug_log.h"
#include "../SDRplayStreaming/isdrplay_api.h"

// Default settling time in milliseconds.
// During this period, incoming IQ samples are discarded to avoid
// delivering corrupted data from the frequency transition.
static constexpr int SETTLING_MS = 1;

/// Timer callback invoked by the Windows Timer Queue thread.
/// Advances the active receiver round-robin, retunes hardware,
/// and enforces settling time discard.
static VOID CALLBACK rotationTimerCallback(PVOID lpParameter, BOOLEAN /*TimerOrWaitFired*/)
{
    auto* state = static_cast<SkimIntfState*>(lpParameter);
    if (!state)
        return;

    // Don't rotate if stop has been requested
    if (state->stopRequested.load(std::memory_order_acquire))
        return;

    EnterCriticalSection(&state->csRotation);

    const int recvCount = state->recvCount;
    if (recvCount <= 1)
    {
        // Should not happen (timer not started for single receiver),
        // but guard defensively.
        LeaveCriticalSection(&state->csRotation);
        return;
    }

    // Signal settling: streaming engine will discard samples during transition
    state->settling.store(true, std::memory_order_release);

    // Advance active receiver in round-robin
    state->activeReceiver = (state->activeReceiver + 1) % recvCount;
    const int newActiveRx = state->activeReceiver;

    // Get the frequency for the new active receiver
    double newFreq = 0.0;
    if (newActiveRx >= 0 && newActiveRx < static_cast<int>(state->receivers.size()))
    {
        newFreq = static_cast<double>(state->receivers[newActiveRx].frequency);
    }

    // Retune hardware via the SDK bridge (correct ABI).
    if (state->api && state->device.dev && newFreq > 0.0)
    {
        state->api->SetFrequencyHz(state->device.dev, newFreq);
        debugLog("FreqRotator: switched to receiver %d, freq=%.0f Hz",
                 newActiveRx, newFreq);
    }

    // Calculate settling countdown based on sample rate:
    // settlingCountdown = sampleRate * SETTLING_MS / 1000
    state->settlingCountdown = state->sampleRate * SETTLING_MS / 1000;

    LeaveCriticalSection(&state->csRotation);

    // Use a short Sleep for settling time.
    // This is acceptable since the timer callback runs on its own thread
    // from the Timer Queue.
    Sleep(SETTLING_MS);

    // Settling complete: streaming engine will resume delivering samples
    state->settling.store(false, std::memory_order_release);
    state->settlingCountdown = 0;
}

void startRotation(SkimIntfState* state)
{
    if (!state)
        return;

    // Skip rotation when only one receiver is active
    if (state->recvCount <= 1)
    {
        debugLog("FreqRotator: single receiver, rotation not needed");
        return;
    }

    // Determine rotation interval from config (interpreted in MINUTES, like JR8PPG).
    int intervalMin = 2; // default 2 minutes
    if (state->config)
    {
        intervalMin = state->config->rotationInterval;
        if (intervalMin <= 0)
            intervalMin = 2;
    }
    DWORD intervalMs = static_cast<DWORD>(intervalMin) * 60 * 1000;

    // Create a timer queue for the rotation timer
    state->timerQueue = CreateTimerQueue();
    if (!state->timerQueue)
    {
        debugLog("FreqRotator: failed to create timer queue, error=%lu",
                 GetLastError());
        return;
    }

    // Create the periodic timer
    BOOL result = CreateTimerQueueTimer(
        &state->rotationTimer,      // phNewTimer
        state->timerQueue,          // TimerQueue
        rotationTimerCallback,      // Callback
        state,                      // Parameter (context)
        intervalMs,                 // DueTime (first fire after intervalMs)
        intervalMs,                 // Period (periodic at intervalMs)
        WT_EXECUTEDEFAULT           // Flags
    );

    if (!result)
    {
        debugLog("FreqRotator: failed to create timer, error=%lu",
                 GetLastError());
        // Clean up the timer queue on failure
        DeleteTimerQueue(state->timerQueue);
        state->timerQueue = nullptr;
        return;
    }

    debugLog("FreqRotator: started rotation, interval=%lu ms (%d min), receivers=%d",
             intervalMs, intervalMin, state->recvCount);
}

void stopRotation(SkimIntfState* state)
{
    if (!state)
        return;

    // Delete the timer first (block until any in-progress callback completes)
    if (state->rotationTimer)
    {
        // INVALID_HANDLE_VALUE causes DeleteTimerQueueTimer to wait for
        // any running callback to complete before returning.
        DeleteTimerQueueTimer(state->timerQueue, state->rotationTimer,
                              INVALID_HANDLE_VALUE);
        state->rotationTimer = nullptr;
        debugLog("FreqRotator: timer deleted");
    }

    // Delete the timer queue
    if (state->timerQueue)
    {
        // INVALID_HANDLE_VALUE waits for all callbacks to complete.
        DeleteTimerQueueEx(state->timerQueue, INVALID_HANDLE_VALUE);
        state->timerQueue = nullptr;
        debugLog("FreqRotator: timer queue deleted");
    }

    // Clear settling state in case rotation was stopped mid-transition
    state->settling.store(false, std::memory_order_release);
    state->settlingCountdown = 0;

    debugLog("FreqRotator: rotation stopped");
}

void setRxFrequency(SkimIntfState* state, int frequency, int receiver)
{
    if (!state)
        return;

    EnterCriticalSection(&state->csRotation);

    // Validate receiver index: must be in [0, recvCount-1]
    if (receiver < 0 || receiver >= state->recvCount ||
        receiver >= static_cast<int>(state->receivers.size()))
    {
        LeaveCriticalSection(&state->csRotation);
        debugLog("FreqRotator: setRxFrequency ignored, invalid receiver=%d", receiver);
        return;
    }

    state->receivers[receiver].frequency = frequency;
    debugLog("FreqRotator: setRxFrequency receiver=%d, freq=%d Hz", receiver, frequency);

    // For single receiver (no rotation), retune hardware via the SDK bridge.
    if (state->recvCount == 1 && state->api && state->device.dev)
    {
        bool ok = state->api->SetFrequencyHz(state->device.dev, static_cast<double>(frequency));
        debugLog("FreqRotator: single receiver, hardware tune to %d Hz -> %s",
                 frequency, ok ? "OK" : "FAILED");
    }

    LeaveCriticalSection(&state->csRotation);
}
