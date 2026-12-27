#pragma once
#include <stdbool.h>
#include <stdint.h>

// GTK supplies cumulative drag offsets in pixels. Local times use monotonic
// microseconds; raw input timestamps are wrapping 32-bit milliseconds.
typedef enum { PT_IDLE, PT_PRESS, PT_BRAKE, PT_DRAG, PT_SELECT, PT_GLIDE } PtPhase;
typedef enum { PT_VERTICAL, PT_HORIZONTAL } PtAxis;
typedef enum { PT_NO_ACTION, PT_TAP, PT_FLING } PtRelease;

enum { PT_HOLD_MS = 425 };
typedef struct {
    PtPhase phase;
    PtAxis axis;
    double position;
    double speed;
    int64_t down_us;
    int64_t last_us;
    uint32_t stamp_ms;
} PtPan;

void pt_press(PtPan *pan, int64_t now, uint32_t stamp);
bool pt_vertical_intent(double x, double y, int64_t elapsed_us);
bool pt_past_slop(double x, double y);
bool pt_start_drag(PtPan *pan, int64_t now, double x, double y);
double pt_move(PtPan *pan, int64_t now, uint32_t stamp, double x, double y);
PtRelease pt_release(PtPan *pan, int64_t now, double x, double y);
bool pt_step(PtPan *pan, int64_t now, double *pixels);
