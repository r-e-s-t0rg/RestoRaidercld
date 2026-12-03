// Resto Raider - ARC Raiders process gate. Pure logic; the process enumeration itself is in win/main.cpp.
// Detection is by executable name only (no window titles, no game memory, no injection).
#pragma once
#include <cwctype>
#include <string>

namespace rr {

constexpr const wchar_t* kGameExeName = L"PioneerGame.exe";

// Case-insensitive exact match of the executable file name (not a substring: avoids false positives
// such as "PioneerGame.exe.bak" or "MyPioneerGame.exe").
inline bool isGameProcessName(const wchar_t* exeName) {
    if (!exeName) return false;
    const std::wstring want = kGameExeName;
    std::wstring got;
    for (const wchar_t* p = exeName; *p; ++p) got += static_cast<wchar_t>(std::towlower(*p));
    std::wstring w;
    for (wchar_t c : want) w += static_cast<wchar_t>(std::towlower(c));
    return got == w;
}

enum class GameEvent { None, Started, Stopped };

// Tracks whether the game is running. Auto-brightness may only be active while running() is true.
// Start is reported on the first poll that sees the game; stop on the first poll that does not
// (so exit reacts within one poll interval and a crash/restart is handled as stop+start).
class GameGate {
public:
    GameEvent update(bool gameSeen) {
        if (gameSeen == running_) return GameEvent::None;
        running_ = gameSeen;
        return running_ ? GameEvent::Started : GameEvent::Stopped;
    }
    bool running() const { return running_; }
private:
    bool running_ = false;
};

// Whether the engine should be sampling and writing the display right now.
inline bool autoBrightnessActive(bool userEnabled, bool gameRunning, bool backendOk) {
    return userEnabled && gameRunning && backendOk;
}

}  // namespace rr
