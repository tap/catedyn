/* @file catedyn_manifest.h
 * @brief catedyn's C ABI manifest: the dynamics' sections of catenae's, each a notebook's,
 * CATEDYN_C_<NOTEBOOK>(X, J, M, D, P, R, K, Y, B, BK, Q, E). catenae's capi/catenae_manifest.h says
 * what each kind of row and each column is. The loudness section is the leveling notebook's
 * instrument, the programme's meters.
 *
 * Copyright 2026 Timothy Place
 */
#ifndef CATEDYN_CAPI_CATEDYN_MANIFEST_H
#define CATEDYN_CAPI_CATEDYN_MANIFEST_H

/* clang-format off */

/* notebooks/dynamics.ipynb: the compressor, limiter and expander of examples/dynamics.cpp. */
#define CATEDYN_C_DYNAMICS(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(bus_compressor, float, 2, float, 2, 64, 16, 64, 16, 576, 16, bus_compressor) \
    X(unlinked, float, 2, float, 2, 128, 16, 64, 16, 1600, 16, unlinked) \
    X(fast_compressor, float, 2, float, 2, 64, 16, 64, 16, 576, 16, fast_compressor) \
    X(ceiling_limiter, float, 2, float, 2, 64, 16, 1024, 16, 576, 16, ceiling_limiter) \
    X(floor_gate, float, 2, float, 2, 64, 16, 64, 16, 576, 16, floor_gate) \
    X(bus_compressor_f64, double, 2, double, 2, 128, 16, 64, 16, 1088, 16, bus_compressor_f64) \
    X(ceiling_limiter_f64, double, 2, double, 2, 64, 16, 1408, 16, 1088, 16, ceiling_limiter_f64) \
    X(floor_gate_f64, double, 2, double, 2, 128, 16, 64, 16, 1088, 16, floor_gate_f64) \
    X(bus_compressor_q31, int32_t, 2, int32_t, 2, 64, 16, 64, 16, 576, 16, bus_compressor_q31) \
    X(ceiling_limiter_q31, int32_t, 2, int32_t, 2, 64, 16, 1024, 16, 576, 16, ceiling_limiter_q31) \
    X(floor_gate_q31, int32_t, 2, int32_t, 2, 64, 16, 64, 16, 576, 16, floor_gate_q31)

/* notebooks/leveling.ipynb: the two strips of examples/leveling.h, and each leveler alone; the
   microphone's strip and leveler in q31, their gains read as amplitudes. */
#define CATEDYN_C_LEVELING(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(microphone, float, 1, float, 1, 128, 16, 896, 16, 320, 16, microphone) \
    X(microphone_leveler, float, 1, float, 1, 64, 16, 64, 16, 320, 16, microphone_leveler) \
    X(programme, float, 2, float, 2, 128, 16, 1088, 16, 1088, 16, programme) \
    X(programme_leveler, float, 2, float, 2, 128, 16, 64, 16, 1088, 16, programme_leveler) \
    X(microphone_q31, int32_t, 1, int32_t, 1, 128, 16, 960, 16, 576, 16, microphone_q31) \
    X(microphone_leveler_q31, int32_t, 1, int32_t, 1, 64, 16, 64, 16, 320, 16, microphone_leveler_q31) \
    M(microphone_leveler, make, (double target_db, double max_gain_db, double min_gain_db, double gate_db, \
      double integration_frames, double gate_frames, double attack_frames, double release_frames), \
      (target_db, max_gain_db, min_gain_db, gate_db, integration_frames, gate_frames, attack_frames, release_frames)) \
    M(microphone_leveler_q31, make, (double target_db, double max_gain_db, double min_gain_db, double gate_db, \
      double integration_frames, double gate_frames, double attack_frames, double release_frames), \
      (target_db, max_gain_db, min_gain_db, gate_db, integration_frames, gate_frames, attack_frames, release_frames)) \
    R(microphone, gain, float, 1) \
    R(microphone_leveler, gain, float, 1) \
    R(programme, gain, float, 1) \
    R(programme_leveler, gain, float, 1) \
    R(microphone_q31, gain, float, 1) \
    R(microphone_leveler_q31, gain, float, 1)

