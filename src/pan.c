#include "pan.h"
#include <math.h>

static double clamp(double n, double lo, double hi) {
    return n < lo ? lo : (n > hi ? hi : n);
}

void pt_press(PtPan *pan, int64_t now, uint32_t stamp) {
    const bool braking =
        pan->phase == PT_GLIDE && fabs(pan->speed) > 72 && now - pan->last_us < 135000;
    *pan = (PtPan){
        .phase = braking ? PT_BRAKE : PT_PRESS, .down_us = now, .last_us = now, .stamp_ms = stamp};
}

// On a clear vertical stroke, start earlier. Keep the normal dead zone
// for resting fingers, diagonal motion and long presses.
bool pt_vertical_intent(double x, double y, int64_t elapsed_us) {
    return elapsed_us >= 0 && elapsed_us <= 90000 && fabs(y) >= 5 && fabs(y) >= 2.5 * fabs(x);
}

bool pt_past_slop(double x, double y) {
    return fabs(x) >= 9 || fabs(y) >= 9;
}

bool pt_start_drag(PtPan *pan, int64_t now, double x, double y) {
    if (pan->phase != PT_PRESS && pan->phase != PT_BRAKE)
        return false;
    if (now - pan->down_us >= PT_HOLD_MS * 1000 || !isfinite(x) || !isfinite(y))
        return false;
    if (fabs(x) > 1.2 * fabs(y))
        pan->axis = PT_HORIZONTAL;
    else if (fabs(x) > fabs(y))
        return false; // ambiguous diagonal, let the widget handle it
    pan->phase = PT_DRAG;
    return true;
}

static double sample_seconds(PtPan *pan, int64_t now, uint32_t stamp) {
    // Unsigned subtraction also works across the source clock wrapping.
    const uint32_t elapsed = stamp - pan->stamp_ms;
    double dt = (double)(now - pan->last_us) / 1e6;
    if (stamp && pan->stamp_ms && elapsed > 0 && elapsed < 250)
        dt = elapsed / 1000.0;
    pan->last_us = now;
    pan->stamp_ms = stamp;
    return fmax(.002, dt);
}

double pt_move(PtPan *pan, int64_t now, uint32_t stamp, double x, double y) {
    const double position = pan->axis == PT_HORIZONTAL ? x : y;
    if (pan->phase != PT_DRAG || !isfinite(position) || now < pan->last_us)
        return 0;
    const double delta = pan->position - position;
    const double dt = sample_seconds(pan, now, stamp);
    if (dt > .09)
        pan->speed = 0;
    const double raw = clamp(delta / dt, -2700, 2700);
    // Match the same time constant at 60 Hz and 120 Hz.
    pan->speed += (1 - exp(-dt / .025)) * (raw - pan->speed);
    pan->position = position;
    return delta;
}

PtRelease pt_release(PtPan *pan, int64_t now, double x, double y) {
    const PtPhase was = pan->phase;
    pan->phase = PT_IDLE;
    if (now < pan->last_us || !isfinite(x) || !isfinite(y))
        return PT_NO_ACTION;
    if (was == PT_PRESS && now - pan->down_us < PT_HOLD_MS * 1000 && !pt_past_slop(x, y))
        return PT_TAP;
    if (was != PT_DRAG)
        return PT_NO_ACTION;
    const int64_t pause = now - pan->last_us;
    pan->speed *= clamp((90000.0 - (double)pause) / 60000.0, 0, 1);
    if (fabs(pan->speed) <= 130)
        return PT_NO_ACTION;
    pan->last_us = now;
    pan->phase = PT_GLIDE;
    return PT_FLING;
}

bool pt_step(PtPan *pan, int64_t now, double *pixels) {
    *pixels = 0;
    if (pan->phase != PT_GLIDE)
        return false;
    const double dt = (double)(now - pan->last_us) / 1e6;
    if (dt > .11 || fabs(pan->speed) < 48) {
        pan->phase = PT_IDLE;
        return false;
    }
    if (dt <= 0)
        return true;
    // Integrate exponential drag exactly between two frame timestamps.
    const double decay = pan->axis == PT_HORIZONTAL ? 7.2 : 5.9;
    const double fade = exp(-decay * dt);
    *pixels = pan->speed * (1 - fade) / decay;
    pan->speed *= fade;
    pan->last_us = now;
    return true;
}
