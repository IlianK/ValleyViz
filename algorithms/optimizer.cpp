#include "optimizer.h"

#include <algorithm>
#include <cmath>

namespace {
// The longest distance from the last place to the ones shortly before it
double lately(const QVector<QPointF> &route, int count)
{
    double most = 0.0;
    for (int i = std::max(0, int(route.size()) - count); i < route.size(); ++i)
        most = std::max(most, distance(route[i], route.last()));
    return most;
}
}

void Optimizer::attach(const Landscape *landscape, const QPointF &start)
{
    land = landscape;
    places = {start};
    arrivedAfter = -1;
    line = -1;
    begin();
}

void Optimizer::step()
{
    if (arrivedAfter >= 0) return;
    places << next();
    if (land->isGoal(place()))
        arrivedAfter = steps();
}

bool Optimizer::isFinished() const
{
    if (arrivedAfter >= 0 || steps() >= kMaxSteps) return true;
    return canRest() && steps() >= 12 && lately(places, 12) < 0.001;
}

QPointF Optimizer::limited(const QPointF &from, const QPointF &move)
{
    const double length = std::hypot(move.x(), move.y());
    return Landscape::inside(from + move * (length > kReach ? kReach / length : 1.0));
}

QString Optimizer::outcome(const Landscape &land, const QVector<QPointF> &route)
{
    const QPointF place = route.last();
    const bool resting = lately(route, 6) < 0.05;
    const QPointF slope = land.slope(place);
    auto atEdge = [](double v) { return v < 0.01 || v > Landscape::kSize - 0.01; };

    if (land.isGoal(place)) return "arrived";
    if (resting && (atEdge(place.x()) || atEdge(place.y()))) return "stuck at the edge of the map";
    if (resting && std::hypot(slope.x(), slope.y()) < 0.01) {
        const Curvature c = land.curvature(place);
        if (c.smallest() > 0) return "in a local minimum";
        return c.largest() < 0 ? "stuck at a maximum" : "at a saddle point";
    }
    double path = 0.0;
    const int from = std::max(0, int(route.size()) - 6);
    for (int i = from + 1; i < route.size(); ++i)
        path += distance(route[i], route[i - 1]);
    if (path > 1 && path > 3 * distance(route[from], place)) return "jumping back and forth";
    return distance(place, land.goal()) < 1 ? "almost there" : "still on the way";
}
