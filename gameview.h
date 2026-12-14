#pragma once
#include "mapview.h"
#include "race.h"

#include <QWidget>
#include <memory>

class HeightChart;
class QLabel;
class QTimer;
class Standings;

// The game: the player's map on the left, everyone's heights on the right
class GameView : public QWidget
{
    Q_OBJECT
public:
    explicit GameView(QWidget *parent = nullptr);

    void startRace(const Terrain &t);
    void restart() { startRace(terrain); }
    void giveUp();
    void replay();
    void stopReplay();
    void setStepsPerSecond(double sps) { stepsPerSecond = sps; }

    const Race *race() const { return current.get(); }
    bool isOver() const { return current && current->isOver(); }

signals:
    void changed();                         // a step was made or the race is over
    void finished(const QString &summary);

private:
    Terrain terrain;
    std::unique_ptr<Race> current;
    MapView *map;
    Standings *standings;
    HeightChart *chart;
    QLabel *headline;
    QTimer *replayTimer;
    int replayStep = -1;
    double stepsPerSecond = 3.0;

    void jump(const QPointF &move);
    void showEveryone();
    void showStep(int step);   // -1 = the end
    void showEnd();
    int longestRoute() const;
    QString summary() const;
};
