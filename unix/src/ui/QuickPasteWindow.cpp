#include "QuickPasteWindow.h"

#include "ClipDelegate.h"
#include "ClipListModel.h"
#include "core/Database.h"
#include "core/Settings.h"
#include "platform/Platform.h"

#include <QAction>
#include <QCursor>
#include <QFrame>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QScreen>
#include <QVBoxLayout>

QuickPasteWindow::QuickPasteWindow(Database *db, QWidget *parent)
    : QWidget(parent, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
    , m_db(db)
    , m_model(new ClipListModel(db, this))
{
    setObjectName(QStringLiteral("QuickPasteWindow"));
    setAttribute(Qt::WA_MacAlwaysShowToolWindow);
    resize(Settings::windowSize());

    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto *panel = new QFrame(this);
    panel->setObjectName(QStringLiteral("panel"));
    panel->setStyleSheet(QStringLiteral("QFrame#panel { border: 1px solid palette(mid); background: palette(window); }"));
    outer->addWidget(panel);

    auto *layout = new QVBoxLayout(panel);
    layout->setContentsMargins(6, 6, 6, 6);
    layout->setSpacing(6);

    m_search = new QLineEdit(panel);
    m_search->setPlaceholderText(tr("Search…"));
    m_search->setClearButtonEnabled(true);
    m_search->installEventFilter(this);
    layout->addWidget(m_search);

    m_list = new QListView(panel);
    m_list->setModel(m_model);
    m_list->setItemDelegate(new ClipDelegate(m_list));
    m_list->setFrameShape(QFrame::NoFrame);
    m_list->setFocusPolicy(Qt::NoFocus);
    m_list->setUniformItemSizes(false);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setContextMenuPolicy(Qt::CustomContextMenu);
    layout->addWidget(m_list, 1);
    setFocusProxy(m_search);

    m_debounce.setSingleShot(true);
    m_debounce.setInterval(100);
    connect(&m_debounce, &QTimer::timeout, this, [this] {
        m_model->setSearch(m_search->text());
        selectRow(0);
    });
    connect(m_search, &QLineEdit::textChanged, this, [this] { m_debounce.start(); });
    connect(m_list, &QListView::doubleClicked, this, [this](const QModelIndex &i) { pasteRow(i.row()); });
    connect(m_list, &QWidget::customContextMenuRequested, this, &QuickPasteWindow::showContextMenu);

    // Clicking another app's window makes ours inactive: close, like Ditto.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive)
            hideIfOutside();
    });

    m_model->reload();
}

void QuickPasteWindow::reload()
{
    const int row = m_list->currentIndex().row();
    m_model->reload();
    selectRow(qMax(row, 0));
}

void QuickPasteWindow::showAtCursor()
{
    rememberFrontApp();

    m_debounce.stop();
    m_search->clear();
    m_model->setSearch(QString());
    m_model->reload();
    selectRow(0);

    const QPoint cursor = QCursor::pos();
    QScreen *screen = QGuiApplication::screenAt(cursor);
    if (!screen)
        screen = QGuiApplication::primaryScreen();
    const QRect avail = screen->availableGeometry();
    const QSize sz = size();
    const int x = qBound(avail.left(), cursor.x(), qMax(avail.left(), avail.right() - sz.width() + 1));
    const int y = qBound(avail.top(), cursor.y(), qMax(avail.top(), avail.bottom() - sz.height() + 1));
    move(x, y);

    m_wasActive = false;
    show();
    prepareFloatingWindow(this);
    activateSelf();
    raise();
    activateWindow();
    m_search->setFocus();

    startOutsideClickMonitor([this] { hideIfOutside(); });
}

void QuickPasteWindow::hideIfOutside()
{
    if (isVisible() && !m_menuOpen)
        hide();
}

void QuickPasteWindow::selectRow(int row)
{
    const int count = m_model->rowCount();
    if (count == 0)
        return;
    row = qBound(0, row, count - 1);
    const QModelIndex idx = m_model->index(row, 0);
    m_list->setCurrentIndex(idx);
    m_list->scrollTo(idx);
}

void QuickPasteWindow::moveSelection(int delta)
{
    int row = m_list->currentIndex().row();
    if (row < 0)
        row = 0;
    row += delta;
    // Load more pages if we are about to run past the end.
    while (row >= m_model->rowCount() && m_model->canFetchMore({})) {
        const int before = m_model->rowCount();
        m_model->fetchMore({});
        if (m_model->rowCount() == before)
            break;
    }
    selectRow(row);
}

void QuickPasteWindow::pasteRow(int row)
{
    const qint64 id = m_model->idAt(row);
    if (id < 0)
        return;
    const QList<ClipFormat> formats = m_db->loadFormats(id);
    if (formats.isEmpty())
        return;
    writeClipboard(formats);
    hide();
    pasteToPreviousApp();
}

