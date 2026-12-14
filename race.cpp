#include "race.h"
#include "algorithms/algorithmregistry.h"

#include <algorithm>

Race::Race(std::shared_ptr<const Landscape> landscape)
    : land(std::move(landscape))
    , route{land->start()}
{
    for (const QString &key : AlgorithmRegistry::keys()) {
        rivals.emplace_back(key, AlgorithmRegistry::create(key));
        rivals.back().second->attach(land.get(), land->start());
    }
}

bool Race::stepRivals()
{
    bool any = false;
    for (auto &rival : rivals) {
        if (rival.second->arrived() >= 0 || rival.second->steps() >= kMaxSteps) continue;
        rival.second->step();
        any = true;
    }
    return any;
}

void Race::go(const QPointF &move)
{
    if (over) return;
    route << Optimizer::limited(place(), move);
    stepRivals();
    if (land->isGoal(place()))
        arrivedAfter = steps();
    if (arrivedAfter >= 0 || steps() >= kMaxSteps)
        giveUp();
}

// The methods go on, to see how far they would have come
void Race::giveUp()
{
    over = true;
    while (stepRivals()) {}
}

QVector<Race::Runner> Race::runners() const
{
    QVector<Runner> list{{QString(), "You", QString(), route, arrivedAfter}};
    for (const auto &rival : rivals)
        list.append({rival.first, AlgorithmRegistry::displayName(rival.first), rival.second->about(),
                     rival.second->route(), rival.second->arrived()});
    return list;
}

QVector<Race::Runner> Race::ranking() const
{
    QVector<Runner> list = runners();
    auto rank = [this](const Runner &r) { return r.arrived >= 0 ? double(r.arrived) : 1000 + land->height(r.route.last()); };
    std::stable_sort(list.begin(), list.end(), [&](const Runner &a, const Runner &b) { return rank(a) < rank(b); });
    return list;
}
