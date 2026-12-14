#pragma once
#include "include/ei_wrapper.h"

// One instance per contiguous utterance. Frame positions are SDK strides (15 ms).
struct WakeWindow {
    int64_t frame;
    float cherry, similar, unknown;
    bool body, full, settled, interior;
    bool clipped; // voice was already active before the oldest buffered frame
};

struct WakeScores {
    int64_t frame{-1};
    float cherry{}, similar{}, unknown{}, noise{};
    const char *label{"unknown"};

    constexpr bool reusable(int64_t next) const {
        return next >= 0 && frame == next;
    }
};

// Per-wake noise estimate. A stationary background may hold WebRTC high.
// Keep it local so it cannot change command VAD after the ding.
struct WakeFloor {
    int low{}, high{}, frames{}, level{};

    constexpr int update(int rms, int ambient) {
        if (rms < level) level = rms;
        if (!frames || rms < high * 3 / 4 || rms * 3 > low * 4) {
            low = high = rms;
            frames = 0;
        }
        if (rms < low) low = rms;
        if (rms > high) high = rms;
        if (++frames == 48) { // 3 seconds with a bounded energy spread
            level = low < 180 ? low : 180;
            frames = 0;
        }
        return level > ambient ? level : ambient;
    }
};

// A run has one onset. Keep its history when that onset rolls out of the buffer.
struct WakeRun {
    static constexpr unsigned quiet_frames = 3;
    uint16_t count{};
    unsigned quiet{};
    bool weak_tail{};
    bool clean_onset{};
    WakeFloor floor{};

