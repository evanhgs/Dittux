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

signals:
    void showRequested();
    void pauseToggled(bool paused);
    void changeHotkeyRequested();
    void quitRequested();

private:
    QSystemTrayIcon m_tray;
    QMenu *m_menu;
    QAction *m_show;
    QAction *m_pause;
};
