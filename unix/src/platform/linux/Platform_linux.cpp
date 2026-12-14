#include "platform/Platform.h"
#include "platform/Autostart.h"

#include <QClipboard>
#include <QElapsedTimer>
#include <QHash>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QWidget>

namespace {

const QString kPasswordHint = QStringLiteral("x-kde-passwordManagerHint");

QByteArray runWlPaste(const QStringList &args)
{
    QProcess p;
    p.start(QStringLiteral("wl-paste"), args);
    if (!p.waitForFinished(2000)) {
        p.kill();
        return {};
    }
    return p.exitCode() == 0 ? p.readAllStandardOutput() : QByteArray();
}

QList<ClipFormat> readWayland()
{
    QList<ClipFormat> out;
    const QStringList types = QString::fromUtf8(runWlPaste({QStringLiteral("--list-types")}))
                                  .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (types.contains(kPasswordHint))
        return out;

    auto fetch = [&](const QString &type) { return runWlPaste({QStringLiteral("-n"), QStringLiteral("-t"), type}); };

    if (types.contains(ClipFormats::UriList)) {
        const QStringList uris = ClipFormats::decodeUriList(fetch(ClipFormats::UriList));
        QStringList files;
        for (const QString &u : uris)
            if (u.startsWith(QStringLiteral("file:")))
                files << u;
        if (!files.isEmpty()) {
            out.append({ClipFormats::UriList, ClipFormats::encodeUriList(files)});
            return out;
        }
    }
    const QString textType = QStringLiteral("text/plain;charset=utf-8");
    if (types.contains(textType)) {
        const QString text = QString::fromUtf8(fetch(textType));
        if (!text.isEmpty())
            out.append({ClipFormats::UnicodeText, ClipFormats::encodeUnicodeText(text)});
    }
    if (types.contains(QStringLiteral("text/html"))) {
        const QString html = QString::fromUtf8(fetch(QStringLiteral("text/html")));
        if (!html.isEmpty())
            out.append({ClipFormats::Html, ClipFormats::encodeCfHtml(html)});
    }
    if (types.contains(QStringLiteral("image/png"))) {
        const QByteArray png = fetch(QStringLiteral("image/png"));
        if (!png.isEmpty())
            out.append({ClipFormats::Png, png});
    }
    return out;
}

// wl-paste --watch needs the wlroots/ext data-control protocol (wlroots
// compositors, KDE). GNOME has none: there Dittux runs through XWayland (see
// main.cpp), where QClipboard is notified of every change via XFixes.
bool useWayland()
{
    return QGuiApplication::platformName() == QStringLiteral("wayland")
        && !QStandardPaths::findExecutable(QStringLiteral("wl-paste")).isEmpty();
}

} // namespace

// ------------------------------------------------------------ ClipboardWatcher

struct ClipboardWatcher::Impl
{
    QProcess *process = nullptr;
    QByteArray buffer;
    QElapsedTimer startedAt;
    bool paused = false;
    bool stopping = false;
    bool useQClipboard = false;
    bool qclipboardConnected = false;
};

ClipboardWatcher::ClipboardWatcher(QObject *parent) : QObject(parent), d(new Impl) {}

ClipboardWatcher::~ClipboardWatcher()
{
    d->stopping = true;
    if (d->process) {
        d->process->disconnect(this);
        d->process->kill();
        d->process->waitForFinished(500);
    }
}

void ClipboardWatcher::start()
{
    if (d->useQClipboard || !useWayland()) {
        startQClipboard();
        return;
    }
    if (d->process) {
        d->process->deleteLater();
        d->buffer.clear();
    }
    d->process = new QProcess(this);
    d->startedAt.start();
    connect(d->process, &QProcess::readyReadStandardOutput, this, [this] {
        d->buffer += d->process->readAllStandardOutput();
        while (true) {
            const qsizetype nl = d->buffer.indexOf('\n');
            if (nl < 0)
                break;
            d->buffer.remove(0, nl + 1);
            if (d->paused)
                continue;
            const QList<ClipFormat> formats = readWayland();
            if (!formats.isEmpty())
                emit changed(formats);
        }
    });
    connect(d->process, &QProcess::finished, this, [this](int exitCode) {
        if (d->stopping)
            return;
        if (exitCode != 0 && d->startedAt.elapsed() < 3000) {
            // e.g. "Watch mode requires a compositor that supports the wlroots data-control protocol"
            qWarning("Dittux: wl-paste --watch is not supported here (%s); using QClipboard.",
                     d->process->readAllStandardError().trimmed().constData());
            d->useQClipboard = true;
        }
        QTimer::singleShot(d->useQClipboard ? 0 : 2000, this, &ClipboardWatcher::start);
    });
    d->process->start(QStringLiteral("wl-paste"), {QStringLiteral("--watch"), QStringLiteral("echo")});
}

