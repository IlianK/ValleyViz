#pragma once
#include "optimizer.h"

// Methods that only use the slope

class GradientDescent : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "straight down, further where steeper"; }
    bool usesStepSize() const override { return true; }

protected:
    QPointF next() override;
};

class Momentum : public Optimizer
{
public:
    QStringList pseudocode() const override;
    QString about() const override { return "rolls like a ball and keeps some of its speed"; }
    bool usesStepSize() const override { return true; }

protected:
    void begin() override { speed = {}; }
    QPointF next() override;

private:
    QPointF speed;
};
