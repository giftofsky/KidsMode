#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QProcess>
#include <QSet>
#include <QTimer>

#include "policy.h"
#include "state.h"
#include "updatechecker.h"

class HudWindow;
class LauncherWindow;
class SessionTimer;

class SessionController : public QObject
{
    Q_OBJECT
public:
    SessionController(LauncherWindow *launcher, HudWindow *hud, QObject *parent = nullptr);

    bool start();

private:
    enum class State { Launcher, AppRunning, OnBreak, Locked, Settings, ParentGate };

    void enterLauncher();
    void enterLocked();
    void enterBreak();
    void tickBreak();
    void endBreak();
    void backToBreak();
    bool showSetup();
    void showParentGate();
    void openSettingsDialog();
    void onLockSettingsRequested();
    void requestApp(const AppTile &tile);
    void onChildFinished();
    void onChildError(QProcess::ProcessError error);
    void stopChild();
    void goHome();
    void onTick();
    void onPinSubmitted(const QString &pin);
    void addTime();
    void quitSession();
    void checkForUpdates();
    void scheduleDailyCheck();
    void onChecked(const UpdateInfo &info, bool networkOk);
    void startUpdateDownload();
    void installAndRestart();
    bool suspendChild();
    void resumeChild();
    void save();
    void updateHud();
    int totalBudget() const;
    void killOrphan();
    void pollChildWindow();
    void enforceZOrder();
    void enforceChildOnTop();
    void enforceLauncherOnScreen();
    void bringChildToFront();
    void shieldAsDesktop();
    void setTaskbarVisible(bool visible);
    bool adoptLaunchedWindow();
    void finishApp();

    LauncherWindow *m_launcher;
    HudWindow *m_hud;
    SessionTimer *m_timer;
    QProcess m_child;
    QTimer m_clock;
    QElapsedTimer m_childTimer;
    QTimer m_windowPoll;
    QTimer m_guard;
    UpdateChecker m_updater;             // the app's only network use (backlog 007)
    UpdateInfo m_update;                 // what update.json knew at start, plus fresh checks
    QTimer m_updateTimer;                // single-shot, re-armed for 13:00 after every fire
    QSet<quintptr> m_windowsBefore;
    quintptr m_childWindow = 0; // HWND kept on top of the backdrop
    qint64 m_windowPid = 0;     // process that owns that window
    bool m_adoptedWindow = false;
    bool m_adopting = false;
    int m_windowTries = 0;
    Policy m_policy;
    UsageState m_usage;
    bool m_suspended = false; // the app was hidden, not killed, when the time ran out
    int m_breakLeft = 0;      // seconds of break left; the day's budget waits while it runs
    State m_gateReturn = State::Launcher; // where Cancel or Settings goes back to from the PIN gate
    State m_state = State::Launcher;
};
