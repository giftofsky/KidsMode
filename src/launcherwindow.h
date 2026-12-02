#pragma once

#include <QList>
#include <QTimer>
#include <QWidget>

#include "policy.h"

class QAbstractAnimation;
class QGridLayout;
class QLabel;
class QProgressBar;
class QPushButton;
class QStackedWidget;

class LauncherWindow : public QWidget
{
    Q_OBJECT
public:
    explicit LauncherWindow(QWidget *parent = nullptr);

    void setApps(const QList<AppTile> &apps);
    void setRemaining(int remainingSeconds, int totalSeconds);

    void showTiles();
    void showLock();
    void showBreak();
    void showParentGate();
    void showShield();
    void showParentChoices();
    void showPinError(const QString &message);
    void setBreakRemaining(int secondsLeft, int totalSeconds);

    // Update-over-the-air (backlog 007): the dot on the footer Parent button, and the parent
    // page's Update button plus its progress row. version == "" means nothing is known.
    void setUpdateAvailable(const QString &version);
    void showUpdateProgress(int percent);
    void showUpdateResult(bool ok, const QString &message);

    void setTopmost(bool on);
    void setAssertFocus(bool on);

signals:
    void appRequested(const AppTile &tile);
    void parentRequested();
    void parentGateCancelled();
    void pinSubmitted(const QString &pin);
    void settingsRequested();
    void addTimeRequested();
    void quitRequested();
    void updateRequested();
    void updateLater();
    void updateInstallRequested();

protected:
    bool event(QEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildTilesPage();
    void buildLockPage();
    void buildBreakPage();
    void buildShieldPage();
    void showKeypad();
    void appendPinDigit(const QString &digit);
    void updateDots();
    void applyTopmost();
    void pulseUpdateDot();

    QStackedWidget *m_pages = nullptr;
    QStackedWidget *m_lockPages = nullptr;
    QGridLayout *m_tileGrid = nullptr;
    QProgressBar *m_timeBar = nullptr;
    QProgressBar *m_breakBar = nullptr;
    QLabel *m_pinDots = nullptr;
    QLabel *m_pinMessage = nullptr;
    QLabel *m_lockTitle = nullptr;
    QLabel *m_lockSubtitle = nullptr;
    QPushButton *m_gateCancel = nullptr;   // keypad page, gate only
    QPushButton *m_parentCancel = nullptr; // choices page, gate only
    QPushButton *m_topUp = nullptr;        // choices page, lock screen only
    QPushButton *m_parentButton = nullptr; // footer, the one that can grow a dot
    QLabel *m_updateDot = nullptr;         // "a grown-up can check for something new"
    QAbstractAnimation *m_updatePulse = nullptr;
    QTimer m_updateBlink{ this };          // re-pulses the dot while an update is known
    QPushButton *m_updateButton = nullptr; // choices page, only while an update is known
    QWidget *m_updateBox = nullptr;        // choices page: progress bar, status, Install/Later
    QProgressBar *m_updateBar = nullptr;
    QLabel *m_updateStatus = nullptr;
    QPushButton *m_updateInstall = nullptr;
    QPushButton *m_updateLater = nullptr;
    QString m_updateVersion;
    QString m_pin;
    bool m_gateMode = false;
    bool m_assertFocus = false;
    bool m_lowTime = false;
    bool m_topmost = false;
};
