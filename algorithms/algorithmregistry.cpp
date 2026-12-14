#include "algorithmregistry.h"
#include "curvaturemethods.h"
#include "heightmethods.h"
#include "slopemethods.h"

#include <functional>
#include <vector>

namespace {
struct Entry {
    QString key;
    QString displayName;
    std::function<std::unique_ptr<Optimizer>()> create;
};

template <class T>
Entry entry(const char *key, const char *displayName)
{
    return {QString::fromLatin1(key), QString::fromUtf8(displayName), [] { return std::make_unique<T>(); }};
}

const std::vector<Entry> &registry()
{
    static const std::vector<Entry> list = {
        entry<GradientDescent>("GradientDescent", "Gradient Descent"),
        entry<Momentum>("Momentum", "Momentum"),
        entry<Newton>("Newton", "Newton"),
        entry<DampedNewton>("DampedNewton", "Damped Newton"),
        entry<NelderMead>("NelderMead", "Nelder–Mead"),
        entry<SimulatedAnnealing>("SimulatedAnnealing", "Simulated Annealing"),
    };
    return list;
}
}

QStringList AlgorithmRegistry::keys()
{
    QStringList result;
    for (const Entry &e : registry())
        result << e.key;
    return result;
}

std::unique_ptr<Optimizer> AlgorithmRegistry::create(const QString &key)
{
    for (const Entry &e : registry())
        if (e.key == key)
            return e.create();
    return nullptr;
}

QString AlgorithmRegistry::displayName(const QString &key)
{
    for (const Entry &e : registry())
        if (e.key == key)
            return e.displayName;
    return key;
}
