#pragma once
#include "include/ei_wrapper.h"

enum class WakeContext : uint8_t { Quiet, Noisy, Conversation };
enum class WakeDecision : uint8_t { Pending, Accepted, Rejected };

// MFCC frame positions are absolute, in 15 ms strides.
struct WakeWindow {
    int64_t frame;
    float cherry, similar, unknown;
    bool full, clipped;
};

struct WakeEndpoint {
    int span;              // 62.5 ms frames, including gaps between syllables
    unsigned active;
    bool settled, faded;
    int energy_span = span; // exclude low-energy edges, retain internal pauses
    bool low_peak = false;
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

// Snapshot the preceding three seconds BEFORE adding the first voice frame.
// The candidate cannot change its own context as the PCM history rolls.
struct WakeHistory {
    struct Frame { uint16_t rms; bool vad, active; };
    static constexpr unsigned capacity = 48;
    Frame data[capacity]{};
    unsigned next{}, used{};

    constexpr void push(int rms, bool vad, bool active) {
        data[next] = {static_cast<uint16_t>(rms), vad, active};
        if (++next == capacity) next = 0;
        if (used < capacity) ++used;
    }

    // Require a sustained return towards the local floor, not a single
    // weak frame between syllables. WebRTC can still be high during hangover.
    constexpr bool fading(int background, int span, bool quiet_endpoint) const {
        if (used < 3 || span < 3) return false;
        const auto recent = [this](unsigned age) {
            return data[(next + capacity - 1 - age) % capacity].rms;
        };
        const int tail = recent(0) > recent(1) ? recent(0) : recent(1);
        int peak = 0;
        for (unsigned age = 2; age < used && age < (unsigned)span; ++age)
            if (recent(age) > peak) peak = recent(age);
        if (peak <= background * 2 + 12) return false;
        // A quiet word cannot decay below the room floor. Only count this
        // as a release after VAD has independently confirmed the pause.
        if (quiet_endpoint && tail * 4 <= background * 5) return true;
        // 8 dB decay (peak >= 2.5 * tail) distinguishes a real pause from continuous speech
        // without failing in noisy rooms / YouTube background where SNR is < 12 dB.
        return tail <= background * 4 + 32 && peak * 2 >= tail * 5;
    }

    static constexpr unsigned pause = 3;   // 187.5 ms between runs
    static constexpr unsigned reset_gap = 24; // 1.5 s of quiet clears prior conversation

    // VAD hangover can extend a short prefix. Trim only the edges below
    // -20 dB relative to this run's RMS peak, irrespective of mic gain.
    constexpr unsigned energy_span(unsigned age, unsigned span) const {
        if (age >= used || span > used - age) return 0;
        const auto rms = [this, age](unsigned i) {
            return data[(next + capacity - 1 - age - i) % capacity].rms;
        };
        int peak = 0;
        for (unsigned i = 0; i < span; ++i)
            if (rms(i) > peak) peak = rms(i);
        if (!peak) return 0;
        unsigned first = 0, stop = span;
        while (first < stop && rms(first) * 10 < peak) ++first;
        while (stop > first && rms(stop - 1) * 10 < peak) --stop;
        return stop - first;
    }

    constexpr WakeContext classify(unsigned quiet, int ambient) const {
        unsigned voiced = 0, vad = 0;
        int low = INT16_MAX, high = 0;
        for (unsigned i = 0; i < used; ++i) {
            const auto &f = data[i];
            voiced += f.active;
            vad += f.vad;
            if (f.rms < low) low = f.rms;
            if (f.rms > high) high = f.rms;
        }
        // Stationary energy can keep WebRTC high even without speech.
        const bool steady = used >= 16 && low > 0 && high * 3 <= low * 4;
        if (quiet < reset_gap && voiced >= 8 && voiced * 3 >= used && !steady)
            return WakeContext::Conversation;
        if (quiet < pause || (steady && (low > ambient * 3 / 2 || vad * 2 >= used)) ||
            (quiet < reset_gap && used >= 8 && vad * 3 >= used))
            return WakeContext::Noisy;
        return WakeContext::Quiet;
    }
};
static_assert(sizeof(WakeHistory) <= 512, "Wake history exceeds its RAM budget");

// A run has one onset. Keep its history when that onset rolls out of the buffer.
struct WakeRun {
    static constexpr unsigned quiet_frames = WakeHistory::pause;
    uint16_t count{};
    unsigned quiet{};
    bool weak_tail{};
    uint8_t trimmed{};
    WakeContext context{};
    WakeHistory history{};
    WakeFloor floor{};
    uint8_t quiet_bins{}, assist_left{};
    int background_rms{15}, run_peak{};

