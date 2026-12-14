#include "heightmethods.h"

#include <algorithm>
#include <cmath>

QStringList NelderMead::pseudocode() const
{
    return {
        "nelderMead(start):",
        "  a, b, c = three places around start",
        "  repeat until a is at the goal:",
        "    sort a, b, c by height   // c is the highest",
        "    m = middle of a and b",
        "    r = c mirrored at m",
        "    if r is lower than a:",
        "      c = r, or twice as far if that is lower",
        "    else if r is lower than b: c = r",
        "    else if a place closer to m is lower: c = that",
        "    else: move b and c closer to a",
    };
}

void NelderMead::begin()
{
    const QPointF start = place();
    scouts = {start, start + QPointF(start.x() < Landscape::kSize / 2 ? 1 : -1, 0),
              start + QPointF(0, start.y() < Landscape::kSize / 2 ? 1 : -1)};
    sortScouts();
}

void NelderMead::sortScouts()
{
    std::stable_sort(scouts.begin(), scouts.end(),
                     [this](const QPointF &a, const QPointF &b) { return land->height(a) < land->height(b); });
}

QPointF NelderMead::next()
{
    const QPointF best = scouts[0], good = scouts[1], worst = scouts[2];
    const QPointF middle = (best + good) / 2, away = middle - worst;
    auto height = [this](const QPointF &p) { return land->height(p); };

    const QPointF mirrored = limited(middle, away);
    if (height(mirrored) < height(best)) {
        line = 7;
        const QPointF further = limited(middle, away * 2);
        scouts[2] = height(further) < height(mirrored) ? further : mirrored;
    } else if (height(mirrored) < height(good)) {
        line = 8;
        scouts[2] = mirrored;
    } else {
        const QPointF nearer = limited(middle, away * (height(mirrored) < height(worst) ? 0.5 : -0.5));
        if (height(nearer) < std::min(height(mirrored), height(worst))) {
            line = 9;
            scouts[2] = nearer;
        } else {
            line = 10;
            scouts = {best, (best + good) / 2, (best + worst) / 2};
        }
    }
    sortScouts();
    return scouts[0];
}

QStringList SimulatedAnnealing::pseudocode() const
{
    return {
        "simulatedAnnealing(start):",
        "  x = start; heat = 1",
        "  repeat until x is at the goal:",
        "    y = random place near x   // closer when cooler",
        "    up = height(y) - height(x)",
        "    if up < 0: x = y",
        "    else if random() < exp(-up / heat): x = y",
        "    else: stay at x",
        "    cool down a little",
    };
}

void SimulatedAnnealing::begin()
{
    // The same start gives the same jumps, so a run can be repeated
    random = Random(quint32(qRound64(place().x() * 1e6)) ^ quint32(qRound64(place().y() * 1e6)) * 31u);
    heat = 1.0;
}

QPointF SimulatedAnnealing::next()
{
    const double angle = 2 * M_PI * random.next();
    const double length = (0.3 + kReach * heat) * std::sqrt(random.next());
    const QPointF to = limited(place(), QPointF(std::cos(angle), std::sin(angle)) * length);
    const double up = land->height(to) - land->height(place());
    const double chance = random.next();
    const double before = heat;
    heat *= 0.95;
    if (up < 0) {
        line = 5;
        return to;
    }
    if (chance < std::exp(-up / (0.05 * before))) {
        line = 6;
        return to;
    }
    line = 7;
    return place();
}
