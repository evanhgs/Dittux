#pragma once
#include <QDialog>

class HotkeyManager;
class QKeySequenceEdit;

class HotkeyDialog : public QDialog
{
    Q_OBJECT
public:
    explicit HotkeyDialog(HotkeyManager *manager, QWidget *parent = nullptr);

signals:
    void hotkeyChanged(const QKeySequence &sequence);

protected:
    void accept() override;

private:
    HotkeyManager *m_manager;
    QKeySequenceEdit *m_edit;
};
