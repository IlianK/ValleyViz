#include "mapview.h"
#include "algorithms/optimizer.h"

#include <QHash>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QVariantAnimation>
#include <algorithm>
#include <cmath>

namespace {
constexpr int kMargin = 8;
constexpr int kGroundSize = 800;             // the ground is calculated in this many points each way
constexpr double kContour = 0.05;            // a line every 50 m of height
const QColor kCasing(255, 255, 255, 205);    // keeps routes readable on every ground

// Ground colours from the deepest point to the top
const QVector<QPair<double, QColor>> kGround = {
    {0.0, {88, 130, 98}},    {0.16, {131, 163, 116}}, {0.4, {190, 189, 141}},
    {0.65, {182, 154, 117}}, {0.85, {166, 151, 141}}, {1.0, {228, 228, 228}},
};

QColor mix(const QColor &a, const QColor &b, double t)
{
    return QColor::fromRgbF(a.redF() * (1 - t) + b.redF() * t, a.greenF() * (1 - t) + b.greenF() * t,
                            a.blueF() * (1 - t) + b.blueF() * t);
}

QColor groundColor(double level)
{
    for (int i = 1; i < kGround.size(); ++i)
        if (level <= kGround[i].first)
            return mix(kGround[i - 1].second, kGround[i].second,
                       (level - kGround[i - 1].first) / (kGround[i].first - kGround[i - 1].first));
    return kGround.last().second;
}

// Colours, shadows with light from the north west, and the contour lines
QImage paintGround(const Landscape &land)
{
    const int n = kGroundSize;
    QVector<double> heights((n + 1) * (n + 1));
    double top = 0.0;
    for (int j = 0; j <= n; ++j)
        for (int i = 0; i <= n; ++i)
            top = std::max(top, heights[j * (n + 1) + i] = land.height({Landscape::kSize * i / n, Landscape::kSize * j / n}));

    QImage image(n, n, QImage::Format_RGB32);
    const double cell = Landscape::kSize / n;
    for (int j = 0; j < n; ++j) {
        auto *row = reinterpret_cast<QRgb *>(image.scanLine(j));
        for (int i = 0; i < n; ++i) {
            const double here = heights[j * (n + 1) + i];
            const double east = heights[j * (n + 1) + i + 1];
            const double south = heights[(j + 1) * (n + 1) + i];
            double light = 1 + qBound(-0.4, (east + south - 2 * here) / cell * 0.55, 0.28);
            const double band = std::floor(here / kContour);
            if (band != std::floor(east / kContour) || band != std::floor(south / kContour)) light *= 0.78;
            const QColor c = groundColor(here / top);
            row[i] = qRgb(qBound(0, int(c.red() * light), 255), qBound(0, int(c.green() * light), 255),
                          qBound(0, int(c.blue() * light), 255));
        }
    }
    return image;
}

double length(const QPointF &p) { return std::hypot(p.x(), p.y()); }
}

QColor Palette::method(const QString &key)
{
    // Easy to tell apart, also for colour-blind people
    static const QHash<QString, QColor> colors = {
        {"GradientDescent", {31, 111, 208}}, {"Momentum", {224, 154, 16}},  {"Newton", {90, 42, 154}},
        {"DampedNewton", {63, 181, 159}},    {"NelderMead", {184, 36, 95}}, {"SimulatedAnnealing", {91, 58, 26}},
    };
    return colors.value(key, kYou);
}

QColor Palette::methodOnDark(const QString &key)
{
    static const QHash<QString, QColor> colors = {
        {"GradientDescent", {106, 170, 245}}, {"Momentum", {240, 176, 60}},  {"Newton", {143, 95, 224}},
        {"DampedNewton", {122, 220, 198}},    {"NelderMead", {224, 64, 127}}, {"SimulatedAnnealing", {168, 106, 58}},
    };
    return colors.value(key, Qt::white);
}

QPixmap Palette::groundScale(int width, int height)
{
    QPixmap pixmap(width, height);
    QPainter p(&pixmap);
    for (int x = 0; x < width; ++x)
        p.fillRect(x, 0, 1, height, groundColor(x / double(width - 1)));
    return pixmap;
}

Terrain Terrain::create(const QString &key, quint32 seed)
{
    auto land = std::make_shared<const Landscape>(key, seed);
    return {land, paintGround(*land)};
}

QString metres(double kilometres)
{
    const double m = kilometres * 1000;
    return QString("%1 m").arg(m, 0, 'f', m < 9.95 ? 1 : 0);
}

