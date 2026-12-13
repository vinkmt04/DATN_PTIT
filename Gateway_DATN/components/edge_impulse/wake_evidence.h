#pragma once
#include "include/ei_wrapper.h"

// One instance per contiguous utterance. Frame positions are SDK strides (15 ms).
struct WakeWindow {
    int64_t frame;
    float cherry, similar, unknown;
    bool body, full, settled, interior;
};

struct WakeScores {
    int64_t frame{-1};
    float cherry{}, similar{}, unknown{}, noise{};
    const char *label{"unknown"};

    constexpr bool reusable(int64_t next) const {
        return next >= 0 && frame == next;
    }
};

struct WakeEvidence {
    WakeWindow previous{}, peak{};
    float best_pair{};
    // Cache the exact last inference, separately from the representative vote.
    WakeScores scores{};
    int64_t last_negative{};
    unsigned negatives{};
    bool has_previous{}, blocked{};
    uint64_t cluster_end{};

    static constexpr int min_shift = 4;   // 60 ms
    static constexpr int max_gap = 34;    // 510 ms
    static constexpr int stride = 240;
    static constexpr int width = (EI_WAKEWORD_NN_MFCC_FRAMES - 1) * stride + 320;
    static constexpr float single = .93f;
    static constexpr float support = .67f;

    // Reuse the same silence boundary for segmentation and decisions.
    static constexpr int quiet_frames = 3;
    static constexpr bool ended(int last) {
        return last >= 0 && last + quiet_frames < EI_WAKEWORD_HISTORY_SUBFRAMES;
    }

    constexpr bool begin_cluster(uint64_t first, uint64_t last) {
        const bool changed = cluster_end && first > cluster_end + quiet_frames;
        if (changed) *this = {};
        cluster_end = last;
        return changed;
    }

    // Map measured PCM boundaries to the actual MFCC grid. The two buffers
    // roll in different units (4000 samples vs. 16 or 17 MFCC strides).
    constexpr int select_offset(int64_t base, int64_t sample_origin, int first, int last, int valid) const {
        const int64_t onset = sample_origin + first * EI_WAKEWORD_SUBFRAME_SAMPLES - base * stride;
        const int64_t end = sample_origin + (last + 1) * EI_WAKEWORD_SUBFRAME_SAMPLES - base * stride;
        const int64_t centered = (onset + end - width + stride) / (2 * stride);
        const int upper = EI_WAKEWORD_MAX_MFCC_OFFSET;
        int64_t target = centered < valid ? valid : (centered > upper ? upper : centered);
        // Reserve a different next view while the complete word still fits.
        const int64_t limit = onset / stride - min_shift;
        if (onset >= EI_WAKEWORD_SLICE_SAMPLES && limit >= valid && limit < target &&
            limit * stride + width >= end) target = limit;
        if (has_previous) {
            const int64_t next = previous.frame + min_shift - base;
            if (next > target && next <= upper && next * stride <= onset) target = next;
        }
        return (int)target;
    }

    // Both scores must support the wake word. Persistent similar evidence
    // is especially significant for names sharing the same "Hey" prefix.
    static constexpr float pair_score(const WakeWindow &a, const WakeWindow &b) {
        const int64_t gap = b.frame - a.frame;
        if (!a.full || !b.full || gap < min_shift || gap > max_gap) return 0;
        const bool complete = a.settled && b.interior;
        // A strong peak can support a weaker partner, but never a near tie.
        const float high = a.cherry > b.cherry ? a.cherry : b.cherry;
        const float floor = high >= .88f ? .55f : (complete ? .60f : support);
        const float mean = (a.cherry + b.cherry) * .5f;
        if (a.cherry < floor || b.cherry < floor || mean < (complete ? .72f : .73f)) return 0;
        if (a.similar > .20f || b.similar > .20f ||
            (a.similar >= .08f && b.similar >= .08f) ||
            a.unknown + b.unknown > .44f) return 0;
        return mean;
    }

    constexpr float observe(const WakeWindow &w, bool conversation) {
        best_pair = 0;
        if (conversation) blocked = true;
        if (blocked) return 0;
        if (w.frame - peak.frame > max_gap) peak = {};
        const bool distinct = !has_previous || w.frame >= previous.frame + min_shift;
        const bool contrary = w.similar >= .50f && w.similar > w.cherry;
        if (w.settled && contrary && (!negatives || w.frame >= last_negative + min_shift)) {
            last_negative = w.frame;
            if (++negatives >= 2) blocked = true;
        }
        // Only the current endpoint may confirm a wake. Discard an isolated
        // peak across repeated contrary views, even before the endpoint.
        if (contrary && ((w.settled && w.interior) || (distinct && previous.similar >= .50f))) peak = {};
        float accepted = 0;
        if (!blocked && w.settled && w.body && w.full && !contrary) {
            if (!negatives && w.cherry >= single) accepted = w.cherry;
            if (has_previous && distinct) {
                best_pair = pair_score(previous,w);
                if (w.interior && peak.cherry >= single && peak.frame < previous.frame) {
                    const float supported = pair_score(peak,w);
                    if (supported > best_pair) best_pair = supported;
                }
                if (best_pair > accepted) accepted = best_pair;
            }
        }
        if (w.body && w.full && w.cherry > peak.cherry) peak = w;
        if (distinct || (w.full && w.cherry > previous.cherry)) {
            previous = w;
            has_previous = true;
        }
        return accepted;
    }
};
