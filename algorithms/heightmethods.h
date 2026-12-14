#pragma once
#include "optimizer.h"

// Methods that only compare heights

class NelderMead : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "three scouts, the highest one moves"; }
    QVector<QPointF> shape() const override { return scouts; }

protected:
    void begin() override;
    QPointF next() override;

private:
    QVector<QPointF> scouts;   // always from the lowest to the highest
    void sortScouts();
};

class SimulatedAnnealing : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "jumps at random, at first also uphill"; }

protected:
    void begin() override;
    QPointF next() override;
    bool canRest() const override { return false; }

private:
    Random random{1};
    double heat = 1.0;
};
