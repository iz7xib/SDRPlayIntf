#pragma once
// streaming_engine.h - Streaming Engine and Block Assembler for SDRPlayIntf DLL
// Core data path: receives int16 IQ from SDRPlay callback, converts to float Cmplx,
// assembles into fixed-size blocks, and delivers to SkimSrv via pIQProc.

#include <windows.h>

// Forward declarations
struct SkimIntfState;

/// Initialize the streaming engine.
/// Must be called before streaming begins (typically during StartRx).
/// Sets up internal references to the global state.
/// @param state  Pointer to the global DLL state (SkimIntfState).
void streamingEngineInit(SkimIntfState* state);

/// Shut down the streaming engine.
/// Resets internal state references. Called during StopRx cleanup.
void streamingEngineShutdown();

/// Stream A callback function registered with the SDRPlay API via sdrplay_api_Init().
/// Matches the sdrplay_api_StreamCallback_t signature.
///
/// Receives int16 IQ samples from the SDRPlay Callback_Thread, converts them to
/// float Cmplx, appends to the active receiver's block buffer, and invokes pIQProc
/// when a complete block of BlockSize samples is assembled.
///
/// Thread safety: called from SDRPlay's Callback_Thread. Block delivery is protected
/// by the csCallback CRITICAL_SECTION in SkimIntfState.
///
/// @param xi         Array of int16 in-phase samples
/// @param xq         Array of int16 quadrature samples
/// @param params     SDRPlay stream callback params (unused)
/// @param numSamples Number of sample pairs in xi[] and xq[]
/// @param reset      Reset flag from SDRPlay API (non-zero indicates stream reset)
/// @param cbContext  Pointer to SkimIntfState (set during sdrplay_api_Init)
void streamACallback(short* xi, short* xq,
                     void* params,
                     unsigned int numSamples,
                     unsigned int reset,
                     void* cbContext);
