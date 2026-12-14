#include "compareview.h"
#include "runview.h"
#include "algorithms/algorithmregistry.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

namespace {
const char *kBadgeStyle = "padding: 1px 6px; border-radius: 8px; font-weight: bold; color: white; background: %1;";
const char *kWinColor = "#2f9e5b";
const char *kLoseColor = "#5a6070";
constexpr int kColumns = 3;

QString joinNames(const QStringList &names)
{
    if (names.size() < 2) return names.join(QString());
    return QStringList(names.mid(0, names.size() - 1)).join(", ") + " and " + names.last();
}
}

CompareView::CompareView(QWidget *parent)
    : QWidget(parent)
{
    clock = new QTimer(this);
    clock->setTimerType(Qt::PreciseTimer);
    clock->setInterval(16);
    connect(clock, &QTimer::timeout, this, [this] {
        carry += stepsPerSecond * qMin<qint64>(frameClock.restart(), 100) / 1000.0;
        const int steps = int(carry);
        if (steps < 1) return;
        carry -= steps;
        advance(steps, steps == 1 ? int(qMin(320.0, 700.0 / stepsPerSecond)) : 0);
    });

    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setHorizontalSpacing(12);
    layout->setVerticalSpacing(8);
    const QStringList keys = AlgorithmRegistry::keys();
    for (int i = 0; i < keys.size(); ++i) {
        layout->addWidget(createLane(keys[i]), i / kColumns, i % kColumns);
        layout->setRowStretch(i / kColumns, 1);
        layout->setColumnStretch(i % kColumns, 1);
    }
}

QWidget *CompareView::createLane(const QString &key)
{
    auto *box = new QWidget(this);
    box->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // equal columns
    auto *v = new QVBoxLayout(box);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(2);

    Lane lane;
    lane.name = AlgorithmRegistry::displayName(key);
    auto *header = new QHBoxLayout;
    auto *name = new QLabel(lane.name, box);
    QFont bold = name->font();
    bold.setBold(true);
    name->setFont(bold);
    lane.badge = new QLabel(box);
    lane.badge->hide();
    header->addWidget(name);
    header->addStretch();
    header->addWidget(lane.badge);
    v->addLayout(header);

    lane.stats = new QLabel(box);
    QFont small = lane.stats->font();
    small.setPointSizeF(small.pointSizeF() * 0.9);
    lane.stats->setFont(small);
    lane.stats->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    v->addWidget(lane.stats);

    lane.view = new RunView(box);
    lane.view->chooseMethod(key);
    v->addWidget(lane.view, 1);
    // A click in one map moves the start everywhere, so the comparison stays fair
    const int index = lanes.size();
    connect(lane.view, &MapView::clicked, this, [this](const QPointF &place) {
        for (Lane &l : lanes) l.view->startFrom(place);
        restart();
    });
    connect(lane.view, &RunView::stepped, this, [this, index] { updateStats(index); });
    lanes << lane;
    return box;
}

void CompareView::setTerrain(const Terrain &t, const QPointF &start)
{
    stopClock();
    for (Lane &l : lanes) {
        l.view->setTerrain(t);
        l.view->startFrom(start);
    }
    restart();
}

void CompareView::setFog(bool on)
{
    for (Lane &l : lanes) l.view->setFog(on);
}

void CompareView::setStepSize(double factor)
{
    stopClock();
    for (Lane &l : lanes) l.view->setStepSize(factor);
    restart();
}

void CompareView::play()
{
    if (isFinished()) restart();
    carry = 1.0;
    frameClock.start();
    clock->start();
    emit runningChanged(true);
}

void CompareView::pause() { stopClock(); }

void CompareView::stopClock()
{
    if (!clock->isActive()) return;
    clock->stop();
    emit runningChanged(false);
}

void CompareView::stepOnce()
{
    stopClock();
    advance(1, 250);
}

void CompareView::restart()
{
    stopClock();
    for (int i = 0; i < lanes.size(); ++i) {
        lanes[i].view->restart();
        lanes[i].badge->hide();
        updateStats(i);
    }
}

bool CompareView::isFinished() const
{
    return std::all_of(lanes.cbegin(), lanes.cend(), [](const Lane &l) { return l.view->isFinished(); });
}

void CompareView::advance(int steps, int glideMs)
{
    if (isFinished()) return;
    for (Lane &l : lanes) l.view->advance(steps, glideMs);
    if (!isFinished()) return;
    stopClock();
    announceResult();
}

void CompareView::updateStats(int index)
{
    if (index >= lanes.size() || !lanes[index].view->method().route().size()) return;
    const Lane &l = lanes[index];
    const QString where = l.view->method().arrived() >= 0 ? QString("arrived") : metres(l.view->height()) + " too high";
    l.stats->setText(QString::fromUtf8("%1 steps · %2").arg(l.view->method().steps()).arg(where));
}

void CompareView::setBadge(QLabel *badge, const QString &text, const char *color)
{
    badge->setStyleSheet(QString(kBadgeStyle).arg(color));
    badge->setText(text);
    badge->show();
}

// Whoever arrived first wins; the others are only told why they didn't arrive
void CompareView::announceResult()
{
    int best = Optimizer::kMaxSteps + 1;
    for (const Lane &l : lanes)
        if (l.view->method().arrived() >= 0) best = qMin(best, l.view->method().arrived());
    QStringList winners;
    int arrived = 0;
    for (const Lane &l : lanes) {
        const int steps = l.view->method().arrived();
        if (steps < 0) {
            setBadge(l.badge, Optimizer::outcome(l.view->landscape(), l.view->method().route()), kLoseColor);
            continue;
        }
        ++arrived;
        const int rank = 1 + int(std::count_if(lanes.cbegin(), lanes.cend(), [steps](const Lane &o) {
            return o.view->method().arrived() >= 0 && o.view->method().arrived() < steps;
        }));
        setBadge(l.badge, rank == 1 ? QString("#1") : QString("#%1 +%2 steps").arg(rank).arg(steps - best),
                 rank == 1 ? kWinColor : kLoseColor);
        if (rank == 1) winners << l.name;
    }
    if (winners.isEmpty())
        emit finished("No method found the deepest point");
    else
        emit finished(QString("%1 %2 with %3 steps; %4 of %5 methods found the deepest point")
                          .arg(joinNames(winners), winners.size() > 1 ? "win" : "wins").arg(best).arg(arrived).arg(lanes.size()));
}