    constexpr uint16_t feed(bool vad, int rms, int ambient) {
        const int background = floor.update(rms, ambient);
        const int start = background * 165 / 100 + 12;
        // A weak tail can sustain voice for one frame, never indefinitely.
        const int gate = count && !quiet && !weak_tail ? background * 145 / 100 + 10 : start;
        if (vad && rms >= gate) {
            if (!count) clean_onset = quiet >= quiet_frames;
            weak_tail = rms < start;
            quiet = 0;
            if (count < UINT16_MAX) ++count;
            return count;
        }
        if (quiet < quiet_frames && ++quiet == quiet_frames) count = 0;
        return 0;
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

    static constexpr int min_shift = 8;   // 120 ms: two views overlap 88%, still fit a ~0.88 s word
    static constexpr int max_gap = 34;    // 510 ms
    static constexpr int stride = 240;
    static constexpr int width = (EI_WAKEWORD_NN_MFCC_FRAMES - 1) * stride + 320;
    // Two different MFCC windows are mandatory, including for early wake.
    static constexpr float early_mean = .95f;
    static constexpr float early_similarity = .05f;
    static constexpr unsigned early_min_frames = 10; // 625 ms of active speech
    static constexpr float support = .60f;       // pair: each view must be >= this
    static constexpr float strong = .90f;        // pair: if one view >= strong, partner may be >= partner_min
    static constexpr float partner_min = .50f;
    static constexpr float pair_mean = .75f;     // pair: mean cherry
    // "Hey" is shared with the similar class, so some similar mass is normal
    // for a genuine wake. Similar is judged relative to cherry, not alone.
    static constexpr float sim_view_max = .25f;  // pair: per-view similar ceiling
    static constexpr float sim_persist = .08f;   // pair: similar >= this on BOTH views ...
    static constexpr float persist_override = .90f; // ... is tolerated only if mean cherry >= this
    static constexpr float unk_sum_max = .40f;   // pair: unknown(a)+unknown(b)
    static constexpr float contrary = .50f;      // a view where similar wins with >= 50%
    static constexpr unsigned block_after = 2;   // 2 contrary views block the utterance (cherry->similar 4.9% allows one)

    static constexpr int quiet_frames = WakeRun::quiet_frames;
    static constexpr bool ended(int last) {
        return last >= 0 && last + quiet_frames < EI_WAKEWORD_HISTORY_SUBFRAMES;
    }

    // As soon as a trailing quiet frame exists, recover the onset if the
    // newest 1 s view would clip it. Ordinary pairs still require ended().
    static constexpr bool align_window(int first, int last) {
        constexpr int newest_start = EI_WAKEWORD_SLICE_SAMPLES / EI_WAKEWORD_SUBFRAME_SAMPLES;
        return ended(last) || (first >= 0 && first < newest_start && last >= first &&
                                last + 1 < EI_WAKEWORD_HISTORY_SUBFRAMES);
    }

    constexpr void begin_cluster(uint64_t first, uint64_t last) {
        if (cluster_end && first > cluster_end + quiet_frames) *this = {};
        cluster_end = last;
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
        // A long utterance may not fit. Preserve the suffix that separates
        // Cherry from other names sharing the same prefix.
        const int64_t tail = (end - width + stride - 1) / stride;
        if (target < tail) target = tail < upper ? tail : upper;
        return (int)target;
    }

    static constexpr bool is_contrary(const WakeWindow &w) {
        return w.similar >= contrary && w.similar > w.cherry;
    }

    // Smoothed score of two distinct views of the same utterance, or 0.
    static constexpr float pair_score(const WakeWindow &a, const WakeWindow &b) {
        const int64_t gap = b.frame - a.frame;
        if (!a.full || !b.full || gap < min_shift || gap > max_gap) return 0;
        const float high = a.cherry > b.cherry ? a.cherry : b.cherry;
        const float floor = high >= strong ? partner_min : support;
        const float mean = (a.cherry + b.cherry) * .5f;
        if (a.cherry < floor || b.cherry < floor || mean < pair_mean) return 0;
        if (a.similar > sim_view_max || b.similar > sim_view_max) return 0;
        if (a.similar * 2 > a.cherry || b.similar * 2 > b.cherry) return 0;
        if (a.similar >= sim_persist && b.similar >= sim_persist && mean < persist_override) return 0;
        if (a.unknown + b.unknown > unk_sum_max) return 0;
        return mean;
    }

    // Every clean view of the current utterance, in arrival order. Views taken
    // while the word was still being spoken are valid evidence: a slow "Hey
    // Cherry" (voiced span ~1.1-1.3 s incl. VAD hangover) never fits a single
    // 1.0 s window together with its endpoint, and once it settles the newest
    // view has its onset clipped. Deciding only on the settled view therefore
    // rejected genuine wakes whose earlier views scored 90-99%.
    static constexpr int max_views = 6;
    WakeWindow views[max_views]{};
    int view_count{};

    constexpr void remember(const WakeWindow &w) {
        for (int i = 0; i < view_count; ++i) {
            if (views[i].frame == w.frame) {
                if (w.cherry > views[i].cherry) views[i] = w;
                return;
            }
        }
        if (view_count == max_views) {
            for (int i = 1; i < max_views; ++i) views[i - 1] = views[i];
            --view_count;
        }
        views[view_count++] = w;
    }

    // Only a clean onset with an existing pair can wait a little longer
    // for a slow word to end. Never extend an established conversation.
    constexpr bool conversation(unsigned first, unsigned last, bool clean) const {
        const unsigned limit = clean && best_pair > 0 && !negatives ? 22 : 18;
        return first >= 8 || last >= limit;
    }

    constexpr float observe(const WakeWindow &w, bool clean, unsigned active_frames) {
        best_pair = 0;
        if (blocked) return 0;
        if (w.frame - peak.frame > max_gap) peak = {};
        const bool distinct = !has_previous || w.frame >= previous.frame + min_shift;
        const bool against = is_contrary(w);
        // A clipped view lost the onset ("Hey"), so "...rry" alone resembling
        // similar is expected and is not evidence against the wake.
        if (against && !w.clipped && (!negatives || w.frame >= last_negative + min_shift)) {
            last_negative = w.frame;
            if (++negatives >= block_after) blocked = true;
        }
        if (!against && !w.clipped && w.body && w.full) remember(w);
        if (!against && w.full && w.cherry > peak.cherry) peak = w;
        if (distinct || (w.full && w.cherry > previous.cherry)) {
            previous = w;
            has_previous = true;
        }
        if (blocked) return 0;

        float early = 0;
        const bool allow_early = clean && !negatives && !w.clipped && !w.settled &&
                                 active_frames >= early_min_frames && active_frames < 18;
        for (int i = 0; i < view_count; ++i) {
            for (int j = i + 1; j < view_count; ++j) {
                const auto &a = views[i];
                const auto &b = views[j];
                const float score = pair_score(a, b);
                if (score > best_pair) best_pair = score;
                // An old peak must never fire on a new, unrelated trailing sound.
                if (allow_early && b.frame == w.frame && score >= early_mean &&
                    a.cherry >= strong && b.cherry >= strong &&
                    a.similar <= early_similarity && b.similar <= early_similarity &&
                    score > early) early = score;
            }
        }
        if (!w.settled) return early;
        return negatives && best_pair < .85f ? 0 : best_pair;
    }
};
