#include "landscape.h"

#include <QVector>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
using Formula = std::function<double(double, double)>;

double square(double x) { return x * x; }

// One wide valley
Formula bowl(Random &r)
{
    const double a = 0.3 * r.next();
    const double b = 0.3 * r.next();
    return [=](double u, double v) { return square(u - a) + 0.55 * square(v - b); };
}

// Steep walls with a river that hardly falls
Formula gorge(Random &r)
{
    const double end = 0.45 + 0.25 * r.next();
    return [=](double u, double v) { return 0.3 * square(u - end) + 0.22 * (std::sqrt(1 + square(v / 0.07)) - 1); };
}

// A curved valley, like Rosenbrock's function
Formula bend(Random &r)
{
    const double end = 0.55 + 0.15 * r.next();
    return [=](double u, double v) { return std::log1p(60 * square(v + 0.45 - 1.5 * u * u) + 2.5 * square(u - end)); };
}

Formula pass(Random &)
{
    return [](double u, double v) { return 2.2 * square(u * u - 0.36) + 0.55 * v * v - 0.16 * u; };
}

// Like Himmelblau's function, but leaning to one side, so only one valley is the deepest
Formula fourValleys(Random &r)
{
    const double lean = 0.35 + 0.1 * r.next();
    return [=](double u, double v) {
        return std::log1p(5 * (square(u * u + 0.2 * v - 0.4) + square(v * v + 0.2 * u - 0.4))) - lean * 0.5 * (u + 0.7 * v);
    };
}

// Almost flat, with one deep hole
Formula highPlain(Random &r)
{
    const double a = 0.45 + 0.2 * r.next();
    const double b = 0.5 * r.next() - 0.1;
    return [=](double u, double v) {
        const double d = square(u - a) + square(v - b);
        return 0.16 * std::sqrt(d + 0.01) - 0.8 * std::exp(-d / 0.06);
    };
}

// A bowl with many dips, like Rastrigin's function
Formula eggBox(Random &r)
{
    const double a = 0.2 + 0.3 * r.next();
    const double b = 0.2 + 0.3 * r.next();
    return [=](double u, double v) {
        return 0.5 * (square(u - a) + square(v - b)) + 0.09 * (2 - std::cos(11 * (u - a)) - std::cos(11 * (v - b)));
    };
}

Formula wildMountains(Random &r)
{
    struct Hill { double a, b, width, height; };
    QVector<Hill> hills;
    for (int i = 0; i < 16; ++i) {
        Hill h;
        h.a = 2 * r.next() - 1;
        h.b = 2 * r.next() - 1;
        h.width = 0.18 + 0.25 * r.next();
        h.height = 1.4 * r.next() - 0.7;
        hills << h;
    }
    return [=](double u, double v) {
        double sum = 0.3 * (u * u + v * v);
        for (const Hill &h : hills)
            sum += h.height * std::exp(-(square(u - h.a) + square(v - h.b)) / (2 * h.width * h.width));
        return sum;
    };
}

struct Kind {
    const char *key;
    const char *name;
    const char *hint;
    double height;    // from the deepest point to the top, in kilometres
    Formula (*make)(Random &);
    QPointF start;    // in the numbers of the formula; null = look for a high place
};

const QVector<Kind> &kinds()
{
    static const QVector<Kind> list = {
        {"Bowl", "Convex quadratic", "One minimum and constant curvature, so a full Newton step leads straight to it.", 1.0, bowl, {-0.75, -0.6}},
        {"Gorge", "Ill-conditioned valley", "Steep across the valley, almost flat along it. Methods that follow the slope oscillate.", 1.1, gorge, {-0.75, 0.22}},
        {"Bend", "Curved valley (Rosenbrock)", "The way to the minimum follows a curve, so the best direction keeps changing.", 1.2, bend, {-0.72, 0.55}},
        {"Pass", "Saddle point", "Two minima with a saddle point between them. The slope is zero there, but it isn't a minimum.", 1.1, pass, {-0.2, 0.75}},
        {"FourValleys", "Four minima (Himmelblau)", "Four local minima, and only one of them is the global minimum.", 1.2, fourValleys, {-0.85, -0.25}},
        {"HighPlain", "Plateau", "Almost no slope, except close to the one deep minimum.", 0.9, highPlain, {-0.6, -0.6}},
        {"EggBox", "Many local minima (Rastrigin)", "A regular pattern of local minima on top of a wide bowl.", 1.1, eggBox, {-0.7, -0.62}},
        {"Wild", "Random terrain", "A sum of random hills and hollows, different every time.", 1.3, wildMountains, {}},
    };
    return list;
}

int indexOf(const QString &key)
{
    for (int i = 0; i < kinds().size(); ++i)
        if (key == QLatin1String(kinds()[i].key))
            return i;
    return 0;
}
}

double Random::next()
{
    state += 0x6d2b79f5u;
    quint32 mixed = (state ^ (state >> 15)) * (state | 1);
    mixed ^= mixed + (mixed ^ (mixed >> 7)) * (mixed | 61);
    return (mixed ^ (mixed >> 14)) / 4294967296.0;
}

