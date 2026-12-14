#include "gameview.h"
#include "heightchart.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>

// Everyone's place in the race. While it runs: name and height. Afterwards also why they stopped.
class Standings : public QWidget
{
public:
    explicit Standings(QWidget *parent) : QWidget(parent) { setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed); }

    void setRace(const Race &race)
    {
        rows.clear();
        detailed = race.isOver();
        for (const Race::Runner &r : detailed ? race.ranking() : race.runners()) {
            const QPointF place = r.route.last();
            Row row{Palette::methodOnDark(r.key), r.name, r.about, metres(race.landscape().height(place)), r.isPlayer(), r.arrived >= 0};
            if (row.arrived) row.value = QString::fromUtf8("✓ %1 step%2").arg(r.arrived).arg(r.arrived == 1 ? "" : "s");
            if (detailed) row.note = Optimizer::outcome(race.landscape(), r.route);
            rows << row;
        }
        updateGeometry();
        update();
    }

    QSize minimumSizeHint() const override { return sizeHint(); }
    QSize sizeHint() const override { return {300, int(rows.size()) * rowHeight() + 12}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(Palette::kBackground);
        p.drawRoundedRect(rect(), 6, 6);
        QFont normal = font(), bold = font(), small = font();
        bold.setBold(true);
        small.setPointSizeF(small.pointSizeF() * 0.88);
        const int line = fontMetrics().height() + 2;
        for (int i = 0; i < rows.size(); ++i) {
            const Row &r = rows[i];
            const int top = 6 + i * rowHeight() + 3;
            p.setPen(r.isPlayer ? QPen(Qt::white, 2) : QPen(Qt::NoPen));   // as on the map
            p.setBrush(r.isPlayer ? Palette::kYou : r.color);
            p.drawEllipse(QPointF(17, top + line / 2.0), 5.5, 5.5);
            p.setFont(r.isPlayer ? bold : normal);
            p.setPen(QColor(225, 229, 238));
            p.drawText(QRect(32, top, width() - 120, line), Qt::AlignLeft | Qt::AlignVCenter, r.name);
            p.setPen(r.arrived ? QColor(95, 205, 140) : QColor(225, 229, 238));
            p.drawText(QRect(width() - 112, top, 100, line), Qt::AlignRight | Qt::AlignVCenter, r.value);
            p.setFont(small);
            p.setPen(QColor(160, 166, 180));
            const QString text = r.arrived && detailed ? QString() : r.note;
            if (!text.isEmpty())
                p.drawText(QRect(32, top + line, width() - 40, line), Qt::AlignLeft | Qt::AlignVCenter,
                           p.fontMetrics().elidedText(text, Qt::ElideRight, width() - 40));
        }
    }

private:
    struct Row {
        QColor color;
        QString name, note, value;
        bool isPlayer, arrived;
    };
    QVector<Row> rows;
    bool detailed = false;
    int rowHeight() const { return 2 * fontMetrics().height() + 8; }
};

GameView::GameView(QWidget *parent)
    : QWidget(parent)
{
    auto *row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(12);
    map = new MapView(this);
    row->addWidget(map, 1);

    auto *panel = new QWidget(this);
    panel->setFixedWidth(330);
    auto *side = new QVBoxLayout(panel);
    side->setContentsMargins(0, 0, 0, 0);
    side->setSpacing(8);
    headline = new QLabel(panel);
    headline->setWordWrap(true);
    headline->setMinimumHeight(3 * fontMetrics().height() + 4);
    standings = new Standings(panel);
    chart = new HeightChart(panel);
    chart->setToolTip("Height above the deepest point after each step.\nAfter the race, point at a step to see who was where.");
    side->addWidget(headline);
    side->addWidget(standings);
    side->addWidget(chart, 1);
    row->addWidget(panel);

    connect(map, &MapView::jumped, this, &GameView::jump);
    connect(map, &MapView::glided, this, [this] {
        if (isOver() && replayStep < 0)
            showEnd();
    });
    connect(chart, &HeightChart::pointed, this, [this](int step) {
        if (isOver() && !replayTimer->isActive() && !map->isGliding())
            showStep(step);
    });
    replayTimer = new QTimer(this);
    connect(replayTimer, &QTimer::timeout, this, [this] {
        if (++replayStep > longestRoute()) {
            stopReplay();
            return;
        }
        showStep(replayStep);
        map->glide(int(qMin(350.0, 800.0 / stepsPerSecond)));
    });
}

