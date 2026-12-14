#pragma once
#include <QPointF>
#include <QString>
#include <QStringList>
#include <functional>

// Random numbers that are the same for the same seed on every computer
class Random
{
public:
    explicit Random(quint32 seed) : state(seed) {}
    double next();   // from 0 up to, but not including, 1

private:
    quint32 state;
};

// How the slope changes around a point
struct Curvature {
    double xx = 0.0;
    double xy = 0.0;
    double yy = 0.0;
    double smallest() const;   // in the direction where it is smallest; negative at a saddle point or a maximum
    double largest() const;
};

// Mountains given by a formula. Places and heights are in kilometres; heights are above the deepest point.
class Landscape
{
public:
    static constexpr double kSize = 10.0;         // the map is a square this wide
    static constexpr double kGoalRadius = 0.15;   // this close to the deepest point counts as arrived

    static QStringList keys();
    static QString displayName(const QString &key);

    // The same key and seed always give the same landscape
    Landscape(const QString &key, quint32 seed);

    QString key() const { return landscapeKey; }
    QString hint() const;
    double height(const QPointF &p) const;
    QPointF slope(const QPointF &p) const;   // points uphill
    Curvature curvature(const QPointF &p) const;
    QPointF start() const { return startPlace; }
    QPointF goal() const { return goalPlace; }
    bool isGoal(const QPointF &p) const;

    static QPointF inside(const QPointF &p);   // the nearest place on the map

private:
    QString landscapeKey;
    std::function<double(double, double)> formula;   // for -1 to 1 in both directions
    double cosine = 1.0;
    double sine = 0.0;
    double mirror = 1.0;
    double base = 0.0;
    double scale = 1.0;
    QPointF startPlace;
    QPointF goalPlace;

    double raw(const QPointF &p) const;
    void findGoal(double highest);
    QPointF findStart(Random &random) const;
};

double distance(const QPointF &a, const QPointF &b);