void ClipboardWatcher::startQClipboard()
{
    if (d->qclipboardConnected)
        return;
    d->qclipboardConnected = true;
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, [this] {
        if (d->paused)
            return;
        const QMimeData *mime = QGuiApplication::clipboard()->mimeData();
        if (!mime || mime->hasFormat(kPasswordHint))
            return;
        const QList<ClipFormat> formats = ClipFormats::fromMimeData(mime);
        if (!formats.isEmpty())
            emit changed(formats);
    });
}

void ClipboardWatcher::setPaused(bool paused) { d->paused = paused; }

// --------------------------------------------------------------------- Hotkey

// Wayland does not let an application grab keys globally. On GNOME (Wayland
// and X11) the hotkey is registered as a desktop custom shortcut that runs
// "dittux --show"; the running instance receives it through the local socket.

namespace {

const QString kMediaKeys = QStringLiteral("org.gnome.settings-daemon.plugins.media-keys");
const QString kCustomPath = QStringLiteral("/org/gnome/settings-daemon/plugins/media-keys/custom-keybindings/dittux/");

QString gsettings(const QStringList &args, bool *ok = nullptr)
{
    QProcess p;
    p.start(QStringLiteral("gsettings"), args);
    const bool done = p.waitForFinished(3000) && p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
    if (!done)
        p.kill();
    if (ok)
        *ok = done;
    return done ? QString::fromUtf8(p.readAllStandardOutput()).trimmed() : QString();
}

bool gnomeShortcutsAvailable()
{
    if (QStandardPaths::findExecutable(QStringLiteral("gsettings")).isEmpty())
        return false;
    const QString schemas = gsettings({QStringLiteral("list-schemas")});
    return schemas.split(QLatin1Char('\n')).contains(kMediaKeys);
}

// GVariant string literal: 'text' with \ and ' escaped.
QString gvString(const QString &s)
{
    QString e = s;
    e.replace(QLatin1Char('\\'), QStringLiteral("\\\\")).replace(QLatin1Char('\''), QStringLiteral("\\'"));
    return QLatin1Char('\'') + e + QLatin1Char('\'');
}

// Shell-quoted for the custom shortcut command (gsd splits it like a shell).
QString shellQuote(const QString &s)
{
    if (!s.contains(QRegularExpression(QStringLiteral("[^A-Za-z0-9_./+-]"))))
        return s;
    QString e = s;
    e.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QLatin1Char('\'') + e + QLatin1Char('\'');
}

// X keysym name for a Qt key (Qt key codes equal Latin-1 keysyms in 0x20..0xff).
QString keysymName(int key)
{
    static const QHash<int, QString> names = {
        {Qt::Key_Space, QStringLiteral("space")},       {Qt::Key_Exclam, QStringLiteral("exclam")},
        {Qt::Key_QuoteDbl, QStringLiteral("quotedbl")}, {Qt::Key_NumberSign, QStringLiteral("numbersign")},
        {Qt::Key_Dollar, QStringLiteral("dollar")},     {Qt::Key_Percent, QStringLiteral("percent")},
        {Qt::Key_Ampersand, QStringLiteral("ampersand")}, {Qt::Key_Apostrophe, QStringLiteral("apostrophe")},
        {Qt::Key_ParenLeft, QStringLiteral("parenleft")}, {Qt::Key_ParenRight, QStringLiteral("parenright")},
        {Qt::Key_Asterisk, QStringLiteral("asterisk")}, {Qt::Key_Plus, QStringLiteral("plus")},
        {Qt::Key_Comma, QStringLiteral("comma")},       {Qt::Key_Minus, QStringLiteral("minus")},
        {Qt::Key_Period, QStringLiteral("period")},     {Qt::Key_Slash, QStringLiteral("slash")},
        {Qt::Key_Colon, QStringLiteral("colon")},       {Qt::Key_Semicolon, QStringLiteral("semicolon")},
        {Qt::Key_Less, QStringLiteral("less")},         {Qt::Key_Equal, QStringLiteral("equal")},
        {Qt::Key_Greater, QStringLiteral("greater")},   {Qt::Key_Question, QStringLiteral("question")},
        {Qt::Key_At, QStringLiteral("at")},             {Qt::Key_BracketLeft, QStringLiteral("bracketleft")},
        {Qt::Key_Backslash, QStringLiteral("backslash")}, {Qt::Key_BracketRight, QStringLiteral("bracketright")},
        {Qt::Key_AsciiCircum, QStringLiteral("asciicircum")}, {Qt::Key_Underscore, QStringLiteral("underscore")},
        {Qt::Key_QuoteLeft, QStringLiteral("grave")},   {Qt::Key_BraceLeft, QStringLiteral("braceleft")},
        {Qt::Key_Bar, QStringLiteral("bar")},           {Qt::Key_BraceRight, QStringLiteral("braceright")},
        {Qt::Key_AsciiTilde, QStringLiteral("asciitilde")}, {Qt::Key_twosuperior, QStringLiteral("twosuperior")},
        {Qt::Key_sterling, QStringLiteral("sterling")}, {Qt::Key_section, QStringLiteral("section")},
        {Qt::Key_degree, QStringLiteral("degree")},     {0xb5 /* µ, Qt::Key_micro since 6.6 */, QStringLiteral("mu")},
        {Qt::Key_diaeresis, QStringLiteral("diaeresis")},
        {Qt::Key_Agrave, QStringLiteral("agrave")},     {Qt::Key_Ccedilla, QStringLiteral("ccedilla")},
        {Qt::Key_Egrave, QStringLiteral("egrave")},     {Qt::Key_Eacute, QStringLiteral("eacute")},
        {Qt::Key_Ugrave, QStringLiteral("ugrave")},
        {Qt::Key_Escape, QStringLiteral("Escape")},     {Qt::Key_Tab, QStringLiteral("Tab")},
        {Qt::Key_Backspace, QStringLiteral("BackSpace")}, {Qt::Key_Return, QStringLiteral("Return")},
        {Qt::Key_Enter, QStringLiteral("KP_Enter")},    {Qt::Key_Insert, QStringLiteral("Insert")},
        {Qt::Key_Delete, QStringLiteral("Delete")},     {Qt::Key_Pause, QStringLiteral("Pause")},
        {Qt::Key_Print, QStringLiteral("Print")},       {Qt::Key_Home, QStringLiteral("Home")},
        {Qt::Key_End, QStringLiteral("End")},           {Qt::Key_Left, QStringLiteral("Left")},
        {Qt::Key_Up, QStringLiteral("Up")},             {Qt::Key_Right, QStringLiteral("Right")},
        {Qt::Key_Down, QStringLiteral("Down")},         {Qt::Key_PageUp, QStringLiteral("Page_Up")},
        {Qt::Key_PageDown, QStringLiteral("Page_Down")},
    };
    if (const auto it = names.constFind(key); it != names.constEnd())
        return *it;
    if (key >= Qt::Key_A && key <= Qt::Key_Z)
        return QString(QChar(key)).toLower();
    if (key >= Qt::Key_0 && key <= Qt::Key_9)
        return QString(QChar(key));
    if (key >= Qt::Key_F1 && key <= Qt::Key_F35)
        return QStringLiteral("F%1").arg(key - Qt::Key_F1 + 1);
    return {};
}

// "Ctrl+Shift+%" -> "<Control><Shift>percent" (GTK/mutter accelerator syntax).
QString toGnomeAccelerator(const QKeySequence &sequence)
{
    if (sequence.isEmpty())
        return {};
    const QKeyCombination combo = sequence[0];
    const QString name = keysymName(combo.key());
    if (name.isEmpty())
        return {};
    const Qt::KeyboardModifiers mods = combo.keyboardModifiers();
    QString accel;
    if (mods & Qt::ControlModifier)
        accel += QStringLiteral("<Control>");
    if (mods & Qt::AltModifier)
        accel += QStringLiteral("<Alt>");
    if (mods & Qt::ShiftModifier)
        accel += QStringLiteral("<Shift>");
    if (mods & Qt::MetaModifier)
        accel += QStringLiteral("<Super>");
    return accel + name;
}

} // namespace

