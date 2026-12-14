#include "mainwindow.h"

#include <QCheckBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSettings>
#include <QSlider>
#include <QTemporaryDir>
#include <QtTest>

// Uses the window like a person would. Nothing is compared here: it must just never crash.
class TestWindow : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir settings;   // keeps the tests away from the real best results

    static QString nameOf(QWidget *w)
    {
        if (auto *b = qobject_cast<QAbstractButton *>(w)) return b->text();
        return w->metaObject()->className();
    }

    // Everything that can be clicked or changed, in a fixed order
    static QList<QWidget *> controls(MainWindow &window)
    {
        QList<QWidget *> list;
        for (QWidget *w : window.findChildren<QWidget *>())
            if (qobject_cast<QPushButton *>(w) || qobject_cast<QComboBox *>(w) || qobject_cast<QCheckBox *>(w)
                || qobject_cast<QSlider *>(w) || w->inherits("MapView") || w->inherits("HeightChart"))
                list << w;
        return list;
    }

    static void use(QWidget *w, QRandomGenerator &random)
    {
        if (!w->isVisible() || !w->isEnabled()) return;
        if (auto *button = qobject_cast<QAbstractButton *>(w)) {
            button->click();
        } else if (auto *combo = qobject_cast<QComboBox *>(w)) {
            combo->setCurrentIndex((combo->currentIndex() + 1 + int(random.bounded(combo->count() - 1))) % combo->count());
        } else if (auto *slider = qobject_cast<QSlider *>(w)) {
            slider->setValue(int(random.bounded(101)));
        } else {
            const QPoint at(int(random.bounded(qMax(1, w->width()))), int(random.bounded(qMax(1, w->height()))));
            QTest::mouseMove(w, at);
            QTest::mouseClick(w, Qt::LeftButton, Qt::NoModifier, at);
            if (random.bounded(3) == 0) QTest::keyClick(w, random.bounded(2) ? Qt::Key_Left : Qt::Key_Return);
        }
    }

private slots:
    void initTestCase()
    {
        QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, settings.path());
    }

    // Each control is the first thing used in a new window
    void everyControlFirst()
    {
        QRandomGenerator random(1);
        const int count = int(MainWindow().findChildren<QWidget *>().size());
        for (int i = 0; i < count; ++i) {
            MainWindow window;
            const QList<QWidget *> list = controls(window);
            if (i >= list.size()) return;
            window.show();
            qInfo().noquote() << "First:" << nameOf(list[i]);
            use(list[i], random);
            QTest::qWait(20);
        }
    }

    void randomUse()
    {
        for (quint32 seed = 1; seed <= 6; ++seed) {
            QRandomGenerator random(seed);
            MainWindow window;
            window.show();
            const QList<QWidget *> list = controls(window);
            for (int i = 0; i < 250; ++i) {
                use(list[random.bounded(int(list.size()))], random);
                QTest::qWait(random.bounded(10) == 0 ? 120 : 2);
            }
        }
    }
};

QTEST_MAIN(TestWindow)
#include "tst_window.moc"
