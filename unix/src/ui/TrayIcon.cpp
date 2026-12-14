#include "TrayIcon.h"

#include <QAction>
#include <QIcon>
#include <QMenu>

TrayIcon::TrayIcon(QObject *parent)
    : QObject(parent)
    , m_menu(new QMenu)
{
    m_show = m_menu->addAction(tr("Show Dittux"));
    m_pause = m_menu->addAction(tr("Pause capture"));
    m_pause->setCheckable(true);
    QAction *hotkey = m_menu->addAction(tr("Change hotkey…"));
    m_autostart = m_menu->addAction(tr("Launch at login"));
    m_autostart->setCheckable(true);
    m_menu->addSeparator();
    QAction *clear = m_menu->addAction(tr("Delete all clips…"));
    m_menu->addSeparator();
    QAction *quit = m_menu->addAction(tr("Quit"));
    quit->setMenuRole(QAction::NoRole);

    connect(m_show, &QAction::triggered, this, &TrayIcon::showRequested);
    connect(m_pause, &QAction::toggled, this, &TrayIcon::pauseToggled);
    connect(m_autostart, &QAction::toggled, this, &TrayIcon::launchAtLoginToggled);
    connect(hotkey, &QAction::triggered, this, &TrayIcon::changeHotkeyRequested);
    connect(clear, &QAction::triggered, this, &TrayIcon::clearHistoryRequested);
    connect(quit, &QAction::triggered, this, &TrayIcon::quitRequested);

    m_tray.setIcon(QIcon(QStringLiteral(":/icons/tray.png")));
    m_tray.setToolTip(tr("Dittux"));
    m_tray.setContextMenu(m_menu);
#ifndef Q_OS_MACOS
    connect(&m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
        if (reason == QSystemTrayIcon::Trigger)
            emit showRequested();
    });
#endif
    m_tray.show();
}

TrayIcon::~TrayIcon()
{
    m_tray.hide();
    delete m_menu;
}

void TrayIcon::setHotkeyText(const QString &nativeText)
{
    m_show->setText(nativeText.isEmpty() ? tr("Show Dittux") : tr("Show Dittux (%1)").arg(nativeText));
}

void TrayIcon::setPaused(bool paused)
{
    QSignalBlocker block(m_pause);
    m_pause->setChecked(paused);
}

void TrayIcon::setLaunchAtLogin(bool enabled)
{
    QSignalBlocker block(m_autostart);
    m_autostart->setChecked(enabled);
}