struct HotkeyManager::Impl {};

HotkeyManager::HotkeyManager(QObject *parent) : QObject(parent), d(new Impl) {}
HotkeyManager::~HotkeyManager() = default;

bool HotkeyManager::setHotkey(const QKeySequence &sequence)
{
    if (!gnomeShortcutsAvailable()) {
        qWarning("Dittux: global hotkeys are only supported on GNOME. "
                 "Bind \"dittux --show\" to a shortcut in your desktop environment's keyboard settings.");
        return false;
    }
    const QString accel = toGnomeAccelerator(sequence);
    if (accel.isEmpty()) {
        qWarning("Dittux: unsupported hotkey %s", qPrintable(sequence.toString(QKeySequence::PortableText)));
        return false;
    }

    // Add our entry to the list of custom shortcuts (keeping the user's own).
    const QString listOut = gsettings({QStringLiteral("get"), kMediaKeys, QStringLiteral("custom-keybindings")});
    QStringList paths;
    static const QRegularExpression quoted(QStringLiteral("'([^']*)'"));
    for (auto it = quoted.globalMatch(listOut); it.hasNext();)
        paths << it.next().captured(1);
    bool ok = true;
    if (!paths.contains(kCustomPath)) {
        paths << kCustomPath;
        QStringList items;
        for (const QString &p : paths)
            items << gvString(p);
        gsettings({QStringLiteral("set"), kMediaKeys, QStringLiteral("custom-keybindings"),
                   QLatin1Char('[') + items.join(QStringLiteral(", ")) + QLatin1Char(']')},
                  &ok);
        if (!ok)
            return false;
    }

    const QString schema = kMediaKeys + QStringLiteral(".custom-keybinding:") + kCustomPath;
    const QString command = shellQuote(Autostart::launcherPath()) + QStringLiteral(" --show");
    const QList<QPair<QString, QString>> values = {
        {QStringLiteral("name"), QStringLiteral("Dittux")},
        {QStringLiteral("command"), command},
        {QStringLiteral("binding"), accel},
    };
    for (const auto &[key, value] : values) {
        if (gsettings({QStringLiteral("get"), schema, key}) == gvString(value))
            continue;
        gsettings({QStringLiteral("set"), schema, key, gvString(value)}, &ok);
        if (!ok)
            return false;
    }
    return true;
}

