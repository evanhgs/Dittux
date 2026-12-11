#include "HotkeyDialog.h"

#include "core/Settings.h"
#include "platform/Platform.h"

#include <QDialogButtonBox>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

HotkeyDialog::HotkeyDialog(HotkeyManager *manager, QWidget *parent)
    : QDialog(parent), m_manager(manager), m_edit(new QKeySequenceEdit(this))
{
    setWindowTitle(tr("Change hotkey"));
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Press the new shortcut for the quick paste window:"), this));
    m_edit->setKeySequence(QKeySequence(Settings::hotkey(), QKeySequence::PortableText));
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    m_edit->setMaximumSequenceLength(1);
#endif
    layout->addWidget(m_edit);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

void HotkeyDialog::accept()
{
    QKeySequence seq = m_edit->keySequence();
    if (seq.count() > 1) // only the first combination is used
        seq = QKeySequence(seq[0]);
    const QKeySequence previous(Settings::hotkey(), QKeySequence::PortableText);
    if (seq.isEmpty() || !m_manager->setHotkey(seq)) {
        QMessageBox::warning(this, tr("Change hotkey"),
                             tr("The shortcut \"%1\" could not be registered. It may be used by another "
                                "application, or global shortcuts may be unavailable on this system "
                                "(Wayland: bind \"dittux --show\" in your desktop settings).")
                                 .arg(seq.toString(QKeySequence::NativeText)));
        m_manager->setHotkey(previous); // restore the previous binding
        return;
    }
    Settings::setHotkey(seq.toString(QKeySequence::PortableText));
    emit hotkeyChanged(seq);
    QDialog::accept();
}