    // WebRTC only. Re-arm after the same quiet gap that separates words. A continuous
    // background cannot keep renewing the gain during a voice run.
    constexpr int vad_gain(int rms) {
        constexpr int baseline = 3, maximum = 12;
        constexpr unsigned arm_bins = quiet_frames;
        // Use the previous slice's floor. Never arm on a loud background.
        int quiet_limit = background_rms * 5 / 4;
        if (quiet_limit < 24) quiet_limit = 24;
        if (quiet_limit > 48) quiet_limit = 48;
        if (rms <= quiet_limit) {
            if (quiet_bins < arm_bins) ++quiet_bins;
        } else {
            quiet_bins = 0;
        }
        if (quiet_bins == arm_bins) assist_left = EI_WAKEWORD_WINDOW_SUBFRAMES + 1;
        else if (assist_left) --assist_left;
        if (!assist_left || rms < 36 || rms < background_rms * 145 / 100 + 12) return baseline;
        // Only the WebRTC copy is scaled. Above RMS 85 the old x6 cap
        // was already sufficient to approach the RMS 600 target.
        const int gain = 600 / rms;
        return gain < baseline ? baseline : (gain > maximum ? maximum : gain);
    }

    constexpr uint16_t feed(bool vad, int rms, int ambient, bool trim_tail = false) {
        const int background = floor.update(rms, ambient);
        background_rms = background;
        // Keep soft syllables of an existing quiet-room run above the hold
        // gate until normal speech reaches the VAD target (RMS 600 at x3).
        const bool weak_voice = count && context == WakeContext::Quiet &&
                                background <= 38 && run_peak < 200;
        const int start = background * 165 / 100 + 12;
        // Preserve weak syllables after onset. Never start a run on this
        // lower threshold or use it to bridge a pause.
        const int hold = background * 145 / 100 + (weak_voice && !quiet ? 5 : 10);
        int gate = weak_voice || (count && !quiet && !weak_tail) ? hold : start;
        // After a word-length run with clean wake evidence, discount low-energy
        // room reverb / 5V rail tail (-14 dB relative to run_peak, capped by noise ceiling)
        // while real continued speech stays above tail/ceiling and extends the run.
        if (trim_tail && count) {
            const int ceiling = background * 4 + 28;
            const int tail = run_peak / 5 < ceiling ? run_peak / 5 : ceiling;
            if (vad && rms >= gate && rms < tail) ++trimmed;
            if (tail > gate) gate = tail;
        }
        const bool active = vad && rms >= gate;
        if (active && !count) context = history.classify(quiet, ambient);
        history.push(rms, vad, active);
        if (active) {
            trimmed = 0;
            if (!count || rms > run_peak) run_peak = rms;
            weak_tail = rms < start;
            quiet = 0;
            if (count < UINT16_MAX) ++count;
            return count;
        }
        if (quiet < WakeHistory::capacity) ++quiet;
        if (quiet == quiet_frames) count = 0;
        return 0;
    }
};

struct WakeEvidence {
    float peak{}, best_pair{}, strong_pair{};
    int64_t strong_end_frame{};
    bool require_pair{};
    WakeDecision decision{};
    // Cache the exact last inference, separately from the representative vote.
    WakeScores scores{};
    WakeWindow prior_anchor{}; // never eligible as a standalone or early vote
    int64_t last_negative{};
    unsigned negatives{};
    WakeContext context{};
    uint64_t cluster_start{}, cluster_end{};
    float close_support{};
    float suffix_score{}; // valid only while the last active subframe is unchanged

