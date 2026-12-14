#pragma once
#include "mapview.h"

#include <QElapsedTimer>
#include <QVector>
#include <QWidget>

class QLabel;
class QTimer;
class RunView;

// Every method at once on the same landscape. One clock gives each of them the
// same number of steps, and at the end they are ranked.
class CompareView : public QWidget
{
    Q_OBJECT
public:
    explicit CompareView(QWidget *parent = nullptr);

    void setTerrain(const Terrain &t, const QPointF &start);
    void setFog(bool on);
    void setStepSize(double factor);
    void setStepsPerSecond(double sps) { stepsPerSecond = sps; }
    void play();
    void pause();
    void stepOnce();
    void restart();
    bool isFinished() const;

signals:
    void runningChanged(bool running);
    void finished(const QString &summary);

private:
    struct Lane {
        RunView *view = nullptr;
        QString name;
        QLabel *stats = nullptr;
        QLabel *badge = nullptr;
    };
    QVector<Lane> lanes;
    QTimer *clock;
    QElapsedTimer frameClock;
    double stepsPerSecond = 3.0;
    double carry = 0.0;

    QWidget *createLane(const QString &key);
    void advance(int steps, int glideMs);
    void stopClock();
    void updateStats(int index);
    void announceResult();
    static void setBadge(QLabel *badge, const QString &text, const char *color);
};
