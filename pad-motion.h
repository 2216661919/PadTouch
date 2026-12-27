#pragma once
// Standalone swipe decisions. Time is monotonic milliseconds, displacement
// is signed and normalized to the viewport. No Qt or X11 dependencies.
#include <algorithm>
#include <cmath>

struct PadMotion {
    struct Point {
        double ms, position;
    };
    static constexpr int capacity = 24;
    Point points[capacity]{};
    int count = 0;
    double peak = 0, last = 0, since = 0;
    bool moved = false;

    void reset(double ms, double position = 0) {
        moved = false;
        count = 0;
        peak = last = since = 0;
        if (!finite(ms, position))
            return;
        points[count++] = {ms, position};
        peak = last = since = position;
    }

    void sample(double ms, double position) {
        if (!finite(ms, position))
            return;
        if (!count) {
            reset(ms, position);
            return;
        }
        const double gap = ms - points[count - 1].ms;
        if (gap < 0 || std::abs(position - last) < 0.00004)
            return;
        moved |= std::abs(position - since) > 0.012;
        // Compare against the peak, so crossing through exactly zero
        // also starts a new stroke on the opposite side.
        if (position * peak < 0 || std::abs(position) > std::abs(peak) || gap > 92)
            peak = position;
        last = position;
        if (gap > 92)
            count = 0;
        append({ms, position});
    }

    double velocity(double now) const {
        if (count < 2 || !std::isfinite(now))
            return 0;
        const double end = points[count - 1].ms;
        const double gap = now - end;
        if (gap < 0 || gap >= 88)
            return 0;
        const double speed = slope(end, reversalStart(end));
        return speed * std::clamp((88.0 - gap) / 58.0, 0.0, 1.0);
    }

    double target(bool up, bool cancel, bool caught, double speed) const {
        if (cancel || !count || !finite(last, speed))
            return 0;
        const double distance = std::abs(last);
        const double direction = last > 0 ? 1.0 : -1.0;
        if (caught && !moved)
            return distance >= 0.5 ? direction : 0;
        const Thresholds &policy = up ? lift : slide;
        return policy.commits(distance, std::abs(peak), direction * speed) ? direction : 0;
    }

  private:
    struct Thresholds {
        double commitDistance, flingDistance, flingSpeed, reverseDistance, reverseSpeed;

        bool commits(double distance, double extent, double forwardSpeed) const {
            if (forwardSpeed < -reverseSpeed &&
                (distance < 0.38 || (distance < 0.78 && extent - distance > reverseDistance)))
                return false;
            return distance > commitDistance ||
                   (distance > flingDistance && forwardSpeed > flingSpeed);
        }
    };
    static constexpr Thresholds lift{0.26, 0.07, 1.05, 0.075, 0.70};
    static constexpr Thresholds slide{0.15, 0.037, 0.64, 0.05, 0.42};

    static bool finite(double a, double b) {
        return std::isfinite(a) && std::isfinite(b);
    }

    void append(Point point) {
        // Merge within fixed two-millisecond buckets. A sliding deadline
        // would keep replacing the last point forever on 1 kHz streams.
        if (count > 1 && std::floor(point.ms / 2) == std::floor(points[count - 1].ms / 2)) {
            points[count - 1] = point;
            return;
        }
        if (count == capacity) {
            std::move(points + 1, points + capacity, points);
            --count;
        }
        points[count++] = point;
    }

    // Use the most recent outward extreme as the start of a deliberate return.
    int reversalStart(double end) const {
        int from = 0;
        double extent = std::abs(last) + 0.027;
        for (int i = count - 2; i >= 0; --i) {
            const double age = end - points[i].ms;
            if (age >= 72)
                break;
            const double position = points[i].position;
            if (age >= 5 && position * last > 0 && std::abs(position) > extent) {
                extent = std::abs(position);
                from = i;
            }
        }
        return from;
    }

    // Weighted linear regression in a short window, keeping one predecessor
    // for sparse events. Weights use relative time to avoid large timestamps.
    double slope(double end, int from) const {
        double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int i = count - 1; i >= from; --i) {
            const double x = points[i].ms - end;
            if (x < -66 && i < count - 2)
                break;
            const double weight = 1 / (1 - x / 28);
            const double y = points[i].position;
            sw += weight;
            sx += weight * x;
            sy += weight * y;
            sxx += weight * x * x;
            sxy += weight * x * y;
        }
        const double denom = sw * sxx - sx * sx;
        if (denom < 4)
            return 0;
        const double speed = (sw * sxy - sx * sy) * 1000 / denom;
        return std::isfinite(speed) ? std::clamp(speed, -6.0, 6.0) : 0;
    }
};
