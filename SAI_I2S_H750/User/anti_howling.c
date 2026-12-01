/*未测试*/
#include "anti_howling.h"

#include <math.h>
#include <string.h>

#include "arm_math.h"

#define AH_FFT_SIZE             1024U
#define AH_FFT_BINS             (AH_FFT_SIZE / 2U)
#define AH_ANALYSIS_HOP          800U
#define AH_NOTCH_COUNT           4U
#define AH_TRACK_COUNT           8U
#define AH_PEAK_COUNT            8U
#define AH_MIN_FREQUENCY         250.0f
#define AH_MAX_FREQUENCY         5000.0f
#define AH_NOTCH_Q               25.0f
#define AH_MIN_PEAK_DBFS        (-38.0f)
#define AH_MIN_PROMINENCE_DB     10.0f
#define AH_CONFIRM_FRAMES        3U
#define AH_RELEASE_FRAMES        60U
#define AH_MIX_RAMP_SAMPLES      1600U
#define AH_PI                    3.14159265358979323846f

typedef struct {
    float b0;
    float b1;
    float b2;
    float a1;
    float a2;
    float d1;
    float d2;
    float frequency;
    float mix;
    float target_mix;
    uint32_t last_seen_frame;
    uint8_t active;
} AhNotch;

typedef struct {
    float frequency;
    uint32_t last_seen_frame;
    uint8_t hits;
    uint8_t active;
} AhCandidate;

static arm_rfft_fast_instance_f32 fft_instance;
static float fft_input[AH_FFT_SIZE];
static float fft_output[AH_FFT_SIZE];
static float fft_magnitude[AH_FFT_BINS];
static float hann_window[AH_FFT_SIZE];
static float sample_ring[AH_FFT_SIZE];
static AhNotch notches[AH_NOTCH_COUNT];
static AhCandidate candidates[AH_TRACK_COUNT];
static float sample_rate;
static uint32_t ring_write_index;
static uint32_t samples_collected;
static uint32_t samples_since_analysis;
static uint32_t analysis_frame;
static uint8_t initialized;

static void set_notch_coefficients(AhNotch *notch, float frequency)
{
    float omega = 2.0f * AH_PI * frequency / sample_rate;
    float alpha = sinf(omega) / (2.0f * AH_NOTCH_Q);
    float a0 = 1.0f + alpha;

    notch->b0 = 1.0f / a0;
    notch->b1 = -2.0f * cosf(omega) / a0;
    notch->b2 = notch->b0;
    notch->a1 = notch->b1;
    notch->a2 = (1.0f - alpha) / a0;
    notch->frequency = frequency;
    notch->d1 = 0.0f;
    notch->d2 = 0.0f;
}

static float process_notch(AhNotch *notch, float input)
{
    float output = notch->b0 * input + notch->d1;
    float d1 = notch->b1 * input - notch->a1 * output + notch->d2;
    float d2 = notch->b2 * input - notch->a2 * output;

    notch->d1 = d1;
    notch->d2 = d2;
    return output;
}

static float interpolate_peak(uint32_t bin)
{
    float left = logf(fft_magnitude[bin - 1U] + 1.0e-12f);
    float center = logf(fft_magnitude[bin] + 1.0e-12f);
    float right = logf(fft_magnitude[bin + 1U] + 1.0e-12f);
    float denominator = left - 2.0f * center + right;
    float offset = 0.0f;

    if (fabsf(denominator) > 1.0e-12f) {
        offset = 0.5f * (left - right) / denominator;
        if (offset > 0.5f) {
            offset = 0.5f;
        } else if (offset < -0.5f) {
            offset = -0.5f;
        }
    }

    return ((float)bin + offset) * sample_rate / (float)AH_FFT_SIZE;
}

static float peak_prominence(uint32_t bin)
{
    float side_sum = 0.0f;
    uint32_t side_count = 0U;

    for (uint32_t offset = 5U; offset <= 12U; offset++) {
        if (bin > offset) {
            side_sum += fft_magnitude[bin - offset];
            side_count++;
        }
        if (bin + offset < AH_FFT_BINS) {
            side_sum += fft_magnitude[bin + offset];
            side_count++;
        }
    }

    if (side_count == 0U || side_sum <= 1.0e-12f) {
        return 0.0f;
    }

    return 20.0f * log10f(fft_magnitude[bin] /
                          (side_sum / (float)side_count));
}

