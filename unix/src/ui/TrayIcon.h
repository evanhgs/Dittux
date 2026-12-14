#pragma once
#include <QObject>
#include <QSystemTrayIcon>

class QAction;
class QMenu;

class TrayIcon : public QObject
{
    Q_OBJECT
public:
    explicit TrayIcon(QObject *parent = nullptr);
    ~TrayIcon() override;

    void setHotkeyText(const QString &nativeText);
    void setPaused(bool paused);
    void setLaunchAtLogin(bool enabled);

signals:
    void showRequested();
    void pauseToggled(bool paused);
    void launchAtLoginToggled(bool enabled);
    void changeHotkeyRequested();
    void clearHistoryRequested();
    void quitRequested();

private:
    QSystemTrayIcon m_tray;
    QMenu *m_menu;
    QAction *m_show;
    QAction *m_pause;
    QAction *m_autostart;
};
