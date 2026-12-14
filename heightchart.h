#pragma once
#include "race.h"

#include <QVector>
#include <QWidget>

// How high everyone was after each step. Each line of the grid is ten times
// lower than the one above, because the last metres are the interesting ones.
class HeightChart : public QWidget
{
    Q_OBJECT
public:
    explicit HeightChart(QWidget *parent = nullptr);

    void setRunners(const Landscape &land, const QVector<Race::Runner> &runners);
    void setMarkedStep(int step);   // -1 = none

signals:
    void pointed(int step);   // -1 when the mouse leaves

protected:
    void paintEvent(QPaintEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    struct Line {
        QColor color;
        bool isPlayer;
        QVector<double> heights;
    };
    QVector<Line> lines;
    int steps = 10;
    int marked = -1;

    QRectF plot() const;
    double xOf(int step) const;
    double yOf(double height) const;
};
