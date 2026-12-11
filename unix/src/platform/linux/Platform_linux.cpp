#include "platform/Platform.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QProcess>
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

bool useWayland()
{
    return !qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY")
        && !QStandardPaths::findExecutable(QStringLiteral("wl-paste")).isEmpty();
}

} // namespace

// ------------------------------------------------------------ ClipboardWatcher

struct ClipboardWatcher::Impl
{
    QProcess *process = nullptr;
    QByteArray buffer;
    bool paused = false;
    bool stopping = false;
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
    if (useWayland()) {
        if (d->process) {
            d->process->deleteLater();
            d->buffer.clear();
        }
        d->process = new QProcess(this);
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
        connect(d->process, &QProcess::finished, this, [this] {
            if (!d->stopping)
                QTimer::singleShot(2000, this, &ClipboardWatcher::start);
        });
        d->process->start(QStringLiteral("wl-paste"), {QStringLiteral("--watch"), QStringLiteral("echo")});
        return;
    }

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

struct HotkeyManager::Impl {};

HotkeyManager::HotkeyManager(QObject *parent) : QObject(parent), d(new Impl) {}
HotkeyManager::~HotkeyManager() = default;

bool HotkeyManager::setHotkey(const QKeySequence &)
{
    qWarning("Dittux: global hotkeys are not available under Wayland. "
             "Bind \"dittux --show\" to a shortcut in your desktop environment's keyboard settings.");
    return false;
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
