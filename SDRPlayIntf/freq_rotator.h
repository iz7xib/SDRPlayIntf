#pragma once
// freq_rotator.h - Frequency Rotator for SDRPlayIntf DLL
// Manages time-division multiplexing when RecvCount > 1.
// Uses Windows Timer Queue API (CreateTimerQueueTimer) for periodic callbacks
// that cycle through virtual receivers at RotationInterval intervals.

#include <windows.h>

// Forward declarations
struct SkimIntfState;

/// Start the frequency rotation timer.
/// Creates a Windows Timer Queue and schedules a periodic timer that fires
/// every RotationInterval ms. Each firing advances the active receiver
/// in round-robin order and retunes the hardware.
/// No-op if RecvCount <= 1 (single receiver needs no rotation).
/// @param state  Pointer to the global DLL state (SkimIntfState).
void startRotation(SkimIntfState* state);

/// Stop the frequency rotation timer.
/// Deletes the timer and timer queue, blocking until any in-progress
/// callback completes. Safe to call when rotation is not active.
/// @param state  Pointer to the global DLL state (SkimIntfState).
void stopRotation(SkimIntfState* state);

/// Set the frequency for a specific virtual receiver.
/// Stores the frequency in receivers[receiver].frequency with csRotation
/// protection. Ignores calls with invalid receiver indices.
/// @param state      Pointer to the global DLL state.
/// @param frequency  Center frequency in Hz.
/// @param receiver   Virtual receiver index (0-based).
void setRxFrequency(SkimIntfState* state, int frequency, int receiver);
