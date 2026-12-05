#ifndef VYRA_TYPES_H
#define VYRA_TYPES_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VYRA_MAX_OUTPUTS        6
#define VYRA_MAX_PIXELS_PER_OUT 600
#define VYRA_NUM_BANDS          16
#define VYRA_CLUSTER_POOL_SIZE  24

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
} vyra_rgb_t;

typedef enum {
    VYRA_STATE_SILENCE = 0,
    VYRA_STATE_CALM,
    VYRA_STATE_LOW_ENERGY,
    VYRA_STATE_MEDIUM_ENERGY,
    VYRA_STATE_HIGH_ENERGY,
    VYRA_STATE_BASS_DOMINANT,
    VYRA_STATE_MELODY_DOMINANT,
    VYRA_STATE_PERCUSSION_DOMINANT,
    VYRA_STATE_BUILDUP,
    VYRA_STATE_DROP,
    VYRA_STATE_BREAKDOWN
} vyra_music_state_t;

typedef enum {
    VYRA_STEREO_DUAL_OUTPUT_SPLIT = 0,
    VYRA_STEREO_SINGLE_STRIP_ZONES = 1,
    VYRA_STEREO_BOTH_STRIPS_ZONED = 2,
    VYRA_STEREO_CUSTOM_GEOMETRY = 3,
    VYRA_STEREO_COMBINED_MONO = 4,
    VYRA_STEREO_AUTO_CHOREOGRAPHY = 5
} vyra_stereo_mapping_mode_t;

typedef enum {
    VYRA_MODE_AUTOMATIC = 0,
    VYRA_MODE_CONCERT,
    VYRA_MODE_VIBE,
    VYRA_MODE_RAVE,
    VYRA_MODE_BASS,
    VYRA_MODE_SPECTRUM,
    VYRA_MODE_STEREO,
    VYRA_MODE_AMBIENT,
    VYRA_MODE_STATIC,
    VYRA_MODE_ANIMATED,
    VYRA_MODE_SLEEP,
    VYRA_MODE_CALIBRATION
} vyra_operating_mode_t;

typedef enum {
    VYRA_BLEND_ADD = 0,
    VYRA_BLEND_MAX = 1,
    VYRA_BLEND_ALPHA = 2
} vyra_blend_mode_t;

typedef enum {
    VYRA_PATTERN_STATIC = 0,
    VYRA_PATTERN_LINEAR,
    VYRA_PATTERN_EXPAND,
    VYRA_PATTERN_CONTRACT,
    VYRA_PATTERN_PING_PONG,
    VYRA_PATTERN_PAN_FOLLOW
} vyra_movement_pattern_t;

typedef enum {
    VYRA_COLOR_GRB = 0,
    VYRA_COLOR_RGB,
    VYRA_COLOR_BRG,
    VYRA_COLOR_RBG,
    VYRA_COLOR_GBR,
    VYRA_COLOR_BGR
} vyra_color_order_t;

typedef struct {
    float left_rms;
    float right_rms;
    float left_peak;
    float right_peak;
    float balance;        /* -1.0 (left) .. +1.0 (right) */
    float pan_velocity;
    bool left_onset;
    bool right_onset;
    bool is_silent;
} vyra_stereo_analysis_t;

typedef struct {
    uint32_t timestamp_ms;
    uint32_t sample_rate_hz;
    vyra_stereo_analysis_t stereo;
    float combined_energy;
    float gain_applied;
    float bands[VYRA_NUM_BANDS];
    float sub_bass;
    float bass;
    float low_mid;
    float mid;
    float upper_mid;
    float presence;
    float treble;
    float spectral_flux;
    bool onset_detected;
    bool beat_detected;
    float bpm;
} vyra_audio_features_t;

typedef struct {
    uint16_t cluster_id;
    bool active;
    uint8_t output_id;
    uint8_t virtual_zone_id;
    float position;         /* 0.0 .. 1.0 */
    float width;            /* 0.0 .. 1.0 */
    vyra_rgb_t color;
    float brightness;       /* 0.0 .. 1.0 */
    float velocity;
    int8_t direction;
    float age_ms;
    float lifetime_ms;
    float attack_ms;
    float release_ms;
    uint8_t frequency_band;
    float stereo_affinity;  /* -1.0 .. +1.0 */
    uint8_t priority;
    vyra_blend_mode_t blend_mode;
    vyra_movement_pattern_t pattern;
    float min_gap;
} vyra_cluster_t;

typedef enum {
    VYRA_FREQ_ALL = 0,
    VYRA_FREQ_BASS = 1,
    VYRA_FREQ_MID = 2,
    VYRA_FREQ_TREBLE = 3
} vyra_freq_zone_t;

typedef struct {
    uint8_t output_id;
    bool enabled;
    uint8_t gpio;
    uint16_t pixel_count;
    uint16_t pixels_per_meter;
    vyra_color_order_t color_order;
    bool reversed;
    uint8_t brightness;
    uint16_t max_current_ma;
    vyra_freq_zone_t freq_zone;
    bool solid_override;
    vyra_rgb_t solid_color;
    bool is_star;
    uint16_t star_arms[5];
} vyra_output_config_t;

#ifdef __cplusplus
}
#endif

#endif /* VYRA_TYPES_H */
