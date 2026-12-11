#include "MacKeys.h"

#import <ApplicationServices/ApplicationServices.h>
#import <Carbon/Carbon.h>

namespace {

struct CharCode { char ch; int code; };
// ANSI fallbacks when the layout lookup fails.
const CharCode kAnsi[] = {
    {'a', kVK_ANSI_A}, {'b', kVK_ANSI_B}, {'c', kVK_ANSI_C}, {'d', kVK_ANSI_D}, {'e', kVK_ANSI_E},
    {'f', kVK_ANSI_F}, {'g', kVK_ANSI_G}, {'h', kVK_ANSI_H}, {'i', kVK_ANSI_I}, {'j', kVK_ANSI_J},
    {'k', kVK_ANSI_K}, {'l', kVK_ANSI_L}, {'m', kVK_ANSI_M}, {'n', kVK_ANSI_N}, {'o', kVK_ANSI_O},
    {'p', kVK_ANSI_P}, {'q', kVK_ANSI_Q}, {'r', kVK_ANSI_R}, {'s', kVK_ANSI_S}, {'t', kVK_ANSI_T},
    {'u', kVK_ANSI_U}, {'v', kVK_ANSI_V}, {'w', kVK_ANSI_W}, {'x', kVK_ANSI_X}, {'y', kVK_ANSI_Y},
    {'z', kVK_ANSI_Z},
    {'0', kVK_ANSI_0}, {'1', kVK_ANSI_1}, {'2', kVK_ANSI_2}, {'3', kVK_ANSI_3}, {'4', kVK_ANSI_4},
    {'5', kVK_ANSI_5}, {'6', kVK_ANSI_6}, {'7', kVK_ANSI_7}, {'8', kVK_ANSI_8}, {'9', kVK_ANSI_9},
    {'`', kVK_ANSI_Grave}, {'-', kVK_ANSI_Minus}, {'=', kVK_ANSI_Equal},
    {'[', kVK_ANSI_LeftBracket}, {']', kVK_ANSI_RightBracket}, {'\\', kVK_ANSI_Backslash},
    {';', kVK_ANSI_Semicolon}, {'\'', kVK_ANSI_Quote}, {',', kVK_ANSI_Comma},
    {'.', kVK_ANSI_Period}, {'/', kVK_ANSI_Slash},
};

int searchLayout(TISInputSourceRef source, QChar wanted)
{
    if (!source)
        return -1;
    CFDataRef layoutData = static_cast<CFDataRef>(TISGetInputSourceProperty(source, kTISPropertyUnicodeKeyLayoutData));
    if (!layoutData)
        return -1;
    const auto *layout = reinterpret_cast<const UCKeyboardLayout *>(CFDataGetBytePtr(layoutData));
    const UInt32 kbdType = CGEventSourceGetKeyboardType(nullptr);
    for (UInt16 code = 0; code < 128; ++code) {
        UInt32 deadKeys = 0;
        UniCharCount length = 0;
        UniChar chars[4] = {0, 0, 0, 0};
        const OSStatus st = UCKeyTranslate(layout, code, kUCKeyActionDisplay, 0, kbdType,
                                           kUCKeyTranslateNoDeadKeysMask, &deadKeys, 4, &length, chars);
        if (st == noErr && length == 1 && QChar(chars[0]).toLower() == wanted)
            return code;
    }
    return -1;
}

} // namespace

int macKeycodeForChar(QChar c)
{
    c = c.toLower();
    int code = -1;
    if (TISInputSourceRef current = TISCopyCurrentKeyboardLayoutInputSource()) {
        code = searchLayout(current, c);
        CFRelease(current);
    }
    if (code < 0) {
        if (TISInputSourceRef ascii = TISCopyCurrentASCIICapableKeyboardLayoutInputSource()) {
            code = searchLayout(ascii, c);
            CFRelease(ascii);
        }
    }
    if (code >= 0)
        return code;
    for (const CharCode &e : kAnsi)
        if (QChar(e.ch) == c)
            return e.code;
    return -1;
}

int macKeycodeForQtKey(int key)
{
    switch (key) {
    case Qt::Key_F1: return kVK_F1;
    case Qt::Key_F2: return kVK_F2;
    case Qt::Key_F3: return kVK_F3;
    case Qt::Key_F4: return kVK_F4;
    case Qt::Key_F5: return kVK_F5;
    case Qt::Key_F6: return kVK_F6;
    case Qt::Key_F7: return kVK_F7;
    case Qt::Key_F8: return kVK_F8;
    case Qt::Key_F9: return kVK_F9;
    case Qt::Key_F10: return kVK_F10;
    case Qt::Key_F11: return kVK_F11;
    case Qt::Key_F12: return kVK_F12;
    case Qt::Key_Space: return kVK_Space;
    case Qt::Key_Return:
    case Qt::Key_Enter: return kVK_Return;
    case Qt::Key_Tab: return kVK_Tab;
    case Qt::Key_Escape: return kVK_Escape;
    case Qt::Key_Backspace: return kVK_Delete;
    case Qt::Key_Delete: return kVK_ForwardDelete;
    case Qt::Key_Left: return kVK_LeftArrow;
    case Qt::Key_Right: return kVK_RightArrow;
    case Qt::Key_Up: return kVK_UpArrow;
    case Qt::Key_Down: return kVK_DownArrow;
    case Qt::Key_Home: return kVK_Home;
    case Qt::Key_End: return kVK_End;
    case Qt::Key_PageUp: return kVK_PageUp;
    case Qt::Key_PageDown: return kVK_PageDown;
    default: break;
    }
    if (key >= 0x20 && key <= 0x7E)
        return macKeycodeForChar(QChar(static_cast<char16_t>(key)));
    return -1;
}
