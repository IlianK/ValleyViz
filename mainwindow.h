#pragma once
#include "mapview.h"

#include <QHash>
#include <QMainWindow>

class CodeDrawer;
class CompareView;
class GameView;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QSlider;
class QStackedWidget;
class RunView;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    enum class Mode { Watch, Compare, Game };   // same order as the pages
    Mode mode = Mode::Watch;
    Terrain terrain;

    QStackedWidget *pages = nullptr;
    RunView *runView = nullptr;
    CompareView *compareView = nullptr;
    GameView *gameView = nullptr;
    CodeDrawer *codeDrawer = nullptr;

    QHash<QPushButton *, QString> methodButtons;   // button -> method key
    QPushButton *compareButton = nullptr;
    QPushButton *gameButton = nullptr;
    QCheckBox *fogCheck = nullptr;
    QComboBox *stepSizeCombo = nullptr;

    QComboBox *landscapeCombo = nullptr;
    QPushButton *playButton = nullptr;
    QPushButton *pauseButton = nullptr;
    QPushButton *stepButton = nullptr;
    QPushButton *giveUpButton = nullptr;
    QPushButton *replayButton = nullptr;
    QSlider *speedSlider = nullptr;
    QLabel *stepLabel = nullptr;
    QLabel *heightLabel = nullptr;
    QLabel *slopeLabel = nullptr;
    QLabel *bestLabel = nullptr;

    QWidget *createSidebar();
    QWidget *createToolbar();
    QWidget *createStatsRow();
    QWidget *createLegend();

    void setMode(Mode m);
    void selectMethod(const QString &key);
    void newLandscape();
    void updateButtons(bool running);
    void updateStats();
    void saveBest();
    void onSpeedChanged(int value);
};
