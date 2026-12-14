#pragma once
#include <QTimer>
#include <QWidget>

class ClipDelegate;
class ClipListModel;
class Database;
class QLineEdit;
class QListView;

class QuickPasteWindow : public QWidget
{
    Q_OBJECT
public:
    explicit QuickPasteWindow(Database *db, QWidget *parent = nullptr);

    void reload(); // call after a clip was added

public slots:
    void showAtCursor();
    // Asks for confirmation, then deletes the whole history.
    void clearHistory();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void selectRow(int row);
    void moveSelection(int delta);
    void pasteRow(int row);
    void pasteCurrent();
    void deleteCurrent();
    void showContextMenu(const QPoint &pos);
    bool handleKey(QKeyEvent *event);
    void hideIfOutside();

    Database *m_db;
    ClipListModel *m_model;
    QLineEdit *m_search;
    QListView *m_list;
    QTimer m_debounce;
    bool m_wasActive = false;
    bool m_menuOpen = false;
};