void GameView::startRace(const Terrain &t)
{
    replayTimer->stop();
    replayStep = -1;
    terrain = t;
    current = std::make_unique<Race>(t.land);
    map->setTerrain(t);
    map->setFog(true);
    map->setAiming(true);
    map->setFocus();
    headline->setText("<b>" + Landscape::displayName(t.land->key()) + "</b><br>" + t.land->hint());
    showStep(-1);
    showEveryone();
    emit changed();
}

void GameView::jump(const QPointF &move)
{
    if (!current || isOver()) return;
    current->go(move);
    map->setAiming(!isOver());
    // Everyone moves together, even if the methods have already run on to their end
    map->setShownStep(current->steps());
    map->glide(420);
    showEveryone();
    emit changed();
}

void GameView::giveUp()
{
    if (!current || isOver() || map->isGliding()) return;
    current->giveUp();
    map->setAiming(false);
    showEveryone();
    showEnd();
    emit changed();
}

void GameView::showEveryone()
{
    QVector<MapView::Walker> walkers;
    for (const Race::Runner &r : current->runners())
        walkers.append({r.route, Palette::method(r.key), r.isPlayer(), {}});
    std::rotate(walkers.begin(), walkers.begin() + 1, walkers.end());   // the player on top
    map->setWalkers(walkers);
    if (isOver() && map->isGliding()) return;   // the end is not given away during the last jump
    standings->setRace(*current);
    chart->setRunners(*terrain.land, current->runners());
}

void GameView::showStep(int step)
{
    map->setShownStep(step);
    chart->setMarkedStep(step);
}

void GameView::showEnd()
{
    showStep(-1);
    standings->setRace(*current);
    chart->setRunners(*terrain.land, current->runners());
    map->setFog(false, true);
    emit finished(summary());
}

void GameView::replay()
{
    const bool lastJump = map->isGliding() && !replayTimer->isActive();
    if (!isOver() || lastJump) return;
    map->setFog(false);
    replayStep = 0;
    showStep(0);
    replayTimer->start(int(1000 / stepsPerSecond));
}

void GameView::stopReplay()
{
    if (!replayTimer->isActive()) return;
    replayTimer->stop();
    replayStep = -1;
    showStep(-1);
}

int GameView::longestRoute() const
{
    int longest = 0;
    for (const Race::Runner &r : current->runners()) longest = std::max(longest, int(r.route.size()) - 1);
    return longest;
}

QString GameView::summary() const
{
    const QVector<Race::Runner> list = current->ranking();
    const int you = current->arrived();
    if (you < 0) {
        if (list.first().arrived < 0) return "Nobody found the deepest point";
        return QString("%1 found the deepest point in %2 steps, you were %3 too high")
            .arg(list.first().name).arg(list.first().arrived)
            .arg(metres(terrain.land->height(current->place())));
    }
    QStringList faster, equal;
    for (const Race::Runner &r : list) {
        if (r.isPlayer() || r.arrived < 0) continue;
        if (r.arrived < you) faster << r.name;
        if (r.arrived == you) equal << r.name;
    }
    const QString mine = QString("You found the deepest point in %1 step%2").arg(you).arg(you == 1 ? "" : "s");
    if (!faster.isEmpty()) return QString("%1, but %2 only needed %3").arg(mine, faster.first()).arg(list.first().arrived);
    return mine + (equal.isEmpty() ? " and win!" : " and share first place with " + equal.join(", "));
}
