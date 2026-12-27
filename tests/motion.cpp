#include "pad-motion.h"
#include "check.h"

static void swipe(double dt, int sign) {
    PadMotion m;
    double t = 0;
    m.reset(0);
    while (t < 80) {
        t += dt;
        m.sample(t, t * 0.001 * sign);
    }
    const double speed = m.velocity(t);
    CHECK(std::abs(speed - sign) < 0.001);
    CHECK(m.target(false, false, false, speed) == sign);
    CHECK(m.target(false, false, false, m.velocity(t + 105)) == 0);
    CHECK(m.target(false, true, false, speed) == 0);

    m.reset(0);
    t = 0;
    while (t < 390) {
        t += dt;
        m.sample(t, sign * t * 0.0019);
    }
    CHECK(m.target(false, false, false, m.velocity(t)) == sign);
    double pos = m.last;
    for (double turn = t + 100; t < turn;) {
        t += dt;
        pos -= sign * dt * 0.0025;
        m.sample(t, pos);
    }
    CHECK(m.target(false, false, false, m.velocity(t)) == 0);
    CHECK(m.target(false, false, false, m.velocity(t + 140)) == sign);
    CHECK(std::abs(m.velocity(t)) <= 6);
}

static void catch_and_lift() {
    PadMotion m;
    m.reset(5, .36);
    CHECK(m.target(false, false, true, m.velocity(7)) == 0);
    m.reset(5, -.65);
    CHECK(m.target(false, false, true, m.velocity(11)) == -1);
    m.sample(12, -.39);
    m.sample(32, -.18);
    CHECK(m.target(false, false, true, m.velocity(33)) == 0);
    m.reset(0);
    m.sample(32, -.18);
    CHECK(m.target(true, false, false, m.velocity(220)) == 0);
    m.reset(0);
    m.sample(28, -.12);
    CHECK(m.target(true, false, false, m.velocity(35)) == -1);
    m.reset(0);
    m.sample(33, -.72);
    m.sample(65, -.5);
    CHECK(m.target(true, false, false, m.velocity(70)) == 0);
    m.reset(0);
    m.sample(64, .24);
    CHECK(m.target(false, false, false, m.velocity(5050)) == 1);
    m.reset(0);
    m.sample(0, .01);
    CHECK(m.velocity(0) == 0);
}

static void bad_samples() {
    PadMotion m;
    m.reset(NAN, NAN);
    CHECK(m.target(false, false, false, m.velocity(52)) == 0);
    CHECK(m.count == 0);
    m.sample(1, 0);
    m.sample(40, .3);
    m.sample(12, -.4);
    m.sample(48, INFINITY);
    m.sample(NAN, -.75);
    CHECK(m.last == .3);
    CHECK(m.velocity(NAN) == 0);
    CHECK(m.velocity(35) == 0);
    CHECK(m.target(false, false, false, NAN) == 0);
    m.sample(57, 0);
    m.sample(80, -.1);
    CHECK(m.peak == -.1);
    m.sample(200, -.3);
    CHECK(m.count == 1);
    CHECK(m.velocity(200) == 0);
}

int main() {
    for (int hz : {30, 45, 60, 90, 120, 144, 240, 360, 500, 1000, 2000})
        for (int sign : {-1, 1})
            swipe(1000.0 / hz, sign);
    catch_and_lift();
    bad_samples();
    printf("%u motion checks passed\n", checks);
}
