#include "settingsdialog.h"

#include "appicon.h"
#include "pin.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpressionValidator>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>

SettingsDialog::SettingsDialog(const Policy &policy, bool setupMode, QWidget *parent)
    : QDialog(parent)
    , m_policy(policy)
    , m_setupMode(setupMode)
{
    setWindowTitle(setupMode ? tr("Set up Kids Mode") : tr("Kids Mode settings"));
    setMinimumWidth(520);

    auto *layout = new QVBoxLayout(this);

    auto *intro = new QLabel(setupMode
                                 ? tr("Choose a PIN, a daily limit and the apps your child may open.\n"
                                      "Run this while logged in as the child.")
                                 : tr("Changes are applied when you press OK."),
                             this);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    m_budget = new QSpinBox(this);
    m_budget->setRange(5, 480);
    m_budget->setSingleStep(5);
    m_budget->setSuffix(tr(" min"));
    m_budget->setValue(policy.budgetSeconds > 0 ? policy.budgetSeconds / 60 : 60);
    auto *budgetRow = new QFormLayout;
    budgetRow->addRow(tr("Time per day:"), m_budget);
    layout->addLayout(budgetRow);

    // The checkbox on the group is the switch: off means no break page at all. It is a group
    // toggle rather than a separate row, so the two spin boxes and their reason sit together.
    m_breaks = new QGroupBox(tr("Remind my child to take a break"), this);
    m_breaks->setCheckable(true);
    m_breaks->setChecked(policy.breakEverySeconds > 0);
    auto *breaksLayout = new QVBoxLayout(m_breaks);
    m_breakEvery = new QSpinBox(m_breaks);
    m_breakEvery->setRange(10, 120);
    m_breakEvery->setSingleStep(5);
    m_breakEvery->setSuffix(tr(" min"));
    m_breakEvery->setValue(policy.breakEverySeconds > 0 ? qBound(10, policy.breakEverySeconds / 60, 120)
                                                        : 30);
    m_breakLength = new QSpinBox(m_breaks);
    m_breakLength->setRange(1, 15);
    m_breakLength->setSuffix(tr(" min"));
    m_breakLength->setValue(policy.breakSeconds > 0 ? qBound(1, policy.breakSeconds / 60, 15) : 5);
    auto *breakRows = new QFormLayout;
    breakRows->addRow(tr("After:"), m_breakEvery);
    breakRows->addRow(tr("For:"), m_breakLength);
    breaksLayout->addLayout(breakRows);
    auto *breakHint = new QLabel(tr("The wellbeing guidance for 5 to 11 year olds asks for a break "
                                    "from the screen every 30 minutes. 30 minutes of play, then "
                                    "5 minutes to look far away and move, is what that sounds like."),
                                 m_breaks);
    breakHint->setWordWrap(true);
    breakHint->setToolTip(tr("Sedentary-behaviour recommendations for school-age children (WHO, "
                             "Sedentary Behaviour Research Network): break up screen time at least "
                             "once every 30 minutes. Under about 2 minutes does little for tired "
                             "eyes, so the break is 5."));
    breaksLayout->addWidget(breakHint);
    layout->addWidget(m_breaks);
    m_breakEvery->setEnabled(m_breaks->isChecked());
    m_breakLength->setEnabled(m_breaks->isChecked());
    connect(m_breaks, &QGroupBox::toggled, m_breakEvery, &QWidget::setEnabled);
    connect(m_breaks, &QGroupBox::toggled, m_breakLength, &QWidget::setEnabled);

    auto *appsGroup = new QGroupBox(tr("Apps"), this);
    auto *appsLayout = new QVBoxLayout(appsGroup);
    m_apps = new QListWidget(appsGroup);
    m_apps->setIconSize(QSize(28, 28));
    m_apps->setMinimumHeight(150);
    appsLayout->addWidget(m_apps);
    auto *appButtons = new QHBoxLayout;
    auto *addInstalled = new QPushButton(tr("Add from Start Menu..."), appsGroup);
    auto *add = new QPushButton(tr("Add app..."), appsGroup);
    auto *rename = new QPushButton(tr("Rename..."), appsGroup);
    auto *remove = new QPushButton(tr("Remove"), appsGroup);
    // The four buttons look alike and two of them add, so each one says what it really does.
    addInstalled->setToolTip(tr("Pick from the apps in the Windows Start Menu, Store games "
                                "included. Nothing is installed or removed on this PC."));
    add->setToolTip(tr("Choose a program file (.exe) yourself, for a game or tool that is not "
                       "listed in the Start Menu."));
    rename->setToolTip(tr("Change only the name on the tile your child sees. The app itself and "
                          "the Windows Start Menu keep their own names."));
    remove->setToolTip(tr("Take the app out of Kids Mode. It stays installed on this PC."));
    appButtons->addWidget(addInstalled);
    appButtons->addWidget(add);
    appButtons->addWidget(rename);
    appButtons->addWidget(remove);
    appButtons->addStretch();
    appsLayout->addLayout(appButtons);
    layout->addWidget(appsGroup, 1);
    connect(addInstalled, &QPushButton::clicked, this, &SettingsDialog::addFromStartMenu);
    connect(add, &QPushButton::clicked, this, &SettingsDialog::addApp);
    connect(rename, &QPushButton::clicked, this, &SettingsDialog::renameApp);
    connect(remove, &QPushButton::clicked, this, &SettingsDialog::removeApp);

    auto *pinGroup = new QGroupBox(tr("Parent PIN"), this);
    auto *pinLayout = new QFormLayout(pinGroup);
    m_pin = new QLineEdit(pinGroup);
    m_pinConfirm = new QLineEdit(pinGroup);
    const QRegularExpressionValidator *validator =
        new QRegularExpressionValidator(QRegularExpression(QStringLiteral("^[0-9]{0,4}$")), pinGroup);
    for (QLineEdit *field : {m_pin, m_pinConfirm}) {
        field->setValidator(validator);
        field->setMaxLength(4);
        field->setEchoMode(QLineEdit::Password);
        field->setMaximumWidth(120);
    }
    // A saved PIN is only stored hashed; blank keeps it. The hint is text, not four dots:
    // password echo makes dots read as an entry the parent never typed, and a tooltip needs
    // a mouse.
    m_pin->setPlaceholderText(!setupMode && policy.hasPin() ? tr("blank = keep")
                                                            : tr("4 digits"));
    if (!setupMode && policy.hasPin())
        m_pin->setToolTip(tr("Leave blank to keep the current PIN"));
    m_pinConfirm->setPlaceholderText(tr("Repeat"));
    pinLayout->addRow(tr("PIN:"), m_pin);
    pinLayout->addRow(tr("Repeat:"), m_pinConfirm);

    if (setupMode || !policy.hasPin()) {
        layout->addWidget(pinGroup);
    } else {
        // Getting in here already took the PIN, so two empty password boxes in the middle of the
        // form read as a second password to type before an app may be changed. They are only for
        // choosing a new PIN, so they stay out of the way until someone asks for that.
        auto *changePin = new QPushButton(tr("Change PIN..."), this);
        changePin->setToolTip(tr("You do not need the PIN to change the apps or the time limit. "
                                 "This is only if you want a new PIN."));
        layout->addWidget(changePin, 0, Qt::AlignLeft);
        layout->addWidget(pinGroup);
        pinGroup->hide();
        connect(changePin, &QPushButton::clicked, pinGroup, [pinGroup, changePin] {
            changePin->hide();
            pinGroup->show();
        });
    }

    auto *honesty = new QLabel(tr("Kids Mode is a boundary, not a lock: an administrator can "
                                  "always remove it."),
                               this);
    honesty->setWordWrap(true);
    honesty->setStyleSheet(QStringLiteral("color:#7a6f63;"));
    layout->addWidget(honesty);

    // The number to ask a parent for when something is wrong; the same one the exe's file
    // properties and the update check carry (CMake's project VERSION).
    auto *version = new QLabel(tr("Kids Mode %1").arg(QApplication::applicationVersion()), this);
    version->setStyleSheet(QStringLiteral("color:#9a8f83;"));
    layout->addWidget(version);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &SettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &SettingsDialog::reject);
    layout->addWidget(buttons);

    syncAppsToList();
}

