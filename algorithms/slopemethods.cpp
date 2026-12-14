#include "slopemethods.h"

QStringList GradientDescent::pseudocode() const
{
    return {
        "gradientDescent(start):",
        "  x = start",
        "  repeat until x is at the goal:",
        "    g = slope(x)   // points uphill",
        "    x = x - rate * g",
    };
}

QPointF GradientDescent::next()
{
    line = 4;
    return limited(place(), land->slope(place()) * (-8.0 * stepSize));
}

QStringList Momentum::pseudocode() const
{
    return {
        "momentum(start):",
        "  x = start; v = 0",
        "  repeat until x is at the goal:",
        "    g = slope(x)",
        "    v = 0.7 * v - rate * g   // keeps rolling",
        "    x = x + v",
    };
}

QPointF Momentum::next()
{
    line = 5;
    const QPointF to = limited(place(), speed * 0.7 - land->slope(place()) * (5.0 * stepSize));
    speed = to - place();
    return to;
}
