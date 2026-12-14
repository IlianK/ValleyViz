#include "runview.h"
#include "algorithms/algorithmregistry.h"

#include <QTimer>
#include <cmath>

RunView::RunView(QWidget *parent)
    : MapView(parent)
    , optimizer(AlgorithmRegistry::create(key))
{
    timer = new QTimer(this);
    timer->setTimerType(Qt::PreciseTimer);
    timer->setInterval(16);
    connect(timer, &QTimer::timeout, this, &RunView::onTick);
    connect(this, &MapView::clicked, this, &RunView::startFrom);
}

RunView::~RunView() = default;

void RunView::setTerrain(const Terrain &t)
{
    MapView::setTerrain(t);
    terrain = t;
    start = t.land->start();
    restart();
}

void RunView::startFrom(const QPointF &place)
{
    start = place;
    restart();
}

void RunView::chooseMethod(const QString &newKey)
{
    auto created = AlgorithmRegistry::create(newKey);
    if (!created) return;
    key = newKey;
    optimizer = std::move(created);
    if (terrain.land) restart();
    emit methodChanged();
}

void RunView::setStepSize(double factor)
{
    stepSize = factor;
    if (terrain.land) restart();
}

void RunView::setStepsPerSecond(double sps) { stepsPerSecond = sps; }

void RunView::restart()
{
    setRunning(false);
    optimizer->setStepSize(stepSize);
    optimizer->attach(terrain.land.get(), start);
    showRoute();
    emit stepped();
}

void RunView::play()
{
    if (isFinished()) restart();
    carry = 1.0;   // the first step comes at once
    frameClock.start();
    setRunning(true);
}

void RunView::pause() { setRunning(false); }

void RunView::stepOnce()
{
    setRunning(false);
    advance(1, 250);
}

void RunView::advance(int steps, int glideMs)
{
    if (isFinished()) return;
    for (int i = 0; i < steps && !isFinished(); ++i)
        optimizer->step();
    if (glideMs > 30) glide(glideMs);
    showRoute();
    emit stepped();
    if (!isFinished()) return;
    setRunning(false);
    const QString name = AlgorithmRegistry::displayName(key);
    emit finished(optimizer->arrived() >= 0
                      ? QString("%1 found the deepest point in %2 steps").arg(name).arg(optimizer->arrived())
                      : QString("%1 stopped after %2 steps, %3 too high: %4")
                            .arg(name).arg(optimizer->steps())
                            .arg(metres(height()), Optimizer::outcome(*terrain.land, optimizer->route())));
}

void RunView::onTick()
{
    carry += stepsPerSecond * qMin<qint64>(frameClock.restart(), 100) / 1000.0;
    const int steps = int(carry);
    if (steps < 1) return;
    carry -= steps;
    advance(steps, steps == 1 ? int(qMin(320.0, 700.0 / stepsPerSecond)) : 0);
}

void RunView::setRunning(bool on)
{
    if (on)
        timer->start();
    else
        timer->stop();
    if (running == on) return;
    running = on;
    emit runningChanged(on);
}

void RunView::showRoute()
{
    setWalkers({{optimizer->route(), Palette::method(key), true, optimizer->shape()}});
}

double RunView::height() const { return terrain.land->height(optimizer->place()); }

double RunView::steepness() const
{
    const QPointF slope = terrain.land->slope(optimizer->place());
    return std::hypot(slope.x(), slope.y());
}
