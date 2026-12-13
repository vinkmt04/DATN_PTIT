#pragma once
// Diagnostic builds only. Compare up to three rejected utterances against the full SDK.
#ifndef WAKE_DEBUG_CAPTURE
#define WAKE_DEBUG_CAPTURE 0
#endif

// Raw microphone export is separate from the score comparison.
#ifndef WAKE_DEBUG_EXPORT_PCM
#define WAKE_DEBUG_EXPORT_PCM 0
#endif