static uint32_t find_peaks(float *peak_frequencies, uint32_t max_peaks)
{
    uint8_t selected[AH_FFT_BINS] = {0U};
    uint32_t peak_count = 0U;
    uint32_t min_bin = (uint32_t)(AH_MIN_FREQUENCY * AH_FFT_SIZE / sample_rate);
    uint32_t max_bin = (uint32_t)(AH_MAX_FREQUENCY * AH_FFT_SIZE / sample_rate);

    if (max_bin >= AH_FFT_BINS - 1U) {
        max_bin = AH_FFT_BINS - 2U;
    }

    while (peak_count < max_peaks) {
        float strongest = 0.0f;
        uint32_t strongest_bin = 0U;

        for (uint32_t bin = min_bin; bin <= max_bin; bin++) {
            float magnitude = fft_magnitude[bin];
            if (selected[bin] == 0U &&
                magnitude > fft_magnitude[bin - 1U] &&
                magnitude >= fft_magnitude[bin + 1U] &&
                magnitude > strongest) {
                strongest = magnitude;
                strongest_bin = bin;
            }
        }

        if (strongest_bin == 0U) {
            break;
        }

        selected[strongest_bin] = 1U;
        float frequency = interpolate_peak(strongest_bin);
        float amplitude = strongest * 4.0f /
                          ((float)AH_FFT_SIZE * 32768.0f);
        float level_dbfs = 20.0f * log10f(amplitude + 1.0e-12f);

        if (level_dbfs >= AH_MIN_PEAK_DBFS &&
            peak_prominence(strongest_bin) >= AH_MIN_PROMINENCE_DB) {
            peak_frequencies[peak_count++] = frequency;
        }
    }

    return peak_count;
}

static int find_matching_notch(float frequency)
{
    float tolerance = 2.5f * sample_rate / (float)AH_FFT_SIZE;

    for (uint32_t i = 0U; i < AH_NOTCH_COUNT; i++) {
        if (notches[i].active != 0U &&
            fabsf(notches[i].frequency - frequency) <= tolerance) {
            return (int)i;
        }
    }
    return -1;
}

static int find_candidate(float frequency, uint8_t *matched)
{
    float tolerance = 2.5f * sample_rate / (float)AH_FFT_SIZE;
    int best_index = -1;
    float best_distance = tolerance;

    for (uint32_t i = 0U; i < AH_TRACK_COUNT; i++) {
        if (matched[i] == 0U && candidates[i].active != 0U) {
            float distance = fabsf(candidates[i].frequency - frequency);
            if (distance <= best_distance) {
                best_distance = distance;
                best_index = (int)i;
            }
        }
    }
    return best_index;
}

static int allocate_candidate(uint8_t *matched)
{
    for (uint32_t i = 0U; i < AH_TRACK_COUNT; i++) {
        if (matched[i] == 0U &&
            (candidates[i].active == 0U ||
             analysis_frame - candidates[i].last_seen_frame > 1U)) {
            return (int)i;
        }
    }
    return -1;
}

static int allocate_notch(void)
{
    for (uint32_t i = 0U; i < AH_NOTCH_COUNT; i++) {
        if (notches[i].active == 0U) {
            return (int)i;
        }
    }
    return -1;
}

static void activate_notch(float frequency)
{
    int index = find_matching_notch(frequency);
    if (index < 0) {
        index = allocate_notch();
    }
    if (index < 0) {
        return;
    }

    AhNotch *notch = &notches[index];
    set_notch_coefficients(notch, frequency);
    notch->mix = 0.0f;
    notch->target_mix = 1.0f;
    notch->last_seen_frame = analysis_frame;
    notch->active = 1U;
}