MapView::MapView(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(200, 150);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);

    gliding = new QVariantAnimation(this);
    gliding->setStartValue(0.0);
    gliding->setEndValue(1.0);
    gliding->setEasingCurve(QEasingCurve::InOutSine);
    connect(gliding, &QVariantAnimation::valueChanged, this, [this] { update(); });
    connect(gliding, &QVariantAnimation::finished, this, [this] {
        updateFog();
        update();
        emit glided();
    });

    lifting = new QVariantAnimation(this);
    lifting->setDuration(1200);
    connect(lifting, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
        fogStrength = v.toDouble();
        update();
    });
}

void MapView::setTerrain(const Terrain &t)
{
    gliding->stop();
    terrain = t;
    walkers.clear();
    shownStep = -1;
    hasAim = false;
    fogPlaces.clear();
    fogCache = QImage();
    groundCache = QPixmap();
    update();
}

void MapView::setWalkers(const QVector<Walker> &list)
{
    walkers = list;
    if (!isGliding()) updateFog();
    update();
}

void MapView::setShownStep(int step)
{
    shownStep = step;
    if (!isGliding()) updateFog();
    update();
}

void MapView::glide(int ms)
{
    hasAim = false;
    gliding->stop();
    gliding->setDuration(ms);
    gliding->start();
}

bool MapView::isGliding() const { return gliding->state() == QAbstractAnimation::Running; }

void MapView::setFog(bool on, bool animate)
{
    lifting->stop();
    const double target = on ? 1.0 : 0.0;
    if (animate && fogStrength != target) {
        lifting->setStartValue(fogStrength);
        lifting->setEndValue(target);
        lifting->start();
        return;
    }
    fogStrength = target;
    updateFog();
    update();
}

void MapView::setAiming(bool on)
{
    aiming = on;
    hasAim = false;
    setCursor(on ? Qt::CrossCursor : Qt::ArrowCursor);
    update();
}

void MapView::setRightInset(int px)
{
    rightInset = px;
    groundCache = QPixmap();
    fogCache = QImage();
    updateFog();
    update();
}

// --- Places ----------------------------------------------------------------

QRectF MapView::mapRect() const
{
    const double w = width() - rightInset - 2 * kMargin, h = height() - 2 * kMargin;
    const double side = std::max(50.0, std::min(w, h));
    return {kMargin + (w - side) / 2, kMargin + (h - side) / 2, side, side};
}

QPointF MapView::toScreen(const QPointF &place) const { return mapRect().topLeft() + place * pixels(); }
QPointF MapView::toPlace(const QPointF &screen) const { return (screen - mapRect().topLeft()) / pixels(); }

const MapView::Walker *MapView::mainWalker() const
{
    for (const Walker &w : walkers)
        if (w.isMain) return &w;
    return nullptr;
}

int MapView::lastStep(const Walker &w) const
{
    const int last = int(w.route.size()) - 1;
    return shownStep < 0 ? last : std::min(shownStep, last);
}

QPointF MapView::placeOf(const Walker &w) const
{
    const int last = lastStep(w);
    const QPointF to = w.route[last];
    if (!isGliding() || last == 0 || (shownStep >= 0 && shownStep >= w.route.size())) return to;
    const QPointF from = w.route[last - 1];
    return from + (to - from) * gliding->currentValue().toDouble();
}

bool MapView::isInSight(const QPointF &place) const
{
    return std::any_of(fogPlaces.cbegin(), fogPlaces.cend(), [&](const QPointF &seen) { return distance(seen, place) < kSight; });
}