/* notebooks/ducking.ipynb: the chains of examples/ducking.h, the voice's and the music's, the music's keyed by
   the voice and its duck made from numbers too; and the voice's de-esser alone, with its high-pass and
   without. */
#define CATEDYN_C_DUCKING(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(voice, float, 1, float, 1, 192, 16, 896, 16, 576, 16, voice) \
    X(deesser, float, 1, float, 1, 128, 16, 64, 16, 576, 16, deesser) \
    X(deesser_unfiltered, float, 1, float, 1, 64, 16, 64, 16, 576, 16, deesser_unfiltered) \
    Y(ducking, float, 2, float, 2, 64, 16, 448, 16, 576, 16, ducking, float, 1, \
      (const float* key, size_t key_values), (key, key_values)) \
    M(ducking, make, (double threshold_db, double ratio, double knee_db, double attack_frames, \
      double release_frames, double makeup_db), (threshold_db, ratio, knee_db, attack_frames, release_frames, \
      makeup_db))

/* notebooks/loudness.ipynb: the programme meters of examples/loudness.h and the K-weighting. */
#define CATEDYN_C_LOUDNESS(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(programme_meters, float, 2, float, 2, 128, 16, 5312, 16, 576, 16, programme_meters) \
    X(k_weighting, double, 1, double, 1, 128, 16, 64, 16, 576, 16, k_weighting) \
    M(k_weighting, make, (double rate), (rate)) \
    R(programme_meters, loudness, float, 3) \
    R(programme_meters, true_peak, float, 1)

/* notebooks/broadcast.ipynb: the broadcast chain of examples/broadcast.h in float, in double from the designer and in
   q31, each made from a rate, a target, a ceiling and a strength (0 none to 3 firm) too, with the gain its leveler
   applies, read as an amplitude; and the true-peak limiter alone, made from a ceiling and a release. */
#define CATEDYN_C_BROADCAST(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(broadcast, float, 2, float, 2, 256, 16, 1536, 16, 1088, 16, broadcast) \
    X(broadcast_f64, double, 2, double, 2, 384, 16, 2304, 16, 2112, 16, broadcast_f64) \
    X(broadcast_q31, int32_t, 2, int32_t, 2, 256, 16, 1664, 16, 1600, 16, broadcast_q31) \
    X(true_peak_ceiling, float, 2, float, 2, 64, 16, 1408, 16, 576, 16, true_peak_ceiling) \
    M(broadcast, make, (double rate, double target_lufs, double ceiling_dbtp, int strength), \
      (rate, target_lufs, ceiling_dbtp, strength)) \
    M(broadcast_f64, make, (double rate, double target_lufs, double ceiling_dbtp, int strength), \
      (rate, target_lufs, ceiling_dbtp, strength)) \
    M(broadcast_q31, make, (double rate, double target_lufs, double ceiling_dbtp, int strength), \
      (rate, target_lufs, ceiling_dbtp, strength)) \
    M(true_peak_ceiling, make, (double ceiling_dbtp, double release_frames), (ceiling_dbtp, release_frames)) \
    R(broadcast, gain, float, 1) \
    R(broadcast_f64, gain, float, 1) \
    R(broadcast_q31, gain, float, 1)

/* notebooks/multiband.ipynb: the three bands of examples/multiband.h under their ceiling, in float and in q31, and
   alone in float, each made from every band's numbers and its three reductions read; the bands whose crossovers ramp;
   the input beside the bands and inside each, blended dry and wet; and one compressor. */