void removeGlobalHotkey()
{
    if (!gnomeShortcutsAvailable())
        return;
    const QString listOut = gsettings({QStringLiteral("get"), kMediaKeys, QStringLiteral("custom-keybindings")});
    QStringList items;
    bool found = false;
    static const QRegularExpression quoted(QStringLiteral("'([^']*)'"));
    for (auto it = quoted.globalMatch(listOut); it.hasNext();) {
        const QString path = it.next().captured(1);
        if (path == kCustomPath)
            found = true;
        else
            items << gvString(path);
    }
    if (found)
        gsettings({QStringLiteral("set"), kMediaKeys, QStringLiteral("custom-keybindings"),
                   QLatin1Char('[') + items.join(QStringLiteral(", ")) + QLatin1Char(']')});
    gsettings({QStringLiteral("reset-recursively"), kMediaKeys + QStringLiteral(".custom-keybinding:") + kCustomPath});
}

// ------------------------------------------------------------ free functions

void writeClipboard(const QList<ClipFormat> &formats)
{
    QGuiApplication::clipboard()->setMimeData(ClipFormats::toMimeData(formats));
}

void rememberFrontApp() {}
void pasteToPreviousApp() {} // the clip is on the clipboard: the user presses Ctrl+V
void activateSelf() {}
void prepareFloatingWindow(QWidget *) {}
bool accessibilityTrusted(bool) { return true; }
void startOutsideClickMonitor(std::function<void()>) {}
void stopOutsideClickMonitor() {}
