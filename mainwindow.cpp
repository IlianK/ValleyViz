#include "mainwindow.h"
#include "codedrawer.h"
#include "compareview.h"
#include "gameview.h"
#include "runview.h"
#include "algorithms/algorithmregistry.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QSettings>
#include <QSlider>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QtMath>
#include <cmath>

namespace {
const char *kSelectedStyle = "background-color: #4e6ef2; color: white; font-weight: bold;";

struct Group {
    const char *label;
    const char *tip;
    QStringList keys;
};
// What the methods need to know about the ground
const QVector<Group> kGroups = {
    {"Slope", "These methods feel the slope where they stand", {"GradientDescent", "Momentum"}},
    {"Slope and curvature", "These also feel how the slope changes", {"Newton", "DampedNewton"}},
    {"Height only", "These only compare heights", {"NelderMead", "SimulatedAnnealing"}},
};

// The icon in the colour of the button's text, so it's visible on light and dark desktops
QIcon tinted(const QString &file, const QColor &color)
{
    QPixmap pixmap = QIcon(file).pixmap(QSize(50, 50));
    QPainter p(&pixmap);
    p.setCompositionMode(QPainter::CompositionMode_SourceIn);
    p.fillRect(pixmap.rect(), color);
    p.end();
    return QIcon(pixmap);
}

QPushButton *toolButton(const QString &text, const QString &icon, QWidget *parent)
{
    auto *b = new QPushButton(tinted(":/icons/icons/" + icon, parent->palette().color(QPalette::ButtonText)), text, parent);
    b->setIconSize(QSize(25, 25));
    b->setMinimumSize(90, 36);
    b->setMaximumHeight(36);
    return b;
}

QLabel *groupLabel(const QString &text, QWidget *parent)
{
    auto *l = new QLabel(text, parent);
    QFont f = l->font();
    f.setBold(true);
    l->setFont(f);
    l->setAlignment(Qt::AlignCenter);
    return l;
}

QPixmap swatch(const QColor &c)
{
    QPixmap pm(12, 12);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(c);
    p.drawRoundedRect(QRectF(0.5, 0.5, 11, 11), 3, 3);
    return pm;
}

QString bestKey(const QString &landscape) { return "best/" + landscape; }
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("ValleyViz");

    auto *central = new QWidget(this);
    auto *columns = new QHBoxLayout(central);
    columns->setContentsMargins(9, 9, 9, 0);
    columns->setSpacing(12);

    // The map sits in a host that the pseudocode drawer slides over
    pages = new QStackedWidget(central);
    auto *host = new QWidget(pages);
    auto *hostLayout = new QVBoxLayout(host);
    hostLayout->setContentsMargins(0, 0, 0, 0);
    runView = new RunView(host);
    hostLayout->addWidget(runView);
    codeDrawer = new CodeDrawer(host);
    runView->setRightInset(codeDrawer->coveredWidth());
    compareView = new CompareView(pages);
    gameView = new GameView(pages);
    pages->addWidget(host);
    pages->addWidget(compareView);
    pages->addWidget(gameView);

    auto *right = new QVBoxLayout;
    right->setSpacing(6);
    right->addWidget(createToolbar());
    right->addWidget(createStatsRow());
    right->addWidget(pages, 1);
    right->addWidget(createLegend());
    columns->addWidget(createSidebar());
    columns->addLayout(right, 1);
    setCentralWidget(central);

    connect(codeDrawer, &CodeDrawer::coveredWidthChanged, runView, &MapView::setRightInset);
    connect(runView, &RunView::methodChanged, this, [this] {
        codeDrawer->setCode(AlgorithmRegistry::displayName(runView->methodKey()), runView->method().pseudocode());
    });
    connect(runView, &RunView::stepped, this, [this] {
        codeDrawer->setCurrentLine(runView->method().currentLine());
        updateStats();
    });
    connect(runView, &RunView::runningChanged, this, [this](bool on) { if (mode == Mode::Watch) updateButtons(on); });
    connect(compareView, &CompareView::runningChanged, this, [this](bool on) { if (mode == Mode::Compare) updateButtons(on); });
    connect(gameView, &GameView::changed, this, [this] {
        updateButtons(false);
        updateStats();
    });
    connect(gameView, &GameView::finished, this, &MainWindow::saveBest);
    auto show = [this](const QString &text) { statusBar()->showMessage(text); };
    connect(runView, &RunView::finished, this, show);
    connect(compareView, &CompareView::finished, this, show);
    connect(gameView, &GameView::finished, this, show);