// Scaled once and smoothly; otherwise the thin lines break up in small views
void MapView::updateGround()
{
    const QSize size = (mapRect().size() * devicePixelRatioF()).toSize();
    groundCache = QPixmap::fromImage(terrain.ground.scaled(size, Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
}

// --- Fog -------------------------------------------------------------------

void MapView::updateFog()
{
    const Walker *w = mainWalker();
    const QVector<QPointF> places = w ? w->route.mid(0, lastStep(*w) + 1) : QVector<QPointF>();
    const double ratio = devicePixelRatioF();
    const QSize size = (mapRect().size() * ratio).toSize();
    if (places == fogPlaces && fogCache.size() == size) return;
    fogPlaces = places;
    if (fogStrength == 0.0 && lifting->state() != QAbstractAnimation::Running) {
        fogCache = QImage();
        return;
    }

    fogCache = QImage(size, QImage::Format_ARGB32_Premultiplied);
    fogCache.fill(QColor(70, 75, 88));
    QPainter p(&fogCache);
    p.setPen(Qt::NoPen);
    auto spot = [&p](const QPointF &at, double radius, const QGradientStops &stops) {
        QRadialGradient g(at, radius);
        g.setStops(stops);
        p.setBrush(g);
        p.drawEllipse(at, radius, radius);
    };
    Random random(7);
    for (int i = 0; i < 46; ++i) {
        const double x = random.next(), y = random.next(), radius = 0.08 + 0.17 * random.next();
        const QColor cloud = i % 2 ? QColor(88, 94, 109) : QColor(54, 58, 70);
        QColor clear = cloud;
        clear.setAlpha(0);
        spot({x * size.width(), y * size.height()}, radius * size.width(), {{0, cloud}, {1, clear}});
    }

    // Places from before stay visible, but a bit of fog comes back
    p.setCompositionMode(QPainter::CompositionMode_DestinationOut);
    const double scale = size.width() / Landscape::kSize;
    for (int i = 0; i < fogPlaces.size(); ++i) {
        const QColor hole(0, 0, 0, i == fogPlaces.size() - 1 ? 255 : 175);
        spot(fogPlaces[i] * scale, kSight * 1.15 * scale, {{0, hole}, {0.78, hole}, {1, QColor(0, 0, 0, 0)}});
    }
}

// --- Drawing ---------------------------------------------------------------

void MapView::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.fillRect(rect(), Palette::kBackground);
    if (!terrain.land) return;
    const QRectF area = mapRect();
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    if (groundCache.isNull()) updateGround();
    p.drawPixmap(area, groundCache, QRectF(groundCache.rect()));
    const bool foggy = fogStrength > 0.0;
    if (foggy && !fogCache.isNull()) {
        p.setOpacity(fogStrength);
        p.drawImage(area.adjusted(-1, -1, 1, 1), fogCache);
        p.setOpacity(1.0);
    }

    p.setClipRect(area.adjusted(-kMargin, -kMargin, kMargin, kMargin));
    const bool hidden = foggy && lifting->state() != QAbstractAnimation::Running;
    for (const Walker &w : walkers)
        if (!hidden || w.isMain) drawRoute(p, w);
    if (!hidden || isInSight(terrain.land->goal())) drawGoal(p);
    for (const Walker &w : walkers)
        if (!hidden || w.isMain || isInSight(placeOf(w))) drawWalker(p, w);
    if (isGliding()) return;
    if (aiming || hidden) drawDownhill(p);
    if (aiming && hasAim) drawAim(p);
}

void MapView::drawLine(QPainter &p, const QPolygonF &points, const QColor &color, double width) const
{
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(kCasing, width + 2.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(points);
    p.setPen(QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.drawPolyline(points);
}

void MapView::drawRoute(QPainter &p, const Walker &w) const
{
    const double size = pixels() < 35 ? 0.75 : 1.0;   // thinner in small views
    if (w.shape.size() > 2) {
        QPolygonF outline;
        for (const QPointF &place : w.shape) outline << toScreen(place);
        QColor fill = w.color;
        fill.setAlpha(70);
        p.setPen(QPen(w.color, 1.2, Qt::DashLine));
        p.setBrush(fill);
        p.drawPolygon(outline);
    }
    QPolygonF points;
    for (int i = 0; i < lastStep(w); ++i) points << toScreen(w.route[i]);
    points << toScreen(placeOf(w));
    const double width = (w.isMain ? 2.8 : 2.0) * size;
    if (points.size() > 1) drawLine(p, points, w.color, width);
    p.setPen(Qt::NoPen);
    p.setBrush(w.color);
    for (const QPointF &at : points) p.drawEllipse(at, width + 0.4, width + 0.4);
}

void MapView::drawWalker(QPainter &p, const Walker &w) const
{
    const double radius = (w.isMain ? 7.5 : 5.5) * (pixels() < 35 ? 0.7 : 1.0);
    p.setPen(QPen(Qt::white, 2));
    p.setBrush(w.color);
    p.drawEllipse(toScreen(placeOf(w)), radius, radius);
}

void MapView::drawGoal(QPainter &p) const
{
    const QPointF at = toScreen(terrain.land->goal());
    const double size = pixels() < 35 ? 0.7 : 1.0;
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 170));
    const double radius = Landscape::kGoalRadius * pixels();
    p.drawEllipse(at, radius, radius);

    // A flag, on the side where there is room
    const QRectF area = mapRect();
    const double side = at.x() > area.right() - 30 ? -size : size, up = at.y() < area.top() + 40 ? -size : size;
    p.setPen(QPen(Palette::kYou, 2.4 * size, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(at, at - QPointF(0, 33 * up));
    p.setPen(Qt::NoPen);
    p.setBrush(Palette::kGoal);
    p.drawPolygon(QPolygonF{at - QPointF(0, 33 * up), at + QPointF(20 * side, -26 * up), at - QPointF(0, 19 * up)});
}

// The way straight down; longer where it is steeper
void MapView::drawDownhill(QPainter &p) const
{
    const Walker *w = mainWalker();
    if (!w) return;
    const QPointF slope = terrain.land->slope(placeOf(*w));
    const double steepness = length(slope);
    if (steepness < 1e-4) return;
    const QPointF down = -slope / steepness, from = toScreen(placeOf(*w)) + down * 12;
    const QPointF to = from + down * qBound(20.0, steepness * 2.2 * pixels(), 60.0);
    const double angle = std::atan2(down.y(), down.x());
    auto wing = [&](double turn) { return to - QPointF(std::cos(angle + turn), std::sin(angle + turn)) * 9; };
    drawLine(p, {from, to}, Palette::kDownhill, 3);
    drawLine(p, {wing(0.5), to, wing(-0.5)}, Palette::kDownhill, 3);
    p.setPen(QPen(Palette::kDownhill, 3, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(from, to);
}

void MapView::drawAim(QPainter &p) const
{
    const Walker *w = mainWalker();
    if (!w) return;
    const QPointF from = w->route.last(), target = Optimizer::limited(from, aim);
    const double far = distance(from, target);
    if (far < 0.03) return;
    const QPointF a = toScreen(from), b = toScreen(target);
    p.setPen(QPen(kCasing, 4.5, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(a, b);
    p.setPen(QPen(Palette::kYou, 2, Qt::CustomDashLine, Qt::FlatCap));
    QPen dashed = p.pen();
    dashed.setDashPattern({3, 2.5});
    p.setPen(dashed);
    p.drawLine(a, b);
    p.setPen(QPen(Palette::kYou, 2));
    p.setBrush(Qt::white);
    p.drawEllipse(b, 5, 5);

    const QString text = QString("%1 km").arg(far, 0, 'f', 1);
    const double wide = p.fontMetrics().horizontalAdvance(text) + 12;
    const QRectF area = mapRect();
    QRectF label(b.x() + 12, b.y() - 11, wide, 22);
    if (label.right() > area.right()) label.moveRight(b.x() - 12);
    label.moveTop(qBound(area.top(), label.top(), area.bottom() - label.height()));
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 225));
    p.drawRoundedRect(label, 4, 4);
    p.setPen(Palette::kYou);
    p.drawText(label, Qt::AlignCenter, text);
}

// --- Aiming ----------------------------------------------------------------

void MapView::resizeEvent(QResizeEvent *)
{
    groundCache = QPixmap();
    updateFog();
}

void MapView::leaveEvent(QEvent *)
{
    hasAim = false;
    update();
}

void MapView::mouseMoveEvent(QMouseEvent *event)
{
    const Walker *w = mainWalker();
    if (!aiming || isGliding() || !w) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF at = event->position();
#else
    const QPointF at = event->localPos();
#endif
    aim = toPlace(at) - w->route.last();
    hasAim = true;
    update();
}

void MapView::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton || isGliding()) return;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    const QPointF place = toPlace(event->position());
#else
    const QPointF place = toPlace(event->localPos());
#endif
    if (!aiming) {
        if (Landscape::inside(place) == place) emit clicked(place);
        return;
    }
    if (const Walker *w = mainWalker()) emit jumped(place - w->route.last());
}

// Arrow keys turn the aim and make it longer or shorter; it begins straight downhill
void MapView::keyPressEvent(QKeyEvent *event)
{
    const Walker *w = mainWalker();
    const int key = event->key();
    const bool jump = key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space;
    const int turn = key == Qt::Key_Right ? 1 : key == Qt::Key_Left ? -1 : 0;
    const int longer = key == Qt::Key_Up ? 1 : key == Qt::Key_Down ? -1 : 0;
    if (!aiming || isGliding() || !w || !(jump || turn || longer)) {
        QWidget::keyPressEvent(event);
        return;
    }
    if (jump) {
        if (hasAim) emit jumped(aim);
        return;
    }
    const QPointF from = hasAim ? aim : -terrain.land->slope(w->route.last());
    const double angle = std::atan2(from.y(), from.x()) + (hasAim ? turn * M_PI / 36 : 0.0);
    const double far = hasAim ? qBound(0.1, length(from) + longer * 0.1, Optimizer::kReach) : 1.0;
    aim = QPointF(std::cos(angle), std::sin(angle)) * far;
    hasAim = true;
    update();
}
