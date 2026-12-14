#pragma once
#include "mapview.h"
#include "algorithms/optimizer.h"

#include <QElapsedTimer>
#include <memory>

class QTimer;

// Watches one method at work: a map with one route that grows step by step
class RunView : public MapView
{
    Q_OBJECT
public:
    explicit RunView(QWidget *parent = nullptr);
    ~RunView() override;

    void setTerrain(const Terrain &t);   // also starts again from the landscape's own start
    void startFrom(const QPointF &place);
    void chooseMethod(const QString &key);
    void setStepSize(double factor);
    void setStepsPerSecond(double sps);

    void play();
    void pause();
    void stepOnce();
    void restart();
    void advance(int steps, int glideMs);   // for a clock shared by several views

    QString methodKey() const { return key; }
    const Optimizer &method() const { return *optimizer; }
    const Landscape &landscape() const { return *terrain.land; }
    bool isRunning() const { return running; }
    bool isFinished() const { return optimizer->isFinished(); }
    QPointF startPlace() const { return start; }
    double height() const;
    double steepness() const;   // how much the ground falls, e.g. 0.1 = 10 m every 100 m

signals:
    void methodChanged();
    void stepped();
    void runningChanged(bool running);
    void finished(const QString &summary);

private:
    Terrain terrain;
    QPointF start;
    QString key = "GradientDescent";
    double stepSize = 1.0;
    std::unique_ptr<Optimizer> optimizer;
    bool running = false;
    QTimer *timer;
    QElapsedTimer frameClock;
    double stepsPerSecond = 3.0;
    double carry = 0.0;

    void onTick();
    void setRunning(bool on);
    void showRoute();
};