    terrain = Terrain::create(landscapeCombo->currentData().toString(), QRandomGenerator::global()->bounded(1000000));
    runView->setTerrain(terrain);
    compareView->setTerrain(terrain, terrain.land->start());
    selectMethod("GradientDescent");
    onSpeedChanged(speedSlider->value());
    statusBar()->showMessage("Pick a method and press Play. Click on the map to start from somewhere else");
    resize(1280, 800);
}

// --- Sidebar ---------------------------------------------------------------

QWidget *MainWindow::createSidebar()
{
    auto *content = new QWidget;
    auto *v = new QVBoxLayout(content);
    v->setContentsMargins(0, 0, 4, 0);
    v->setSpacing(5);

    auto *title = new QLabel("ValleyViz", content);
    QFont f = title->font();
    f.setPointSize(15);
    f.setBold(true);
    title->setFont(f);
    title->setAlignment(Qt::AlignCenter);
    v->addWidget(title);

    for (const Group &group : kGroups) {
        QLabel *label = groupLabel(group.label, content);
        label->setToolTip(group.tip);
        v->addWidget(label);
        for (const QString &key : group.keys) {
            auto *b = new QPushButton(AlgorithmRegistry::displayName(key), content);
            b->setToolTip(AlgorithmRegistry::create(key)->about());
            methodButtons.insert(b, key);
            connect(b, &QPushButton::clicked, this, [this, key] { selectMethod(key); });
            v->addWidget(b);
        }
    }

    v->addWidget(groupLabel("Compare", content));
    compareButton = new QPushButton("Compare all", content);
    compareButton->setToolTip("Every method at once on the same landscape, ranked at the end");
    v->addWidget(compareButton);
    v->addWidget(groupLabel("Game", content));
    gameButton = new QPushButton("Race them", content);
    gameButton->setToolTip("Look for the deepest point yourself, in the fog, against all methods");
    v->addWidget(gameButton);
    for (QPushButton *b : {compareButton, gameButton}) {
        b->setCheckable(true);
        b->setStyleSheet(QString("QPushButton:checked { %1 }").arg(kSelectedStyle));
    }
    connect(compareButton, &QPushButton::clicked, this, [this](bool on) { setMode(on ? Mode::Compare : Mode::Watch); });
    connect(gameButton, &QPushButton::clicked, this, [this](bool on) { setMode(on ? Mode::Game : Mode::Watch); });

    v->addSpacing(6);
    auto *options = new QWidget(content);
    auto *grid = new QGridLayout(options);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setVerticalSpacing(5);
    grid->addWidget(groupLabel("Options", options), 0, 0, 1, 2);
    stepSizeCombo = new QComboBox(options);
    stepSizeCombo->addItem("Tiny", 0.2);
    stepSizeCombo->addItem("Small", 0.5);
    stepSizeCombo->addItem("Normal", 1.0);
    stepSizeCombo->addItem("Large", 2.0);
    stepSizeCombo->setCurrentIndex(2);
    stepSizeCombo->setToolTip("The rate of Gradient Descent and Momentum: how far they go for the same slope.\n"
                              "Too small takes forever, too large jumps over the valley.");
    connect(stepSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] {
        const double factor = stepSizeCombo->currentData().toDouble();
        runView->setStepSize(factor);
        compareView->setStepSize(factor);
        statusBar()->clearMessage();
    });
    grid->addWidget(new QLabel("Step size", options), 1, 0);
    grid->addWidget(stepSizeCombo, 1, 1);
    fogCheck = new QCheckBox("Fog", options);
    fogCheck->setToolTip("Only show the ground that the method has been close to");
    connect(fogCheck, &QCheckBox::toggled, this, [this](bool on) {
        runView->setFog(on);
        compareView->setFog(on);
    });
    grid->addWidget(fogCheck, 2, 0, 1, 2);
    grid->setColumnStretch(1, 1);
    v->addWidget(options);
    v->addStretch();

    auto *scroll = new QScrollArea(this);
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedWidth(196);
    return scroll;
}

// --- Toolbar, numbers and legend -------------------------------------------

