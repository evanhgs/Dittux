#include "platform/Platform.h"
#include "MacKeys.h"

#import <Carbon/Carbon.h>

namespace {
HotkeyManager *gActive = nullptr;

OSStatus hotkeyHandler(EventHandlerCallRef, EventRef event, void *)
{
    EventHotKeyID id;
    if (GetEventParameter(event, kEventParamDirectObject, typeEventHotKeyID, nullptr, sizeof(id), nullptr, &id) == noErr
        && id.signature == 'Dtux' && gActive) {
        QMetaObject::invokeMethod(gActive, &HotkeyManager::activated, Qt::QueuedConnection);
    }
    return noErr;
}

UInt32 carbonModifiers(Qt::KeyboardModifiers m)
{
    // Qt on macOS swaps Control and Command.
    UInt32 r = 0;
    if (m & Qt::ControlModifier) r |= cmdKey;
    if (m & Qt::MetaModifier) r |= controlKey;
    if (m & Qt::AltModifier) r |= optionKey;
    if (m & Qt::ShiftModifier) r |= shiftKey;
    return r;
}
} // namespace

struct HotkeyManager::Impl
{
    EventHotKeyRef ref = nullptr;
    EventHandlerRef handler = nullptr;
};

HotkeyManager::HotkeyManager(QObject *parent) : QObject(parent), d(new Impl)
{
    gActive = this;
    const EventTypeSpec spec = {kEventClassKeyboard, kEventHotKeyPressed};
    InstallApplicationEventHandler(&hotkeyHandler, 1, &spec, nullptr, &d->handler);
}

HotkeyManager::~HotkeyManager()
{
    if (d->ref)
        UnregisterEventHotKey(d->ref);
    if (d->handler)
        RemoveEventHandler(d->handler);
    if (gActive == this)
        gActive = nullptr;
}

bool HotkeyManager::setHotkey(const QKeySequence &sequence)
{
    EventHotKeyRef previous = d->ref;
    d->ref = nullptr;

    if (sequence.isEmpty() || sequence.count() < 1) {
        if (previous)
            UnregisterEventHotKey(previous);
        return false;
    }
    const QKeyCombination kc = sequence[0];
    const int keycode = macKeycodeForQtKey(kc.key());
    if (keycode < 0) {
        d->ref = previous;
        return false;
    }
    if (previous)
        UnregisterEventHotKey(previous);

    const EventHotKeyID id = {'Dtux', 1};
    EventHotKeyRef ref = nullptr;
    const OSStatus st = RegisterEventHotKey(static_cast<UInt32>(keycode), carbonModifiers(kc.keyboardModifiers()),
                                            id, GetApplicationEventTarget(), 0, &ref);
    if (st != noErr) {
        qWarning("Dittux: RegisterEventHotKey failed (%d) for %s", static_cast<int>(st),
                 qPrintable(sequence.toString()));
        return false;
    }
    d->ref = ref;
    return true;
}