#define CATEDYN_C_MULTIBAND(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    X(multiband_bus, float, 2, float, 2, 192, 16, 1152, 16, 2624, 16, multiband_bus) \
    X(multiband_bus_q31, int32_t, 2, int32_t, 2, 256, 16, 1344, 16, 3648, 16, multiband_bus_q31) \
    X(multiband, float, 2, float, 2, 192, 16, 192, 16, 2624, 16, multiband) \
    X(multiband_ramps, float, 2, float, 2, 192, 16, 192, 16, 2624, 16, multiband_ramps) \
    X(multiband_beside, float, 2, float, 2, 256, 16, 384, 16, 6208, 16, multiband_beside) \
    X(multiband_inside, float, 2, float, 2, 448, 16, 896, 16, 13888, 16, multiband_inside) \
    X(multiband_one, float, 2, float, 2, 64, 16, 64, 16, 576, 16, multiband_one) \
    M(multiband_bus, make, (double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack, \
      double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack, \
      double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack, \
      double high_release, double high_makeup, double ceiling_db), \
      (lower, upper, knee, low_threshold, low_ratio, low_attack, low_release, low_makeup, mid_threshold, mid_ratio, \
      mid_attack, mid_release, mid_makeup, high_threshold, high_ratio, high_attack, high_release, high_makeup, \
      ceiling_db)) \
    M(multiband_bus_q31, make, (double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack, \
      double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack, \
      double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack, \
      double high_release, double high_makeup, double ceiling_db), \
      (lower, upper, knee, low_threshold, low_ratio, low_attack, low_release, low_makeup, mid_threshold, mid_ratio, \
      mid_attack, mid_release, mid_makeup, high_threshold, high_ratio, high_attack, high_release, high_makeup, \
      ceiling_db)) \
    M(multiband, make, (double lower, double upper, double knee, double low_threshold, double low_ratio, double low_attack, \
      double low_release, double low_makeup, double mid_threshold, double mid_ratio, double mid_attack, \
      double mid_release, double mid_makeup, double high_threshold, double high_ratio, double high_attack, \
      double high_release, double high_makeup), \
      (lower, upper, knee, low_threshold, low_ratio, low_attack, low_release, low_makeup, mid_threshold, mid_ratio, \
      mid_attack, mid_release, mid_makeup, high_threshold, high_ratio, high_attack, high_release, high_makeup)) \
    M(multiband_ramps, make, (double lower, double upper, double threshold_db, double ratio, double attack_frames, \
      double release_frames, unsigned ramp_frames), \
      (lower, upper, threshold_db, ratio, attack_frames, release_frames, ramp_frames)) \
    M(multiband_beside, make, (double lower, double upper, double threshold_db, double ratio, double attack_frames, \
      double release_frames, double dry, double wet), \
      (lower, upper, threshold_db, ratio, attack_frames, release_frames, dry, wet)) \
    M(multiband_inside, make, (double lower, double upper, double threshold_db, double ratio, double attack_frames, \
      double release_frames, double dry, double wet), \
      (lower, upper, threshold_db, ratio, attack_frames, release_frames, dry, wet)) \
    M(multiband_one, make, (double threshold_db, double ratio, double knee, double attack_frames, \
      double release_frames, double makeup_db), (threshold_db, ratio, knee, attack_frames, release_frames, makeup_db)) \
    R(multiband_bus, reductions, float, 3) \
    R(multiband_bus_q31, reductions, float, 3) \
    R(multiband, reductions, float, 3)

/* Every section. */
#define CATEDYN_C_MANIFEST(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_DYNAMICS(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_LEVELING(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_DUCKING(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_LOUDNESS(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_BROADCAST(X, J, M, D, P, R, K, Y, B, BK, Q, E) \
    CATEDYN_C_MULTIBAND(X, J, M, D, P, R, K, Y, B, BK, Q, E)

/* clang-format on */

#endif // CATEDYN_CAPI_CATEDYN_MANIFEST_H
