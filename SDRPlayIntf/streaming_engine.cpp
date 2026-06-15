#include "streaming_engine.h"
#include "skimsrv_types.h"
#include "debug_log.h"

// Internal pointer to the global DLL state.
// Set during streamingEngineInit(), cleared during streamingEngineShutdown().
static SkimIntfState* g_state = nullptr;

void streamingEngineInit(SkimIntfState* state)
{
    g_state = state;
    debugLog("StreamingEngine: initialized");
}

void streamingEngineShutdown()
{
    g_state = nullptr;
    debugLog("StreamingEngine: shutdown");
}

void streamACallback(short* xi, short* xq,
                     void* /*params*/,
                     unsigned int numSamples,
                     unsigned int /*reset*/,
                     void* cbContext)
{
    auto* state = static_cast<SkimIntfState*>(cbContext);
    if (!state)
        return;

    // Log the first callback invocation once (to confirm streaming started)
    static bool firstCall = true;
    if (firstCall) {
        firstCall = false;
        debugLog("streamACallback: FIRST callback received, numSamples=%u", numSamples);
    }

    // If stop has been requested, discard all incoming samples.
    if (state->stopRequested.load(std::memory_order_acquire))
        return;

    // If settling after a frequency rotation, discard samples.
    if (state->settling.load(std::memory_order_acquire))
        return;

    const int nChan = state->recvCount;
    if (nChan <= 0 || nChan > static_cast<int>(state->receivers.size()))
        return;

    const int activeRx = state->activeReceiver;
    const int blockSize = state->blockSize;
    const int swDecim = state->swDecimation;

    // Process each sample (replicates JR8PPG SendDirect logic).
    for (unsigned int i = 0; i < numSamples; ++i)
    {
        // Software decimation: keep only every swDecim-th sample.
        if (swDecim > 1) {
            int c = state->swDecimCounter;
            state->swDecimCounter = (c + 1) % swDecim;
            if (c != 0)
                continue;
        }

        // JR8PPG scaling: shift left by 8 (multiply by 256). SkimSrv expects
        // this scaling, NOT normalization to [-1,1].
        int smplI = static_cast<int>(xi[i]) << 8;
        int smplQ = static_cast<int>(xq[i]) << 8;

        // Fill ALL receiver buffers: active receiver gets the real IQ,
        // inactive receivers get pseudo white noise (low bits) so SkimSrv
        // sees continuous data on every virtual receiver.
        for (int ch = 0; ch < nChan; ++ch)
        {
            ReceiverBlock& rb = state->receivers[ch];
            if (ch == activeRx) {
                rb.buffer[rb.writeIndex].Re = static_cast<float>(smplI);
                rb.buffer[rb.writeIndex].Im = static_cast<float>(smplQ);
            } else {
                rb.buffer[rb.writeIndex].Re = static_cast<float>(smplI & 0x7FF);
                rb.buffer[rb.writeIndex].Im = static_cast<float>(smplQ & 0x7FF);
            }
        }

        // Advance the shared write index (all receivers fill in lock-step).
        int wi = state->receivers[0].writeIndex + 1;
        for (int ch = 0; ch < nChan; ++ch)
            state->receivers[ch].writeIndex = wi;

        // When a full block is assembled, deliver it to SkimSrv.
        if (wi >= blockSize)
        {
            EnterCriticalSection(&state->csCallback);

            if (!state->stopRequested.load(std::memory_order_acquire))
            {
                if (state->pIQProc)
                {
                    CmplxA dataPointers[8];
                    for (int ch = 0; ch < nChan && ch < 8; ++ch) {
                        dataPointers[ch] = &state->receivers[ch].buffer[0];
                    }
                    state->pIQProc(state->tHandle, dataPointers);
                }
            }

            LeaveCriticalSection(&state->csCallback);

            // Reset all write indices to start the next block.
            for (int ch = 0; ch < nChan; ++ch)
                state->receivers[ch].writeIndex = 0;
        }
    }
}
