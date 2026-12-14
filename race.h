#pragma once
#include "algorithms/optimizer.h"

#include <QString>
#include <QVector>
#include <memory>
#include <vector>

// The game: the player moves, and every method makes one step at the same time
class Race
{
public:
    static constexpr int kMaxSteps = 40;

    struct Runner {
        QString key;     // empty for the player
        QString name;
        QString about;
        QVector<QPointF> route;
        int arrived = -1;
        bool isPlayer() const { return key.isEmpty(); }
    };

    explicit Race(std::shared_ptr<const Landscape> landscape);

    const Landscape &landscape() const { return *land; }
    QPointF place() const { return route.last(); }
    int steps() const { return route.size() - 1; }
    int arrived() const { return arrivedAfter; }
    bool isOver() const { return over; }

    void go(const QPointF &move);   // moves that are too long get shortened
    void giveUp();

    QVector<Runner> runners() const;   // the player first, then the methods in their usual order
    QVector<Runner> ranking() const;   // who arrived first; the others by height

private:
    std::shared_ptr<const Landscape> land;
    QVector<QPointF> route;
    int arrivedAfter = -1;
    bool over = false;
    std::vector<std::pair<QString, std::unique_ptr<Optimizer>>> rivals;

    bool stepRivals();   // false once all of them are done
};
