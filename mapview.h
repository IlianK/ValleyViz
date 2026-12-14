#pragma once
#include "landscape.h"

#include <QColor>
#include <QImage>
#include <QPixmap>
#include <QVector>
#include <QWidget>
#include <memory>

class QVariantAnimation;

// Colours of the map, shared with the legend and the lists
namespace Palette {
const QColor kBackground(30, 32, 40);
const QColor kYou(25, 26, 32);
const QColor kGoal(225, 60, 50);
const QColor kDownhill(31, 111, 208);
QColor method(const QString &key);           // every method keeps its colour; empty = the player
QPixmap groundScale(int width, int height);  // from the deepest point to the top, for the legend
QColor methodOnDark(const QString &key);     // the same colours, lighter for dark panels
}

// A landscape with its painted ground. Painting takes a moment, so views share it.
struct Terrain {
    std::shared_ptr<const Landscape> land;
    QImage ground;
    static Terrain create(const QString &key, quint32 seed);
};

// "32 m", "4.1 m": a height given in kilometres
QString metres(double kilometres);

// Draws the mountains from above: ground, fog, routes and the deepest point.
// For the player it also shows where the next jump would go.
class MapView : public QWidget
{
    Q_OBJECT
public:
    static constexpr double kSight = 0.75;   // how far someone can see in the fog, in kilometres

    struct Walker {
        QVector<QPointF> route;
        QColor color;
        bool isMain = false;         // the fog opens around this one
        QVector<QPointF> shape;      // drawn as an outline, e.g. the three scouts
    };

    explicit MapView(QWidget *parent = nullptr);

    void setTerrain(const Terrain &t);
    void setWalkers(const QVector<Walker> &list);
    void setShownStep(int step);                 // -1 = the whole routes
    void glide(int ms);                          // moves everyone from the step before to this one
    void setFog(bool on, bool animate = false);
    void setAiming(bool on);                     // the player's turn
    void setRightInset(int px);                  // space covered by an overlay
    bool isGliding() const;

signals:
    void clicked(const QPointF &place);          // while not aiming
    void jumped(const QPointF &move);
    void glided();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void leaveEvent(QEvent *) override;
    void keyPressEvent(QKeyEvent *) override;

private:
    Terrain terrain;
    QVector<Walker> walkers;
    int shownStep = -1;
    int rightInset = 0;
    QVariantAnimation *gliding = nullptr;
    QVariantAnimation *lifting = nullptr;

    bool aiming = false;
    bool hasAim = false;
    QPointF aim;                // from the player to where they point

    double fogStrength = 0.0;   // 1 = fog, 0 = clear
    QPixmap groundCache;        // the ground at the size on screen
    QImage fogCache;            // rebuilt when the size or the known places change
    QVector<QPointF> fogPlaces;

    QRectF mapRect() const;
    double pixels() const { return mapRect().width() / Landscape::kSize; }   // per kilometre
    QPointF toScreen(const QPointF &place) const;
    QPointF toPlace(const QPointF &screen) const;
    const Walker *mainWalker() const;
    int lastStep(const Walker &w) const;
    QPointF placeOf(const Walker &w) const;
    bool isInSight(const QPointF &place) const;
    void updateFog();
    void updateGround();

    void drawGoal(QPainter &p) const;
    void drawRoute(QPainter &p, const Walker &w) const;
    void drawWalker(QPainter &p, const Walker &w) const;
    void drawDownhill(QPainter &p) const;
    void drawAim(QPainter &p) const;
    void drawLine(QPainter &p, const QPolygonF &points, const QColor &color, double width) const;
};