void SettingsDialog::syncAppsToList()
{
    m_apps->clear();
    for (const AppTile &tile : m_policy.apps)
        new QListWidgetItem(appIcon(tile), tile.label(), m_apps);
    // No per-app tooltip: the exe path is for debugging, not for choosing, and the Start Menu
    // does not show it either. The kid tile keeps the real name in its tooltip.
}

void SettingsDialog::addApp()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Choose an app"),
                                                      QStringLiteral("C:/Program Files"),
                                                      tr("Programs (*.exe)"));
    if (path.isEmpty())
        return;

    const QFileInfo info(path);
    m_policy.apps.append(AppTile{info.completeBaseName(), QDir::toNativeSeparators(path), {}});
    syncAppsToList();
}

void SettingsDialog::addFromStartMenu()
{
    QApplication::setOverrideCursor(Qt::WaitCursor);
    const QList<AppTile> found = installedApps();
    QApplication::restoreOverrideCursor();
    if (found.isEmpty()) {
        QMessageBox::information(this, tr("Add from Start Menu"),
                                 tr("Could not read the Start Menu."));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("Add from Start Menu"));
    dlg.resize(560, 500);
    auto *dlgLayout = new QVBoxLayout(&dlg);
    auto *search = new QLineEdit(&dlg);
    search->setPlaceholderText(tr("Search, for example: math"));
    auto *list = new QListWidget(&dlg);
    list->setIconSize(QSize(24, 24));
    for (int i = 0; i < found.size(); ++i) {
        auto *item = new QListWidgetItem(found.at(i).name, list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(Qt::Unchecked);
        item->setData(Qt::UserRole, i);
        item->setToolTip(found.at(i).args.isEmpty() ? found.at(i).exePath
                                                    : found.at(i).exePath + QLatin1Char(' ') + found.at(i).args);
    }
    connect(search, &QLineEdit::textChanged, list, [list](const QString &text) {
        for (int i = 0; i < list->count(); ++i)
            list->item(i)->setHidden(!text.isEmpty()
                                     && !list->item(i)->text().contains(text, Qt::CaseInsensitive));
    });

    // Icons pop in lazily: resolving a Store logo is a shell round-trip, so feed the
    // list a few rows per tick instead of blocking the dialog open. appIcon() caches,
    // so scrolling back or reopening the dialog is instant.
    auto nextRow = std::make_shared<int>(0);
    auto *iconTimer = new QTimer(&dlg);
    connect(iconTimer, &QTimer::timeout, &dlg, [list, found, nextRow, iconTimer]() {
        for (int n = 0; n < 6 && *nextRow < list->count(); ++n, ++*nextRow)
            list->item(*nextRow)
                ->setIcon(appIcon(found.at(list->item(*nextRow)->data(Qt::UserRole).toInt())));
        if (*nextRow >= list->count())
            iconTimer->stop();
    });
    iconTimer->start(20);
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    dlgLayout->addWidget(search);
    dlgLayout->addWidget(list, 1);
    dlgLayout->addWidget(box);
    if (dlg.exec() != QDialog::Accepted)
        return;

    int added = 0;
    for (int i = 0; i < list->count(); ++i) {
        const QListWidgetItem *item = list->item(i);
        if (item->checkState() != Qt::Checked)
            continue;
        const AppTile &tile = found.at(item->data(Qt::UserRole).toInt());
        const bool exists = std::any_of(m_policy.apps.cbegin(), m_policy.apps.cend(),
                                        [&](const AppTile &a) { return a.name == tile.name; });
        if (!exists) {
            m_policy.apps.append(tile);
            ++added;
        }
    }
    if (added)
        syncAppsToList();
}

// Accessibility and touch selection can mark an item without making it current.
int SettingsDialog::selectedAppRow() const
{
    QListWidgetItem *item = m_apps->currentItem();
    if (!item && !m_apps->selectedItems().isEmpty())
        item = m_apps->selectedItems().constFirst();
    const int row = item ? m_apps->row(item) : -1;
    return (row >= 0 && row < m_policy.apps.size()) ? row : -1;
}

void SettingsDialog::renameApp()
{
    const int row = selectedAppRow();
    if (row < 0)
        return;

    const AppTile &tile = m_policy.apps.at(row);
    bool ok = false;
    const QString text = QInputDialog::getText(this, tr("Rename app"),
                                              tr("Name your child sees for \"%1\":").arg(tile.name),
                                              QLineEdit::Normal, tile.label(), &ok)
                             .trimmed();
    if (!ok || text.isEmpty())
        return;

    m_policy.apps[row].shownName = text;
    syncAppsToList();
}

void SettingsDialog::removeApp()
{
    const int row = selectedAppRow();
    if (row < 0)
        return;

    const QString name = m_policy.apps.at(row).name;
    const auto answer = QMessageBox::question(this, tr("Remove app"),
                                              tr("Remove \"%1\" from Kids Mode?").arg(name));
    if (answer != QMessageBox::Yes)
        return;

    m_policy.apps.removeAt(row);
    syncAppsToList();
}

void SettingsDialog::accept()
{
    const QString pin = m_pin->text();

    if (pin.isEmpty() && m_setupMode) {
        QMessageBox::warning(this, tr("Kids Mode"), tr("Choose a 4-digit PIN."));
        return;
    }
    if (!pin.isEmpty()) {
        if (pin.size() != 4) {
            QMessageBox::warning(this, tr("Kids Mode"), tr("The PIN must be exactly 4 digits."));
            return;
        }
        if (pin != m_pinConfirm->text()) {
            QMessageBox::warning(this, tr("Kids Mode"), tr("The PINs do not match."));
            return;
        }
        const Pin::Hash hash = Pin::create(pin);
        m_policy.pinSalt = hash.salt;
        m_policy.pinHash = hash.hash;
        m_policy.pinIterations = hash.iterations;
    }
    if (m_policy.apps.isEmpty()) {
        QMessageBox::warning(this, tr("Kids Mode"), tr("Add at least one app."));
        return;
    }

    m_policy.budgetSeconds = m_budget->value() * 60;
    m_policy.breakEverySeconds = m_breaks->isChecked() ? m_breakEvery->value() * 60 : 0;
    m_policy.breakSeconds = m_breakLength->value() * 60;
    QDialog::accept();
}
