#pragma once
#include "landscape.h"

#include <QPointF>
#include <QStringList>
#include <QVector>

// A method that looks for the deepest point. It only knows what the ground is
// like where it has been; one step is one move on the map.
class Optimizer
{
public:
    static constexpr double kReach = 2.5;     // the longest move in kilometres, the same for everyone
    static constexpr int kMaxSteps = 100;

    virtual ~Optimizer() = default;
    virtual QStringList pseudocode() const = 0;
    virtual QString about() const = 0;             // one short sentence
    virtual bool usesStepSize() const { return false; }
    virtual QVector<QPointF> shape() const { return {}; }   // places it keeps in mind, to draw them

    void attach(const Landscape *landscape, const QPointF &start);
    void setStepSize(double factor) { stepSize = factor; }
    void step();

    QPointF place() const { return places.last(); }
    const QVector<QPointF> &route() const { return places; }
    int steps() const { return places.size() - 1; }
    int arrived() const { return arrivedAfter; }   // the number of steps it took, or -1
    bool isFinished() const;                       // arrived, stuck or out of steps
    int currentLine() const { return line; }       // of the pseudocode

    // Why a route ended where it did, e.g. "at a saddle point"
    static QString outcome(const Landscape &land, const QVector<QPointF> &route);
    static QPointF limited(const QPointF &from, const QPointF &move);   // not too far and not off the map

protected:
    const Landscape *land = nullptr;
    double stepSize = 1.0;
    int line = -1;

    virtual void begin() {}
    virtual QPointF next() = 0;                 // the place after one step
    virtual bool canRest() const { return true; }   // false if it may move again after standing still

private:
    QVector<QPointF> places;
    int arrivedAfter = -1;
};