QWidget *MainWindow::createToolbar()
{
    auto *row = new QWidget(this);
    auto *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);

    landscapeCombo = new QComboBox(row);
    for (const QString &key : Landscape::keys())
        landscapeCombo->addItem(Landscape::displayName(key), key);
    landscapeCombo->setCurrentIndex(landscapeCombo->findData("Gorge"));
    landscapeCombo->setMinimumHeight(36);
    landscapeCombo->setToolTip("The landscape. Each one is hard for other methods.");
    connect(landscapeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this] { newLandscape(); });

    auto *generate = toolButton("Generate", "shuffle-svgrepo-com.svg", row);
    generate->setToolTip("The same kind of landscape, but turned and changed a bit");
    auto *restart = toolButton("Restart", "restart-svgrepo-com.svg", row);
    restart->setToolTip("Start again on the same landscape");
    playButton = toolButton("Play", "play-svgrepo-com.svg", row);
    pauseButton = toolButton("Pause", "pause-svgrepo-com.svg", row);
    stepButton = toolButton("Step", "rewind-forward-svgrepo-com.svg", row);
    stepButton->setToolTip("Perform exactly one step");
    replayButton = toolButton("Watch again", "play-svgrepo-com.svg", row);
    replayButton->setToolTip("Watch the whole race again, without fog");
    giveUpButton = new QPushButton("Give up", row);
    giveUpButton->setMinimumSize(90, 36);
    giveUpButton->setToolTip("Lift the fog and see how the others did");

    connect(generate, &QPushButton::clicked, this, [this] { newLandscape(); });
    connect(restart, &QPushButton::clicked, this, [this] {
        if (mode == Mode::Watch) runView->restart();
        if (mode == Mode::Compare) compareView->restart();
        if (mode == Mode::Game) gameView->restart();
        statusBar()->clearMessage();
    });
    connect(playButton, &QPushButton::clicked, this, [this] {
        statusBar()->clearMessage();
        if (mode == Mode::Watch)
            runView->play();
        else
            compareView->play();
    });
    connect(pauseButton, &QPushButton::clicked, this, [this] {
        runView->pause();
        compareView->pause();
        statusBar()->showMessage("Paused");
    });
    connect(stepButton, &QPushButton::clicked, this, [this] {
        statusBar()->clearMessage();
        if (mode == Mode::Watch)
            runView->stepOnce();
        else
            compareView->stepOnce();
    });
    connect(replayButton, &QPushButton::clicked, this, [this] { gameView->replay(); });
    connect(giveUpButton, &QPushButton::clicked, this, [this] { gameView->giveUp(); });

    h->addWidget(landscapeCombo);
    for (QPushButton *b : {generate, restart, playButton, pauseButton, stepButton, giveUpButton, replayButton})
        h->addWidget(b);
    h->addStretch();
    return row;
}

QWidget *MainWindow::createStatsRow()
{
    auto *row = new QWidget(this);
    auto *h = new QHBoxLayout(row);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(10);

    h->addWidget(new QLabel("Speed", row));
    speedSlider = new QSlider(Qt::Horizontal, row);
    speedSlider->setRange(0, 100);
    speedSlider->setValue(35);
    speedSlider->setFixedWidth(180);
    connect(speedSlider, &QSlider::valueChanged, this, &MainWindow::onSpeedChanged);
    h->addWidget(speedSlider);
    h->addSpacing(24);

    stepLabel = new QLabel(row);
    heightLabel = new QLabel(row);
    heightLabel->setToolTip("Height above the deepest point of the map");
    slopeLabel = new QLabel(row);
    slopeLabel->setToolTip("How much the ground falls here; 10% is 10 m every 100 m.\n"
                           "0% is flat: a minimum, but maybe also a saddle point or a maximum.");
    bestLabel = new QLabel(row);
    bestLabel->setToolTip("Your fewest steps on this kind of landscape");
    for (QLabel *l : {stepLabel, heightLabel, slopeLabel, bestLabel}) {
        h->addWidget(l);
        h->addSpacing(14);
    }
    h->addStretch();
    return row;
}

// One row under the map: what the drawing means
QWidget *MainWindow::createLegend()
{
    auto *box = new QWidget(this);
    auto *row = new QHBoxLayout(box);
    row->setContentsMargins(0, 2, 0, 4);
    row->setSpacing(6);
    auto addIcon = [&](const QPixmap &pixmap) {
        auto *icon = new QLabel(box);
        icon->setPixmap(pixmap);
        row->addWidget(icon);
    };
    row->addWidget(new QLabel("Deep", box));
    addIcon(Palette::groundScale(120, 12));
    row->addWidget(new QLabel("High", box));
    row->addSpacing(18);
    addIcon(swatch(Palette::kGoal));
    row->addWidget(new QLabel("Deepest point", box));
    row->addSpacing(18);
    addIcon(swatch(Palette::kDownhill));
    row->addWidget(new QLabel("Arrow: straight downhill", box));
    row->addSpacing(18);
    row->addWidget(new QLabel("Thin lines: every 50 m of height", box));
    row->addStretch();
    return box;
}

