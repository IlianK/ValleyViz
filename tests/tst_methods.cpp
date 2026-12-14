#include "landscape.h"
#include "race.h"
#include "algorithms/algorithmregistry.h"

#include <QtTest>
#include <cmath>

namespace {
constexpr int kSeeds = 20;

// Runs a method for at most 40 steps and returns the steps it needed, or -1
int stepsNeeded(const QString &method, const QString &landscape, quint32 seed, QString *why = nullptr)
{
    const Landscape land(landscape, seed);
    const auto optimizer = AlgorithmRegistry::create(method);
    optimizer->attach(&land, land.start());
    while (optimizer->steps() < Race::kMaxSteps && optimizer->arrived() < 0)
        optimizer->step();
    if (why) *why = Optimizer::outcome(land, optimizer->route());
    return optimizer->arrived();
}
}

class TestMethods : public QObject
{
    Q_OBJECT

private slots:
    void goalIsDeepest()
    {
        Random random(1);
        for (const QString &key : Landscape::keys()) {
            for (quint32 seed = 0; seed < kSeeds; ++seed) {
                const Landscape land(key, seed);
                QCOMPARE(Landscape::inside(land.start()), land.start());
                QVERIFY(!land.isGoal(land.start()));
                QVERIFY(std::abs(land.height(land.goal())) < 1e-9);
                for (int i = 0; i < 2000; ++i)
                    QVERIFY2(land.height({10 * random.next(), 10 * random.next()}) > -1e-6, qPrintable(key));
            }
        }
    }

    void sameSeedSameLandscape()
    {
        for (const QString &key : Landscape::keys()) {
            QCOMPARE(Landscape(key, 5).height({3, 4}), Landscape(key, 5).height({3, 4}));
            QCOMPARE(Landscape(key, 5).goal(), Landscape(key, 5).goal());
            QVERIFY(Landscape(key, 5).goal() != Landscape(key, 6).goal());
        }
    }

    // On a bowl the curvature is exact, so Newton needs one step once nothing limits it
    void newtonIsExactOnBowl()
    {
        const Landscape land("Bowl", 3);
        const auto newton = AlgorithmRegistry::create("Newton");
        newton->attach(&land, land.goal() + QPointF(1, 1));
        newton->step();
        QVERIFY(distance(newton->place(), land.goal()) < 0.01);
    }

    void slopePointsUphill()
    {
        const Landscape land("Wild", 2);
        for (double x = 1; x < 9; x += 0.5) {
            const QPointF at(x, 10 - x), slope = land.slope(at);
            const double length = std::hypot(slope.x(), slope.y());
            if (length > 0.01) QVERIFY(land.height(at + slope / length * 0.001) > land.height(at));
        }
    }

    void nobodyJumpsTooFar()
    {
        for (const QString &method : AlgorithmRegistry::keys()) {
            for (const QString &key : Landscape::keys()) {
                const Landscape land(key, 1);
                const auto optimizer = AlgorithmRegistry::create(method);
                optimizer->attach(&land, land.start());
                while (!optimizer->isFinished()) {
                    const QPointF before = optimizer->place();
                    optimizer->step();
                    const QPointF now = optimizer->place();
                    QCOMPARE(Landscape::inside(now), now);
                    // Nelder–Mead moves between its scouts, which can be further apart
                    if (method != "NelderMead") QVERIFY(distance(before, now) <= Optimizer::kReach + 1e-9);
                    QVERIFY(optimizer->currentLine() >= 0 && optimizer->currentLine() < optimizer->pseudocode().size());
                }
            }
        }
    }

    void sameStartSameRoute()
    {
        const Landscape land("EggBox", 4);
        for (const QString &method : AlgorithmRegistry::keys()) {
            const auto a = AlgorithmRegistry::create(method), b = AlgorithmRegistry::create(method);
            for (const auto &o : {a.get(), b.get()}) {
                o->attach(&land, land.start());
                for (int i = 0; i < 30; ++i) o->step();
            }
            QCOMPARE(a->route(), b->route());
        }
    }

    void carefulNeverGoesUp()
    {
        const Landscape land("Wild", 7);
        const auto damped = AlgorithmRegistry::create("DampedNewton");
        damped->attach(&land, land.start());
        for (int i = 0; i < 40; ++i) {
            const double before = land.height(damped->place());
            damped->step();
            QVERIFY(land.height(damped->place()) <= before);
        }
    }

    // Every landscape is there to show what some methods can't do
    void landscapesCatchTheRightMethods()
    {
        QString why;
        for (quint32 seed = 0; seed < kSeeds; ++seed) {
            for (const char *method : {"GradientDescent", "Momentum", "Newton", "DampedNewton", "NelderMead"}) {
                QVERIFY(stepsNeeded(method, "Bowl", seed) > 0);
                QCOMPARE(stepsNeeded(method, "Pass", seed), -1);
                QCOMPARE(stepsNeeded(method, "FourValleys", seed), -1);
            }
            QCOMPARE(stepsNeeded("GradientDescent", "Gorge", seed, &why), -1);
            QCOMPARE(why, QString("jumping back and forth"));
            QVERIFY(stepsNeeded("Momentum", "Gorge", seed) > 0);
            QVERIFY(stepsNeeded("DampedNewton", "Bend", seed) > 0);
            QCOMPARE(stepsNeeded("Newton", "Pass", seed, &why), -1);
            QCOMPARE(why, QString("at a saddle point"));
        }
    }

    // Chance gets past the saddle point every now and then, the others never
    void chanceSometimesCrossesThePass()
    {
        int arrived = 0;
        for (quint32 seed = 0; seed < 100; ++seed)
            arrived += stepsNeeded("SimulatedAnnealing", "Pass", seed) > 0;
        QVERIFY(arrived > 3);
        QVERIFY(arrived < 60);
    }

    void raceCountsAndRanks()
    {
        const auto land = std::make_shared<const Landscape>("Bowl", 1);
        Race race(land);
        while (!race.isOver()) race.go(land->goal() - race.place());
        const int needed = int(std::ceil((distance(land->start(), land->goal()) - Landscape::kGoalRadius) / Optimizer::kReach));
        QVERIFY(race.arrived() == needed || race.arrived() == needed + 1);
        const auto ranking = race.ranking();
        QCOMPARE(ranking.size(), AlgorithmRegistry::keys().size() + 1);
        for (int i = 1; i < ranking.size(); ++i)
            QVERIFY(ranking[i].arrived < 0 || (ranking[i - 1].arrived >= 0 && ranking[i - 1].arrived <= ranking[i].arrived));
        for (const auto &runner : race.runners())
            QVERIFY(runner.arrived >= 0 || runner.isPlayer() || runner.route.size() == Race::kMaxSteps + 1);
    }

    void raceEndsAfterFortySteps()
    {
        Race race(std::make_shared<const Landscape>("Wild", 3));
        for (int i = 0; i < 100; ++i) race.go({0, 0});
        QVERIFY(race.isOver());
        QCOMPARE(race.steps(), Race::kMaxSteps);
        QCOMPARE(race.arrived(), -1);
    }
};

QTEST_GUILESS_MAIN(TestMethods)
#include "tst_methods.moc"
