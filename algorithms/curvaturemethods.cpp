#include "curvaturemethods.h"

#include <algorithm>
#include <cmath>

namespace {
// Solves H * move = -slope; no move if there is no single solution
QPointF solve(const Curvature &h, const QPointF &slope)
{
    const double determinant = h.xx * h.yy - h.xy * h.xy;
    if (std::abs(determinant) < 1e-12) return {};
    return {(h.xy * slope.y() - h.yy * slope.x()) / determinant, (h.xy * slope.x() - h.xx * slope.y()) / determinant};
}
}

QStringList Newton::pseudocode() const
{
    return {
        "newton(start):",
        "  x = start",
        "  repeat until x is at the goal:",
        "    g = slope(x)",
        "    H = curvature(x)",
        "    solve H * d = -g   // flat at x + d",
        "    x = x + d   // saddle points are flat, too",
    };
}

QPointF Newton::next()
{
    line = 6;
    return limited(place(), solve(land->curvature(place()), land->slope(place())));
}

QStringList DampedNewton::pseudocode() const
{
    return {
        "dampedNewton(start):",
        "  x = start; c = 0.05   // caution",
        "  repeat until x is at the goal:",
        "    g = slope(x); H = curvature(x)",
        "    if H bends down: add more to c",
        "    solve (H + c) * d = -g",
        "    if height(x + d) < height(x):",
        "      x = x + d; c = c / 4",
        "    else:",
        "      c = c * 4   // stay, be more careful",
    };
}

QPointF DampedNewton::next()
{
    Curvature h = land->curvature(place());
    const double extra = caution + std::max(0.0, -1.5 * h.smallest());
    h.xx += extra;
    h.yy += extra;
    const QPointF to = limited(place(), solve(h, land->slope(place())));
    if (land->height(to) < land->height(place())) {
        line = 7;
        caution /= 4;
        return to;
    }
    line = 9;
    caution = std::max(caution, 0.02) * 4;
    return place();
}