void QuickPasteWindow::pasteCurrent() { pasteRow(m_list->currentIndex().row()); }

void QuickPasteWindow::deleteCurrent()
{
    const int row = m_list->currentIndex().row();
    const qint64 id = m_model->idAt(row);
    if (id < 0)
        return;
    m_db->deleteClip(id);
    m_model->reload();
    selectRow(row);
}

void QuickPasteWindow::clearHistory()
{
    const qint64 count = m_db->clipCount();
    const bool visible = isVisible();
    if (count <= 0) {
        if (!visible) {
            activateSelf();
            QMessageBox::information(nullptr, tr("Dittux"), tr("The history is already empty."));
        }
        return;
    }
    // The window hides when it loses the focus: keep it open while the dialog is up.
    m_menuOpen = true;
    if (!visible)
        activateSelf();
    const auto answer = QMessageBox::question(
        visible ? this : nullptr, tr("Delete all clips"),
        tr("Delete all %n copied item(s) from the history?\nThis cannot be undone.", nullptr, int(count)),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    m_menuOpen = false;
    if (answer == QMessageBox::Yes) {
        if (m_db->deleteAll() < 0)
            qWarning("Dittux: delete all failed: %s", qPrintable(m_db->lastError()));
        m_search->clear();
        m_model->setSearch(QString());
        m_model->reload();
    }
    if (isVisible()) {
        activateWindow();
        m_search->setFocus();
    }
}

void QuickPasteWindow::showContextMenu(const QPoint &pos)
{
    const QModelIndex idx = m_list->indexAt(pos);
    if (idx.isValid())
        m_list->setCurrentIndex(idx);
    QMenu menu(this);
    QAction *paste = nullptr;
    QAction *del = nullptr;
    if (idx.isValid()) {
        paste = menu.addAction(tr("Paste"));
        del = menu.addAction(tr("Delete"));
        menu.addSeparator();
    }
    QAction *delAll = menu.addAction(tr("Delete all…"));
    delAll->setEnabled(m_model->rowCount() > 0);
    m_menuOpen = true;
    QAction *chosen = menu.exec(m_list->viewport()->mapToGlobal(pos));
    m_menuOpen = false;
    if (!chosen) {
        if (isVisible())
            m_search->setFocus();
    } else if (chosen == paste) {
        pasteCurrent();
    } else if (chosen == del) {
        deleteCurrent();
    } else if (chosen == delAll) {
        clearHistory();
    }
}

bool QuickPasteWindow::handleKey(QKeyEvent *e)
{
    const Qt::KeyboardModifiers mods = e->modifiers();
    const int key = e->key();
    const int page = qMax(1, m_list->viewport()->height() / qMax(1, m_list->sizeHintForRow(0)) - 1);

    // Ctrl+1..9 / Meta+1..9 (Cmd or Control on macOS)
    if ((mods & (Qt::ControlModifier | Qt::MetaModifier)) && key >= Qt::Key_1 && key <= Qt::Key_9) {
        pasteRow(key - Qt::Key_1);
        return true;
    }
    if (key == Qt::Key_Delete && (mods & Qt::ShiftModifier) && (mods & Qt::ControlModifier)) {
        clearHistory();
        return true;
    }
    if (key == Qt::Key_Delete && (mods & Qt::ShiftModifier)) {
        deleteCurrent();
        return true;
    }
    if ((key == Qt::Key_Backspace || key == Qt::Key_Delete) && (mods & Qt::ControlModifier)) {
        deleteCurrent();
        return true;
    }

    switch (key) {
    case Qt::Key_Up: moveSelection(-1); return true;
    case Qt::Key_Down: moveSelection(1); return true;
    case Qt::Key_PageUp: moveSelection(-page); return true;
    case Qt::Key_PageDown: moveSelection(page); return true;
    case Qt::Key_Home: selectRow(0); return true;
    case Qt::Key_End:
        while (m_model->canFetchMore({})) {
            const int before = m_model->rowCount();
            m_model->fetchMore({});
            if (m_model->rowCount() == before)
                break;
        }
        selectRow(m_model->rowCount() - 1);
        return true;
    case Qt::Key_Return:
    case Qt::Key_Enter: pasteCurrent(); return true;
    case Qt::Key_Escape: hide(); return true;
    default: return false;
    }
}

bool QuickPasteWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_search && event->type() == QEvent::KeyPress)
        return handleKey(static_cast<QKeyEvent *>(event));
    return QWidget::eventFilter(watched, event);
}

void QuickPasteWindow::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::ActivationChange && isVisible()) {
        if (isActiveWindow())
            m_wasActive = true;
        else if (m_wasActive)
            hideIfOutside();
    }
}

void QuickPasteWindow::hideEvent(QHideEvent *event)
{
    stopOutsideClickMonitor();
    Settings::setWindowSize(size());
    QWidget::hideEvent(event);
}