double Curvature::smallest() const { return (xx + yy) / 2 - std::hypot((xx - yy) / 2, xy); }
double Curvature::largest() const { return (xx + yy) / 2 + std::hypot((xx - yy) / 2, xy); }

double distance(const QPointF &a, const QPointF &b) { return std::hypot(a.x() - b.x(), a.y() - b.y()); }

QStringList Landscape::keys()
{
    QStringList result;
    for (const Kind &k : kinds())
        result << QString::fromLatin1(k.key);
    return result;
}

QString Landscape::displayName(const QString &key) { return QString::fromUtf8(kinds()[indexOf(key)].name); }
QString Landscape::hint() const { return QString::fromUtf8(kinds()[indexOf(landscapeKey)].hint); }

Landscape::Landscape(const QString &key, quint32 seed)
    : landscapeKey(key)
{
    const int index = indexOf(key);
    const Kind &kind = kinds()[index];
    Random random(seed * 8 + quint32(index));
    formula = kind.make(random);

    // Turned by quarters and a little more, so the corners stay within the formula's square
    const double turn = std::floor(random.next() * 4) * M_PI / 2;
    mirror = random.next() < 0.5 ? -1.0 : 1.0;
    const double angle = turn + (random.next() - 0.5) * 0.35;
    cosine = std::cos(angle);
    sine = std::sin(angle);

    findGoal(kind.height);
    if (kind.start.isNull()) {
        startPlace = findStart(random);
    } else {
        const double half = kSize / 2, u = kind.start.x(), v = kind.start.y();
        startPlace = inside({half * (1 + mirror * (u * cosine + v * sine)), half * (1 - u * sine + v * cosine)});
    }
}

double Landscape::raw(const QPointF &p) const
{
    const double half = kSize / 2;
    const double a = (p.x() - half) / half * mirror;
    const double b = (p.y() - half) / half;
    return formula(a * cosine - b * sine, a * sine + b * cosine);
}

double Landscape::height(const QPointF &p) const { return (raw(p) - base) * scale; }

// Slope and curvature are measured by comparing heights close together
QPointF Landscape::slope(const QPointF &p) const
{
    constexpr double h = 1e-4;
    return {(height(p + QPointF(h, 0)) - height(p - QPointF(h, 0))) / (2 * h),
            (height(p + QPointF(0, h)) - height(p - QPointF(0, h))) / (2 * h)};
}

Curvature Landscape::curvature(const QPointF &p) const
{
    constexpr double h = 1e-3;
    const double here = height(p);
    auto at = [&](double a, double b) { return height(p + QPointF(a * h, b * h)); };
    return {(at(1, 0) - 2 * here + at(-1, 0)) / (h * h),
            (at(1, 1) - at(1, -1) - at(-1, 1) + at(-1, -1)) / (4 * h * h),
            (at(0, 1) - 2 * here + at(0, -1)) / (h * h)};
}

bool Landscape::isGoal(const QPointF &p) const { return distance(p, goalPlace) <= kGoalRadius; }

QPointF Landscape::inside(const QPointF &p) { return {qBound(0.0, p.x(), kSize), qBound(0.0, p.y(), kSize)}; }

// Looks everywhere on a grid, then closer and closer around the best places
void Landscape::findGoal(double highest)
{
    constexpr int cells = 100;
    struct Place { QPointF at; double value; };
    QVector<Place> places;
    places.reserve((cells + 1) * (cells + 1));
    double top = -std::numeric_limits<double>::infinity();
    for (int i = 0; i <= cells; ++i) {
        for (int j = 0; j <= cells; ++j) {
            const QPointF at(kSize * i / cells, kSize * j / cells);
            places.append({at, raw(at)});
            top = std::max(top, places.last().value);
        }
    }
    std::sort(places.begin(), places.end(), [](const Place &a, const Place &b) { return a.value < b.value; });

    Place best = places.first();
    for (int i = 0; i < 30; ++i) {
        Place here = places[i];
        for (double step = kSize / cells; step > 1e-7; step /= 2) {
            bool moved = true;
            while (moved) {
                moved = false;
                for (int dx = -1; dx <= 1; ++dx) {
                    for (int dy = -1; dy <= 1; ++dy) {
                        const QPointF at = inside(here.at + QPointF(dx * step, dy * step));
                        const double value = raw(at);
                        if (value < here.value) {
                            here = {at, value};
                            moved = true;
                        }
                    }
                }
            }
        }
        if (here.value < best.value) best = here;
    }
    goalPlace = best.at;
    base = best.value;
    scale = highest / (top - best.value);
}

// A place that is high up and far from the goal
QPointF Landscape::findStart(Random &random) const
{
    QPointF best;
    double most = -std::numeric_limits<double>::infinity();
    for (int i = 0; i < 60; ++i) {
        const double x = 1 + random.next() * (kSize - 2);
        const QPointF place(x, 1 + random.next() * (kSize - 2));
        const double score = std::min(distance(place, goalPlace), 6.0) / 6.0 + height(place) * 0.5;
        if (score > most) {
            most = score;
            best = place;
        }
    }
    return best;
}
