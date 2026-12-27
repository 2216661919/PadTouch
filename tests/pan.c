#include "pan.h"
#include "check.h"
#include <math.h>

static void taps(void) {
    PtPan p = {0};
    pt_press(&p, 0, 1);
    CHECK(!pt_past_slop(-8.9, 2));
    CHECK(pt_vertical_intent(2, 5, 80000));
    CHECK(pt_vertical_intent(-1, -6, 12000));
    CHECK(!pt_vertical_intent(1, 4.9, 16000));
    CHECK(!pt_vertical_intent(3, 6, 16000));
    CHECK(!pt_vertical_intent(0, 6, 92000));
    CHECK(!pt_vertical_intent(0, 6, -1));
    CHECK(pt_release(&p, 82000, 0, 0) == PT_TAP);
    CHECK(pt_release(&p, 92000, 0, 0) == PT_NO_ACTION);
    pt_press(&p, 100000, 5);
    CHECK(pt_release(&p, 150000, 9, 0) == PT_NO_ACTION);
    pt_press(&p, 0, 1);
    CHECK(pt_release(&p, PT_HOLD_MS * 1000, 0, 0) == PT_NO_ACTION);
    pt_press(&p, 0, 1);
    CHECK(!pt_start_drag(&p, PT_HOLD_MS * 1000, 22, 2));
    p.phase = PT_SELECT;
    CHECK(!pt_start_drag(&p, 1000, 100, 100));
    CHECK(pt_release(&p, 450000, 0, 0) == PT_NO_ACTION);
    pt_press(&p, 0, 1);
    CHECK(!pt_start_drag(&p, 40000, 11, 10));
    CHECK(!pt_start_drag(&p, 40000, NAN, 0));
    CHECK(pt_release(&p, 40000, INFINITY, 0) == PT_NO_ACTION);
}

static PtPan fling(PtAxis axis, int sign) {
    PtPan p = {0};
    pt_press(&p, 0, 300);
    const double x = axis == PT_HORIZONTAL ? -40 * sign : 1;
    const double y = axis == PT_VERTICAL ? -40 * sign : 1;
    CHECK(pt_start_drag(&p, 40000, x, y));
    CHECK(p.axis == axis);
    CHECK(pt_move(&p, 40000, 340, x, y) == sign * 40);
    CHECK(pt_release(&p, 41000, x, y) == PT_FLING);
    return p;
}

static double travel(PtPan p, int hz) {
    double distance = 0;
    const int frames = hz / 5;
    const int64_t start = p.last_us;
    for (int i = 1; i <= frames; ++i) {
        double delta = 0;
        if (!pt_step(&p, start + 200000LL * i / frames, &delta))
            break;
        distance += delta;
    }
    return distance;
}

static void coast(PtAxis axis, int sign) {
    PtPan p = fling(axis, sign);
    const double pixels = travel(p, 60);
    CHECK(pixels * sign > 60);
    CHECK(fabs(pixels - travel(p, 120)) < 1e-6);
    CHECK(fabs(pixels - travel(p, 30)) < 1e-6);
    double delta = 1;
    CHECK(pt_step(&p, 41000, &delta) && delta == 0);
    CHECK(pt_step(&p, 49000, &delta) && delta * sign > 0);
    pt_press(&p, 54000, 352);
    CHECK(p.phase == PT_BRAKE);
    CHECK(pt_release(&p, 56000, 0, 0) == PT_NO_ACTION);
    CHECK(!pt_step(&p, 65000, &delta));
    p = fling(axis, sign);
    CHECK(!pt_step(&p, 190000, &delta) && delta == 0);
    CHECK(p.phase == PT_IDLE);
}

static void timing(void) {
    PtPan p = {0};
    pt_press(&p, 1000, UINT32_MAX - 9);
    CHECK(pt_start_drag(&p, 22000, 0, -20));
    CHECK(pt_move(&p, 22000, 10, 0, -20) == 20);
    CHECK(fabs(p.speed - 1000 * (1 - exp(-.020 / .025))) < .01);
    CHECK(pt_move(&p, 21000, 11, 0, -30) == 0);
    CHECK(pt_move(&p, 23000, 14, 0, NAN) == 0);
    CHECK(pt_release(&p, 116000, 0, -20) == PT_NO_ACTION);
    pt_press(&p, 120000, 12);
    CHECK(pt_start_drag(&p, 131000, 0, 40));
    CHECK(pt_move(&p, 131000, 12, 0, 40) == -40);
    CHECK(fabs(p.speed) <= 2700);
    CHECK(pt_move(&p, 172000, 53, 0, -200) == 240);
    CHECK(p.speed > 0);
    CHECK(pt_release(&p, 172000, 0, -200) == PT_FLING);
    pt_press(&p, 180000, 61);
    CHECK(pt_start_drag(&p, 200000, 24, 0));
    CHECK(pt_move(&p, 200000, 81, 24, 0) == -24);
    CHECK(p.speed < 0);
}

int main(void) {
    taps();
    timing();
    for (int sign = -1; sign <= 1; sign += 2) {
        coast(PT_HORIZONTAL, sign);
        coast(PT_VERTICAL, sign);
    }
    printf("%u pan checks passed\n", checks);
}
