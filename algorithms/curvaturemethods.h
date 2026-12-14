#pragma once
#include "optimizer.h"

// Methods that also use the curvature, to guess where the ground will be flat

class Newton : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "uses the curvature to guess where it's flat"; }

protected:
    QPointF next() override;
};

// Newton's method with the idea of Levenberg and Marquardt: careful until it works
class DampedNewton : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "like Newton, but careful: never goes up"; }

protected:
    void begin() override { caution = 0.05; }
    QPointF next() override;

private:
    double caution = 0.05;
};
