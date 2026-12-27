#include "CapsLock.h"
#include "midi/ComputerKeys.h"

#if JUCE_WINDOWS
 #include <windows.h>
#elif JUCE_MAC
 #include <CoreGraphics/CoreGraphics.h>
#elif JUCE_LINUX || JUCE_BSD
 #include <dlfcn.h>

// The lock as the X server holds it, which is what decides the letters typed. libX11 is opened
// at run time, as JUCE and WindowOwner.cpp open it, so NME does not link against it.
namespace
{
    struct X11Lock
    {
        using OpenDisplay = void* (*) (const char*);
        using RootWindow  = unsigned long (*) (void*);
        using QueryPointer = int (*) (void*, unsigned long, unsigned long*, unsigned long*,
                                      int*, int*, int*, int*, unsigned int*);
        void* display = nullptr;
        RootWindow rootWindow = nullptr;
        QueryPointer queryPointer = nullptr;

        X11Lock()
        {
            void* lib = dlopen ("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
            if (lib == nullptr)
                return;
            auto open = reinterpret_cast<OpenDisplay> (dlsym (lib, "XOpenDisplay"));
            rootWindow = reinterpret_cast<RootWindow> (dlsym (lib, "XDefaultRootWindow"));
            queryPointer = reinterpret_cast<QueryPointer> (dlsym (lib, "XQueryPointer"));
            if (open != nullptr && rootWindow != nullptr && queryPointer != nullptr)
                display = open (nullptr);
        }

        // -1: no X server to ask
        int state()
        {
            if (display == nullptr)
                return -1;
            unsigned long root = 0, child = 0;
            int rx = 0, ry = 0, wx = 0, wy = 0;
            unsigned int mask = 0;
            queryPointer (display, rootWindow (display), &root, &child, &rx, &ry, &wx, &wy, &mask);
            constexpr unsigned int lockMask = 1u << 1;   // X.h LockMask
            return (mask & lockMask) != 0 ? 1 : 0;
        }
    };
}
#endif

bool CapsLock::isOn()
{
   #if JUCE_WINDOWS
    return (GetKeyState(VK_CAPITAL) & 1) != 0;
   #elif JUCE_MAC
    return (CGEventSourceFlagsState(kCGEventSourceStateCombinedSessionState)
            & kCGEventFlagMaskAlphaShift) != 0;
   #elif JUCE_LINUX || JUCE_BSD
    // The X server first: a virtual or remote session has the lock there and no LED for it.
    static X11Lock x11;
    if (const int state = x11.state(); state >= 0)
        return state == 1;

    // No X server: one LED per keyboard (input2::capslock, input8::capslock…); the lock is
    // shared, so any of them lit means it is on.
    for (const auto& entry : juce::RangedDirectoryIterator(juce::File("/sys/class/leds"),
                                                          false, "*capslock",
                                                          juce::File::findDirectories))
    {
        auto brightness = entry.getFile().getChildFile("brightness");
        if (brightness.loadFileAsString().trim().getIntValue() > 0)
            return true;
    }
    return false;
   #else
    return false;
   #endif
}

bool CapsLock::silences(const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    return ComputerKeys::silencesShortcut(key.getKeyCode(), mods.isShiftDown(),
                                          mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown())
        && isOn();
}
