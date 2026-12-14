#include "heightchart.h"
#include "mapview.h"

#include <QMouseEvent>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace {
const QColor kGrid(60, 64, 80);
const QColor kText(160, 166, 180);
constexpr double kHighest = 1.6;    // kilometres
constexpr double kLowest = 0.001;
}

HeightChart::HeightChart(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(130);
    setMouseTracking(true);
}

void HeightChart::setRunners(const Landscape &land, const QVector<Race::Runner> &runners)
{
    lines.clear();
    steps = 10;
    for (const Race::Runner &r : runners) {
        Line line{Palette::methodOnDark(r.key), r.isPlayer(), {}};
        for (const QPointF &place : r.route) line.heights << land.height(place);
        steps = std::max(steps, int(r.route.size()) - 1);
        lines << line;
    }
    // The player's line is drawn last, so it stays on top
    std::stable_partition(lines.begin(), lines.end(), [](const Line &l) { return !l.isPlayer; });
    update();
}

void HeightChart::setMarkedStep(int step)
{
    if (step == marked) return;
    marked = step;
    update();
}

QRectF HeightChart::plot() const { return QRectF(rect()).adjusted(fontMetrics().horizontalAdvance("1000 m") + 18, 12, -16, -fontMetrics().height() - 10); }
double HeightChart::xOf(int step) const { return plot().left() + plot().width() * step / steps; }

double HeightChart::yOf(double height) const
{
    const double h = qBound(kLowest, height, kHighest);
    return plot().top() + plot().height() * std::log10(kHighest / h) / std::log10(kHighest / kLowest);
}

void HeightChart::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(Palette::kBackground);
    p.drawRoundedRect(rect(), 6, 6);

    const QRectF area = plot();
    for (double height : {1.0, 0.1, 0.01, 0.001}) {
        const double y = std::round(yOf(height)) + 0.5;
        p.setPen(kGrid);
        p.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        p.setPen(kText);
        p.drawText(QRectF(0, y - 10, area.left() - 7, 20), Qt::AlignRight | Qt::AlignVCenter,
                   QString("%1 m").arg(qRound(height * 1000)));
    }
    const int every = steps > 20 ? 10 : 5;
    for (int step = 0; step <= steps; step += every)
        p.drawText(QRectF(xOf(step) - 25, area.bottom() + 5, 50, fontMetrics().height()), Qt::AlignCenter, step ? QString::number(step) : "start");
    if (marked >= 0) {
        p.setPen(QPen(QColor(78, 110, 242), 1.5));
        p.drawLine(QPointF(xOf(marked), area.top()), QPointF(xOf(marked), area.bottom()));
    }

    for (const Line &line : lines) {
        QPolygonF points;
        for (int i = 0; i < line.heights.size(); ++i) points << QPointF(xOf(i), yOf(line.heights[i]));
        const double width = line.isPlayer ? 3.0 : 1.8;
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(line.color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPolyline(points);
        p.setPen(Qt::NoPen);
        p.setBrush(line.color);
        p.drawEllipse(points.last(), width + 1.2, width + 1.2);
    }
}

void HeightChart::mouseMoveEvent(QMouseEvent *event)
{
    emit pointed(qBound(0, qRound((event->pos().x() - plot().left()) / plot().width() * steps), steps));
}

void HeightChart::leaveEvent(QEvent *) { emit pointed(-1); }