static void analyze_frame(void)
{
    float dc = 0.0f;
    for (uint32_t i = 0U; i < AH_FFT_SIZE; i++) {
        uint32_t index = (ring_write_index + i) % AH_FFT_SIZE;
        dc += sample_ring[index];
    }
    dc /= (float)AH_FFT_SIZE;

    for (uint32_t i = 0U; i < AH_FFT_SIZE; i++) {
        uint32_t index = (ring_write_index + i) % AH_FFT_SIZE;
        fft_input[i] = (sample_ring[index] - dc) * hann_window[i];
    }
    arm_rfft_fast_f32(&fft_instance, fft_input, fft_output, 0);

    fft_magnitude[0] = 0.0f;
    for (uint32_t bin = 1U; bin < AH_FFT_BINS; bin++) {
        float real = fft_output[2U * bin];
        float imag = fft_output[2U * bin + 1U];
        fft_magnitude[bin] = sqrtf(real * real + imag * imag);
    }

    analysis_frame++;
    float peak_frequencies[AH_PEAK_COUNT];
    uint32_t peak_count = find_peaks(peak_frequencies, AH_PEAK_COUNT);
    uint8_t matched[AH_TRACK_COUNT] = {0U};

    for (uint32_t peak = 0U; peak < peak_count; peak++) {
        float frequency = peak_frequencies[peak];
        int notch_index = find_matching_notch(frequency);
        if (notch_index >= 0) {
            notches[notch_index].last_seen_frame = analysis_frame;
        }

        int candidate_index = find_candidate(frequency, matched);
        if (candidate_index < 0) {
            candidate_index = allocate_candidate(matched);
        }
        if (candidate_index < 0) {
            continue;
        }

        AhCandidate *candidate = &candidates[candidate_index];
        if (candidate->active == 0U ||
            analysis_frame - candidate->last_seen_frame > 1U) {
            candidate->frequency = frequency;
            candidate->hits = 1U;
            candidate->active = 1U;
        } else {
            candidate->frequency =
                0.7f * candidate->frequency + 0.3f * frequency;
            if (candidate->hits < UINT8_MAX) {
                candidate->hits++;
            }
        }
        candidate->last_seen_frame = analysis_frame;
        matched[candidate_index] = 1U;

        if (candidate->hits >= AH_CONFIRM_FRAMES &&
            find_matching_notch(candidate->frequency) < 0) {
            activate_notch(candidate->frequency);
        }
    }

    for (uint32_t i = 0U; i < AH_TRACK_COUNT; i++) {
        if (candidates[i].active != 0U &&
            analysis_frame - candidates[i].last_seen_frame > 1U) {
            candidates[i].active = 0U;
            candidates[i].hits = 0U;
        }
    }

    for (uint32_t i = 0U; i < AH_NOTCH_COUNT; i++) {
        AhNotch *notch = &notches[i];
        if (notch->active != 0U &&
            analysis_frame - notch->last_seen_frame > AH_RELEASE_FRAMES) {
            notch->target_mix = 0.0f;
        }
    }
}

int anti_howling_init(float fs)
{
    if (!(fs > 0.0f) || !(fs > 2.0f * AH_MAX_FREQUENCY)) {
        initialized = 0U;
        return 0;
    }

    sample_rate = fs;
    if (arm_rfft_fast_init_f32(&fft_instance, AH_FFT_SIZE) != ARM_MATH_SUCCESS) {
        initialized = 0U;
        return 0;
    }

    memset(fft_input, 0, sizeof(fft_input));
    memset(fft_output, 0, sizeof(fft_output));
    memset(fft_magnitude, 0, sizeof(fft_magnitude));
    memset(sample_ring, 0, sizeof(sample_ring));
    memset(notches, 0, sizeof(notches));
    memset(candidates, 0, sizeof(candidates));
    ring_write_index = 0U;
    samples_collected = 0U;
    samples_since_analysis = 0U;
    analysis_frame = 0U;

    for (uint32_t i = 0U; i < AH_FFT_SIZE; i++) {
        hann_window[i] = 0.5f - 0.5f * cosf(
            2.0f * AH_PI * (float)i / (float)(AH_FFT_SIZE - 1U));
    }

    initialized = 1U;
    return 1;
}

int16_t anti_howling_process_sample(int16_t sample)
{
    if (initialized == 0U) {
        return sample;
    }

    float input = (float)sample / 32768.0f;
    sample_ring[ring_write_index] = (float)sample;
    ring_write_index = (ring_write_index + 1U) % AH_FFT_SIZE;
    if (samples_collected < AH_FFT_SIZE) {
        samples_collected++;
    }
    samples_since_analysis++;

    if (samples_collected == AH_FFT_SIZE &&
        samples_since_analysis >= AH_ANALYSIS_HOP) {
        samples_since_analysis = 0U;
        analyze_frame();
    }

    for (uint32_t i = 0U; i < AH_NOTCH_COUNT; i++) {
        AhNotch *notch = &notches[i];
        if (notch->active == 0U) {
            continue;
        }

        float filtered = process_notch(notch, input);
        if (notch->mix < notch->target_mix) {
            notch->mix += 1.0f / (float)AH_MIX_RAMP_SAMPLES;
            if (notch->mix > notch->target_mix) {
                notch->mix = notch->target_mix;
            }
        } else if (notch->mix > notch->target_mix) {
            notch->mix -= 1.0f / (float)AH_MIX_RAMP_SAMPLES;
            if (notch->mix < notch->target_mix) {
                notch->mix = notch->target_mix;
            }
        }
        input += notch->mix * (filtered - input);

        if (notch->mix == 0.0f && notch->target_mix == 0.0f) {
            memset(notch, 0, sizeof(*notch));
        }
    }

    if (input > 1.0f) {
        input = 1.0f;
    } else if (input < -1.0f) {
        input = -1.0f;
    }
    return (int16_t)(input * 32767.0f);
}


void test_anti_howling()
{
}