    static constexpr unsigned normal_limit = 18; // active 62.5 ms frames
    static constexpr unsigned slow_limit = 22;
    static constexpr float guarded_mean = .85f;
    static constexpr float noisy_mean = .75f;
    static constexpr float conversation_mean = .75f;
    static constexpr int min_shift = 8;   // 120 ms: two views overlap 88%, still fit a ~0.88 s word
    static constexpr int max_gap = 34;    // 510 ms
    static constexpr int stride = 240;
    static constexpr int width = (EI_WAKEWORD_NN_MFCC_FRAMES - 1) * stride + 320;
    // Allow one 62.5 ms bin for endpoint uncertainty. Start scoring at
    // 500 ms, but require a longer span before acting on any score.
    static constexpr int min_eval_span = 8;
    static constexpr int min_word_span = min_eval_span + 1;
    // Close-window support still requires distinct inputs.
    static constexpr int min_support_shift = 2; // 30 ms, endpoint support only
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

    // Only the latest eligible segment is evaluated. Three quiet frames
    // separate votes, even if both segments are still visible in the buffer.
    constexpr WakeDecision begin_cluster(uint64_t first, uint64_t last, WakeContext prior,
                                         unsigned first_run, unsigned active) {
        if (cluster_end && first > cluster_end + quiet_frames) *this = {};
        if (!cluster_end) {
            context = prior;
            cluster_start = first;
            // Only a newly discovered run can already be too far underway.
            // Later, first_run rises even in silence as the buffer slides.
            if (first_run >= 8) decision = WakeDecision::Rejected;
        }
        if (cluster_end != last) suffix_score = 0;
        cluster_end = last;
        // Never kill a strong candidate (view 1 >= 75% or valid pair) at 18 frames
        // before view 2 / endpoint settlement can complete on the next 250ms slice.
        const bool slow = (best_pair >= pair_mean || peak >= pair_mean);
        if (active >= (slow ? slow_limit : normal_limit))
            decision = WakeDecision::Rejected;
        return decision;
    }

    // The model spans 995 ms. For a long word two complete views may
    // overlap too much for independent votes. Require at least half the
    // available shift for corroboration; never count an identical view.
    static constexpr int support_shift(int span) {
        const int slack = width - span * EI_WAKEWORD_SUBFRAME_SAMPLES;
        if (slack + EI_WAKEWORD_SUBFRAME_SAMPLES < min_support_shift * stride) return min_shift;
        const int half = (slack + 2 * stride - 1) / (2 * stride);
        if (half >= min_shift) return min_shift;
        return half < min_support_shift ? min_support_shift : half;
    }

    // Intersect the valid MFCC range with windows covering the entire word.
    // Only shift for an independent confirmation inside that range.
    constexpr int select_offset(int64_t base, int64_t origin, int first, int last, int valid) const {
        constexpr int upper = EI_WAKEWORD_MAX_MFCC_OFFSET;
        const int64_t onset = origin + first * EI_WAKEWORD_SUBFRAME_SAMPLES - base * stride;
        const int64_t end = origin + (last + 1) * EI_WAKEWORD_SUBFRAME_SAMPLES - base * stride;
        int lo = valid;
        if (end > width + lo * stride) lo = (int)((end - width + stride - 1) / stride);
        if (lo >= upper) return upper; // newest audio, or too long: preserve suffix
        int hi = onset >= upper * stride ? upper : (int)(onset / stride);
        if (hi <= lo) return lo;
        // After a candidate, seek the full separation for confirmation.
        // Otherwise split the shift around the centre so the first crop
        // doesn't spend the entire margin on leading silence.
        const int shift = scores.frame + min_shift <= base + hi
            ? min_shift : support_shift(last - first + 1);
        const int64_t next = scores.frame + shift - base;
        if (scores.cherry >= partner_min && next > lo && next <= hi) {
            lo = (int)next;
        } else if (hi - lo >= shift) {
            hi -= shift / 2;
        }
        const int center = (int)((onset + end - width + stride) / (2 * stride));
        return center < lo ? lo : (center > hi ? hi : center);
    }