// --- What is on screen -----------------------------------------------------

void MainWindow::setMode(Mode m)
{
    runView->pause();
    compareView->pause();
    gameView->stopReplay();
    const Mode before = mode;
    mode = m;
    compareButton->setChecked(m == Mode::Compare);
    gameButton->setChecked(m == Mode::Game);
    for (auto it = methodButtons.cbegin(); it != methodButtons.cend(); ++it)
        it.key()->setStyleSheet(m == Mode::Watch && it.value() == runView->methodKey() ? kSelectedStyle : "");
    pages->setCurrentIndex(int(m));
    stepSizeCombo->setEnabled(m == Mode::Compare || (m == Mode::Watch && runView->method().usesStepSize()));
    fogCheck->setEnabled(m != Mode::Game);
    for (QPushButton *b : {playButton, pauseButton, stepButton})
        b->setVisible(m != Mode::Game);
    for (QPushButton *b : {replayButton, giveUpButton})
        b->setVisible(m == Mode::Game);
    bestLabel->setVisible(m == Mode::Game);
    for (QLabel *l : {stepLabel, heightLabel, slopeLabel})
        l->setVisible(m != Mode::Compare);

    if (m == Mode::Game) {
        newLandscape();   // one that the player hasn't seen yet
        return;
    }
    if (m == Mode::Compare) {
        compareView->setTerrain(terrain, runView->startPlace());
        statusBar()->showMessage("Press Play to start every method on the same landscape");
    } else if (before != Mode::Watch) {
        runView->restart();
        statusBar()->clearMessage();
    }
    updateButtons(false);
    updateStats();
}

void MainWindow::selectMethod(const QString &key)
{
    runView->chooseMethod(key);
    setMode(Mode::Watch);
    const QString about = runView->method().about();
    statusBar()->showMessage(AlgorithmRegistry::displayName(key) + ": " + about);
}

void MainWindow::newLandscape()
{
    terrain = Terrain::create(landscapeCombo->currentData().toString(), QRandomGenerator::global()->bounded(1000000));
    runView->setTerrain(terrain);
    compareView->setTerrain(terrain, terrain.land->start());
    if (mode == Mode::Game) {
        gameView->startRace(terrain);
        statusBar()->showMessage("Click where you want to jump. The blue arrow points downhill, and the flag appears once you are close");
        return;
    }
    statusBar()->showMessage(terrain.land->hint());
    updateStats();
}

void MainWindow::updateButtons(bool running)
{
    playButton->setEnabled(!running);
    pauseButton->setEnabled(running);
    giveUpButton->setEnabled(!gameView->isOver());
    replayButton->setEnabled(gameView->isOver());
}

void MainWindow::updateStats()
{
    if (!terrain.land || mode == Mode::Compare) return;
    const Race *race = gameView->race();
    const bool game = mode == Mode::Game && race;
    const QPointF place = game ? race->place() : runView->method().place();
    const QPointF slope = terrain.land->slope(place);
    stepLabel->setText(QString("Step: %1 of %2").arg(game ? race->steps() : runView->method().steps())
                           .arg(game ? Race::kMaxSteps : Optimizer::kMaxSteps));
    heightLabel->setText(QString("Height: %1 above the deepest point").arg(metres(terrain.land->height(place))));
    slopeLabel->setText(QString("Slope: %1%").arg(std::hypot(slope.x(), slope.y()) * 100, 0, 'f', 1));
    const int best = QSettings("ValleyViz", "ValleyViz").value(bestKey(terrain.land->key()), 0).toInt();
    bestLabel->setText(best > 0 ? QString("Your best: %1 steps").arg(best) : QString());
}

void MainWindow::saveBest()
{
    const int steps = gameView->race()->arrived();
    QSettings settings("ValleyViz", "ValleyViz");
    const QString key = bestKey(terrain.land->key());
    const int best = settings.value(key, 0).toInt();
    if (steps > 0 && (best == 0 || steps < best)) settings.setValue(key, steps);
    updateStats();
}

// 1 to 30 steps per second, exponential so both ends are usable
void MainWindow::onSpeedChanged(int value)
{
    const double sps = qPow(30.0, value / 100.0);
    runView->setStepsPerSecond(sps);
    compareView->setStepsPerSecond(sps);
    gameView->setStepsPerSecond(sps);
    speedSlider->setToolTip(QString("%1 steps per second").arg(sps, 0, 'f', 1));
}
