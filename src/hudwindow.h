#pragma once

#include <QTimer>
#include <QWidget>

class QLabel;
class QProgressBar;

class HudWindow : public QWidget
{
    Q_OBJECT
public:
    explicit HudWindow(QWidget *parent = nullptr);

    void setRemaining(int remainingSeconds, int totalSeconds);
    // The heads-up that a break is coming: a transition a child did not see coming is the one
    // that ends in tears.
    void setBreakSoon(bool soon);

signals:
    void homeRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

private:
    void setDim(bool dim);
    void refresh();

    QLabel *m_label = nullptr;
    QProgressBar *m_bar = nullptr;
    QTimer m_idle; // dim again a few seconds after the last touch
    int m_remaining = 0;
    int m_total = 1;
    bool m_low = false;
    bool m_breakSoon = false;
};