    constexpr bool is_contrary(const WakeWindow &w, const WakeEndpoint &end) const {
        if (w.similar <= w.cherry) return false;
        const bool suffix = (end.settled || end.faded) && w.similar > sim_view_max &&
                            w.similar > w.unknown;
        if (!suffix && w.similar < contrary) return false;
        // A split final vote is neutral only when two clean, distinct views
        // already agree and the later one actually covers the final syllable.
        constexpr float split_margin = 0.10f;
        const bool split = w.similar - w.cherry < split_margin && w.cherry > w.unknown;
        if (!split || !end.settled || !end.faded || context != WakeContext::Quiet ||
            negatives || end.energy_span < min_word_span || !covers_word(w.frame, end.span, true))
            return true;
        return !strong_pair || !covers_word(strong_end_frame, end.span);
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

    // An identical MFCC frame never supplies a second vote.
    static constexpr int max_views = 6;
    WakeWindow views[max_views]{};
    int view_count{};

    // The last active VAD bin marks an interval, not the exact end of
    // speech. Require the window to reach that bin. Keep the tighter
    // onset bound for the anchor so a late crop cannot stand alone.
    constexpr bool covers_word(int64_t frame, int span, bool confirm = false) const {
        constexpr int sub = EI_WAKEWORD_SUBFRAME_SAMPLES;
        const int64_t end = (int64_t)cluster_end * sub;
        const int64_t start = frame * stride;
        const int64_t last_bin_start = end - sub;
        return start <= end - span * sub + (confirm ? sub : sub / 2) &&
               start + width >= last_bin_start;
    }

    // A run may grow by one VAD bin after the first good inference.
    // Such a view can nominate a candidate, never verify the suffix.
    constexpr bool reliable_anchor(const WakeWindow &a, const WakeEndpoint &end) const {
        if (!end.settled || end.active < early_min_frames)
            return false;
        const bool complete = covers_word(a.frame, end.span);
        const bool clear = a.cherry >= strong && a.similar <= sim_persist;
        const bool clean_end = end.faded && !negatives;
        if (complete && context == WakeContext::Quiet)
            return clear || (clean_end && a.cherry >= guarded_mean && a.similar <= sim_persist);

        if (!clear || !clean_end) return false;
        if (context == WakeContext::Conversation) return complete;
        constexpr int sub = EI_WAKEWORD_SUBFRAME_SAMPLES;
        const int64_t tail = (int64_t)cluster_end * sub - (a.frame * stride + width);
        return complete || (tail > sub / 2 && tail <= sub + sub / 2);
    }

    // For a near-window-length word, minimise the larger of the two edge
    // losses. Retain a normal independent view whenever it covers the word.
    constexpr int confirm_offset(int64_t base, int offset, int valid, const WakeEndpoint &end) const {
        const int shift = support_shift(end.span);
        if (view_count != 1 || !reliable_anchor(views[0], end)) return -1;
        const int64_t anchor = views[0].frame;
        if (base + offset >= anchor + min_shift && covers_word(base + offset, end.span)) return -1;

        // Try the normal separation first, including for short words whose
        // centred crop would repeat the preceding window after rounding.
        const int64_t next = anchor + min_shift;
        if (next >= base + valid && next <= base + EI_WAKEWORD_MAX_MFCC_OFFSET &&
            covers_word(anchor, end.span) && covers_word(next, end.span)) return (int)(next - base);
        if (shift == min_shift) return -1;

        constexpr int sub = EI_WAKEWORD_SUBFRAME_SAMPLES;
        const int64_t tail = (int64_t)cluster_end * sub;
        const int64_t center = (2 * tail - end.span * sub - width + stride) / (2 * stride);
        int64_t frame = center > anchor + shift ? center : anchor + shift;
        if (frame < base + valid) frame = base + valid;
        if (frame > base + EI_WAKEWORD_MAX_MFCC_OFFSET) frame = base + EI_WAKEWORD_MAX_MFCC_OFFSET;
        if (frame < anchor + shift || frame >= anchor + min_shift ||
            !covers_word(frame, end.span, true)) return -1;
        return (int)(frame - base);
    }

    // A word slightly longer than the NN input cannot fit in two complete
    // crops. Verify the missing tail while it is still in MFCC history.
    // This crop is never an ordinary vote and cannot trigger early.
    constexpr bool needs_suffix(int64_t frame, const WakeEndpoint &end) const {
        if (context != WakeContext::Quiet || view_count != 1 || suffix_score ||
            end.active < early_min_frames || end.active >= normal_limit) return false;
        const auto &a = views[0];
        if (a.cherry < early_mean || a.similar > early_similarity ||
            frame - a.frame < min_shift) return false;
        constexpr int sub = EI_WAKEWORD_SUBFRAME_SAMPLES;
        const int64_t tail = (int64_t)cluster_end * sub;
        const int64_t onset = tail - end.span * sub;
        const int64_t start = frame * stride;
        // Keep the onset in the first view and the end in the second.
        // Limit the missing audio on either side to two bins plus rounding.
        constexpr int tolerance = 2 * sub + sub / 2;
        const int64_t missing = tail - (a.frame * stride + width);
        return end.span * sub > width + sub && a.frame * stride <= onset + sub / 2 &&
               missing > 0 && missing <= tolerance && start <= onset + tolerance &&
               start + width >= tail;
    }

    constexpr void verify_suffix(const WakeWindow &w) {
        const auto &a = views[0];
        const float score = pair_score(a, w);
        if (w.cherry >= strong && w.similar <= early_similarity && score >= early_mean)
            suffix_score = score;
    }

    constexpr void add_view(const WakeWindow &w) {
        for (int i = 0; i < view_count; ++i)
            if (views[i].frame == w.frame) return;
        if (view_count == max_views) {
            for (int i = 1; i < max_views; ++i) views[i - 1] = views[i];
            --view_count;
        }
        views[view_count++] = w;
        if (w.cherry > peak) peak = w.cherry;
    }

    // Keep provisional votes while speaking. At the endpoint the later
    // window must reach the last active bin, even for a high-scoring pair.
    constexpr void refresh_pairs(uint64_t now, const WakeEndpoint &endpoint) {
        best_pair = strong_pair = 0;
        const int64_t end = (int64_t)(endpoint.settled ? cluster_end : now) * EI_WAKEWORD_SUBFRAME_SAMPLES;
        // When settled && faded=1, account for both select_offset() centering margin (~60-120ms)
        // and noisy-room/music VAD hangover (2-3 subframes = 125-187.5ms) -> 5 subframes (312.5ms).
        // When not faded (continuous speech), keep the strict 1-subframe (62.5ms) bound.
        const int settled_tol = endpoint.faded ? (5 * EI_WAKEWORD_SUBFRAME_SAMPLES)
                                               : EI_WAKEWORD_SUBFRAME_SAMPLES;
        const int tolerance = endpoint.settled ? settled_tol : EI_WAKEWORD_SLICE_SAMPLES + stride;
        const int required_span = endpoint.settled && endpoint.energy_span < min_word_span ? endpoint.span : 0;
        for (int j = 1; j < view_count; ++j) {
            const auto &b = views[j];
            if (required_span && !covers_word(b.frame, required_span)) continue;
            if (end - (b.frame * stride + width) > tolerance) continue;
            for (int i = 0; i < j; ++i) {
                const auto &a = views[i];
                if (required_span && !covers_word(a.frame, required_span)) continue;
                const float score = pair_score(a, b);
                if (score > best_pair) best_pair = score;
                if (score >= early_mean && a.cherry >= strong && b.cherry >= strong &&
                    a.similar <= early_similarity && b.similar <= early_similarity &&
                    score >= strong_pair) {
                    strong_pair = score;
                    strong_end_frame = b.frame;
                }
            }
        }
    }

    constexpr float endpoint_support(const WakeEndpoint &end) const {
        const int span = end.span;
        const int shift = support_shift(span);
        if (shift == min_shift) return 0;
        float best = 0;
        for (int j = 1; j < view_count; ++j) {
            const auto &b = views[j];
            if (!covers_word(b.frame, span, true)) continue;
            const bool clear_end = b.cherry >= strong && b.similar <= sim_persist;
            const bool clean_pair = context == WakeContext::Quiet && end.faded && !negatives &&
                                    b.cherry >= guarded_mean && b.similar <= sim_persist &&
                                    covers_word(b.frame, span);
            if (!clear_end && !clean_pair) continue;
            for (int i = 0; i < j; ++i) {
                const auto &a = views[i];
                const int64_t gap = b.frame - a.frame;
                if (gap < shift || gap >= min_shift || !reliable_anchor(a, end)) continue;
                // Allow either view to be the stronger one only when both
                // contain the whole word and the energy has returned to rest.
                if (!clear_end && (a.cherry < strong || a.similar > sim_persist ||
                                   !covers_word(a.frame, span))) continue;
                // At least one view must satisfy the stricter onset bound.
                if (!covers_word(a.frame, span) && !covers_word(b.frame, span)) continue;
                const float score = (a.cherry + b.cherry) * .5f;
                if (score > best) best = score;
            }
        }
        return best;
    }

    // Recheck stored windows against the FINAL voice boundaries. A high
    // score on a prefix expires if later speech extends beyond its window.
    // A negative view can veto a single complete match only if it also
    // covers the final word. A partial "Hey" cannot judge the suffix.
    constexpr float complete_score(const WakeEndpoint &end) const {
        if (require_pair || end.low_peak || !end.settled || !end.faded || context != WakeContext::Quiet ||
            end.active < min_eval_span || end.energy_span < min_word_span) return 0;
        const bool conflict = negatives && covers_word(last_negative, end.span, true);
        if (conflict && !prior_anchor.full) return 0;
        float best = 0;
        for (int i = 0; i < view_count; ++i) {
            const auto &v = views[i];
            if (v.similar > early_similarity || !covers_word(v.frame, end.span)) continue;
            if (conflict) {
                if (v.frame <= last_negative || v.cherry < strong) continue;
                const float score = pair_score(prior_anchor, v);
                if (score >= guarded_mean && score > best) best = score;
            }
        }
        return best;
    }

    constexpr WakeDecision observe(const WakeWindow &w, const WakeEndpoint &end, uint64_t now) {
        if (decision != WakeDecision::Pending) return decision;
        if (w.full && !w.clipped) {
            if (is_contrary(w, end)) {
                // Invalidate every active vote. Keep at most one quiet
                // onset for endpoint verification after a single conflict.
                prior_anchor = {};
                if (!negatives && !end.settled && context == WakeContext::Quiet) {
                    for (int i = 0; i < view_count; ++i) {
                        const auto &v = views[i];
                        if (v.frame < w.frame && v.cherry >= guarded_mean &&
                            v.similar <= sim_persist && v.cherry > prior_anchor.cherry)
                            prior_anchor = v;
                    }
                }
                peak = best_pair = strong_pair = suffix_score = close_support = 0;
                view_count = 0;
                if (!negatives || w.frame >= last_negative + min_shift) {
                    last_negative = w.frame;
                    ++negatives;
                }
                if (end.settled || negatives >= block_after)
                    return decision = WakeDecision::Rejected;
            } else if (w.cherry >= partner_min && w.similar <= sim_view_max) {
                // An early unsettled "Hey..." prefix often scores high on `similar` before
                // "Cherry" is spoken. If a later full window cleanly matches "Hey Cherry"
                // (>= 90%, similar <= 5%), clear that stale prefix negative so it cannot
                // disable trim_tail, confirm_offset, or Conversation acceptance.
                if (negatives == 1 && !end.settled && w.frame > last_negative &&
                    w.cherry >= strong && w.similar <= early_similarity) {
                    negatives = 0;
                }
                add_view(w);
            }
        }

        refresh_pairs(now, end);
        // A falling level can be a pause before the final syllable.
        if (!end.settled) return decision;

        // A fast call needs two distinct views covering the final word.
        // refresh_pairs() already enforced covers_word(a/b, end.span) for strong_pair.
        if (end.energy_span < min_word_span) {
            if (end.energy_span >= min_eval_span && end.active >= min_eval_span &&
                end.faded && context == WakeContext::Quiet &&
                !negatives && strong_pair)
                decision = WakeDecision::Accepted;
            return decision;
        }

        close_support = endpoint_support(end);
        const float complete = complete_score(end);
        if (complete > close_support) close_support = complete;
        if (end.faded && suffix_score > close_support) close_support = suffix_score;
        if (context == WakeContext::Conversation) {
            if (!negatives && end.faded &&
                (strong_pair || best_pair >= conversation_mean || close_support >= strong))
                decision = WakeDecision::Accepted;
        } else {
            const float required = negatives ? guarded_mean
                                             : (context == WakeContext::Noisy ? noisy_mean : pair_mean);
            if (close_support || best_pair >= required) decision = WakeDecision::Accepted;
        }
        return decision;
    }
};
