// Resto Raider - settings, validation, persistence, and the tick engine.
#pragma once
#include <charconv>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <system_error>

#include "rr_core.h"
#include "rr_smooth.h"

namespace rr {

constexpr int kConfigVersion = 2;   // v2: smoothing/region settings replaced the old 'smoothing' key

// Every value here is a documented, tunable parameter. Profile endpoints are derived from the user's
// reference screenshots (see docs/CALIBRATION.md):
//   Normal  = gamma 1.00 / contrast 1.00 / vibrance 50   -> used outdoors  (minimum)
//   Brighter= gamma 2.00 / contrast 1.10 / vibrance 70   -> used in the Metro (maximum)
struct Settings {
    bool enabled = false;               // user's master switch; still needs PioneerGame.exe running
    int intervalMs = 1000;              // sampling interval (documented default 1000 ms)
    int weights[kRegionCount] = {1, 1, 2, 1, 1};  // TL, TR, Center, BL, BR (documented defaults)
    Profile dark{2.00, 1.10, 70.0};     // scene measured dark  -> gamma max, vibrance max
    Profile bright{1.00, 1.00, 50.0};   // scene measured bright -> gamma min, vibrance min
    int calDark = 10;                   // 0-255 measured value that maps to 0 %. Metro frames read 4-9.
    int calBright = 180;                // 0-255 measured value that maps to 100 %. NOT yet calibrated (no outdoor reference)
    int lowRegionYPercent = 62;         // height of the two lower sampling zones (HUD-safe)
    double riseSec = 3.0;               // smoothing: time constant when the scene gets brighter
    double fallSec = 1.5;               // smoothing: time constant when the scene gets darker
    double maxRatePerSec = 20.0;        // smoothing: max percent change per second
    bool startWithWindows = false;      // off by default
    bool backgroundMode = true;         // kept for file compatibility; closing always goes to the tray
};

constexpr double kGammaMin = 0.5, kGammaMax = 3.0;
constexpr double kContrastMin = 0.5, kContrastMax = 1.5;
constexpr double kVibMin = 0.0, kVibMax = 100.0;

inline double sane(double v, double lo, double hi, double dflt) {
    if (!std::isfinite(v)) return dflt;
    return std::clamp(v, lo, hi);
}

// Clamp every field into its valid range. Returns true if anything was changed.
inline bool sanitize(Settings& s) {
    const Settings before = s;
    const Settings d;
    s.intervalMs = std::clamp(s.intervalMs, kMinIntervalMs, kMaxIntervalMs);
    for (int i = 0; i < kRegionCount; ++i) s.weights[i] = std::clamp(s.weights[i], 0, kMaxWeight);
    auto fix = [](Profile& p, const Profile& dp) {
        p.gamma = sane(p.gamma, kGammaMin, kGammaMax, dp.gamma);
        p.contrast = sane(p.contrast, kContrastMin, kContrastMax, dp.contrast);
        p.vibrance = sane(p.vibrance, kVibMin, kVibMax, dp.vibrance);
    };
    fix(s.dark, d.dark);
    fix(s.bright, d.bright);
    s.calDark = std::clamp(s.calDark, 0, 255);
    s.calBright = std::clamp(s.calBright, 0, 255);
    if (s.calBright - s.calDark < 10) { s.calDark = d.calDark; s.calBright = d.calBright; }
    s.lowRegionYPercent = std::clamp(s.lowRegionYPercent, 40, 80);
    s.riseSec = sane(s.riseSec, 0.1, 30.0, d.riseSec);
    s.fallSec = sane(s.fallSec, 0.1, 30.0, d.fallSec);
    s.maxRatePerSec = sane(s.maxRatePerSec, 1.0, 100.0, d.maxRatePerSec);
    return !(before.intervalMs == s.intervalMs && before.calDark == s.calDark &&
             before.calBright == s.calBright && before.lowRegionYPercent == s.lowRegionYPercent &&
             before.riseSec == s.riseSec && before.fallSec == s.fallSec &&
             before.maxRatePerSec == s.maxRatePerSec && before.dark.gamma == s.dark.gamma &&
             before.dark.contrast == s.dark.contrast && before.dark.vibrance == s.dark.vibrance &&
             before.bright.gamma == s.bright.gamma && before.bright.contrast == s.bright.contrast &&
             before.bright.vibrance == s.bright.vibrance &&
             std::equal(before.weights, before.weights + kRegionCount, s.weights));
}

// ---- Persistence -----------------------------------------------------------
enum class LoadStatus { Ok, Missing, Repaired, Corrupt, NewerVersion };

inline std::string serialize(const Settings& s) {
    std::ostringstream o;
    o.imbue(std::locale::classic());
    o << "# Resto Raider settings\n"
      << "version=" << kConfigVersion << "\n"
      << "enabled=" << s.enabled << "\n"
      << "interval_ms=" << s.intervalMs << "\n"
      << "weight_tl=" << s.weights[TopLeft] << "\nweight_tr=" << s.weights[TopRight]
      << "\nweight_center=" << s.weights[Center] << "\nweight_bl=" << s.weights[BottomLeft]
      << "\nweight_br=" << s.weights[BottomRight] << "\n"
      << "dark_gamma=" << s.dark.gamma << "\ndark_contrast=" << s.dark.contrast
      << "\ndark_vibrance=" << s.dark.vibrance << "\n"
      << "bright_gamma=" << s.bright.gamma << "\nbright_contrast=" << s.bright.contrast
      << "\nbright_vibrance=" << s.bright.vibrance << "\n"
      << "cal_dark=" << s.calDark << "\ncal_bright=" << s.calBright << "\n"
      << "low_region_y=" << s.lowRegionYPercent << "\n"
      << "rise_sec=" << s.riseSec << "\nfall_sec=" << s.fallSec
      << "\nmax_rate=" << s.maxRatePerSec << "\n"
      << "start_with_windows=" << s.startWithWindows << "\n"
      << "background_mode=" << s.backgroundMode << "\n";
    return o.str();
}

inline bool parseInt(const std::string& v, int& out) {
    int x = 0;
    auto r = std::from_chars(v.data(), v.data() + v.size(), x);
    if (r.ec != std::errc() || r.ptr != v.data() + v.size()) return false;
    out = x;
    return true;
}
inline bool parseDouble(const std::string& v, double& out) {
    double x = 0;
    auto r = std::from_chars(v.data(), v.data() + v.size(), x);
    if (r.ec != std::errc() || r.ptr != v.data() + v.size() || !std::isfinite(x)) return false;
    out = x;
    return true;
}

// Parses settings text. `bad` counts values that were unparsable (defaults kept).
inline LoadStatus parseSettings(const std::string& text, Settings& s, int& bad) {
    bad = 0;
    s = Settings{};
    if (text.size() > 65536 || text.find('\0') != std::string::npos) return LoadStatus::Corrupt;
    std::map<std::string, std::string> kv;
    std::istringstream in(text);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const auto eq = line.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        kv[line.substr(0, eq)] = line.substr(eq + 1);
    }
    int ver = 0;
    if (!kv.count("version") || !parseInt(kv["version"], ver) || ver < 1) return LoadStatus::Corrupt;
    if (ver > kConfigVersion) return LoadStatus::NewerVersion;

    auto geti = [&](const char* k, int& dst) {
        auto it = kv.find(k);
        if (it == kv.end()) return;
        int x;
        if (parseInt(it->second, x)) dst = x; else ++bad;
    };
    auto getd = [&](const char* k, double& dst) {
        auto it = kv.find(k);
        if (it == kv.end()) return;
        double x;
        if (parseDouble(it->second, x)) dst = x; else ++bad;
    };
    auto getb = [&](const char* k, bool& dst) {
        int x = dst;
        geti(k, x);
        dst = x != 0;
    };
    getb("enabled", s.enabled);
    geti("interval_ms", s.intervalMs);
    geti("weight_tl", s.weights[TopLeft]);
    geti("weight_tr", s.weights[TopRight]);
    geti("weight_center", s.weights[Center]);
    geti("weight_bl", s.weights[BottomLeft]);
    geti("weight_br", s.weights[BottomRight]);
    getd("dark_gamma", s.dark.gamma);
    getd("dark_contrast", s.dark.contrast);
    getd("dark_vibrance", s.dark.vibrance);
    getd("bright_gamma", s.bright.gamma);
    getd("bright_contrast", s.bright.contrast);
    getd("bright_vibrance", s.bright.vibrance);
    geti("cal_dark", s.calDark);
    geti("cal_bright", s.calBright);
    geti("low_region_y", s.lowRegionYPercent);
    getd("rise_sec", s.riseSec);
    getd("fall_sec", s.fallSec);
    getd("max_rate", s.maxRatePerSec);
    getb("start_with_windows", s.startWithWindows);
    getb("background_mode", s.backgroundMode);
    const bool clamped = sanitize(s);
    return (bad > 0 || clamped) ? LoadStatus::Repaired : LoadStatus::Ok;
}

inline bool readFile(const std::filesystem::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

// Atomic save: write temp file, then rename over the target.
inline bool saveSettings(const std::filesystem::path& path, const Settings& s) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f << serialize(s);
        if (!f.good()) return false;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {  // Windows rename-over can fail on some filesystems; fall back
        std::filesystem::remove(path, ec);
        std::filesystem::rename(tmp, path, ec);
    }
    return !ec;
}

// Loads settings. Missing/corrupt/newer files yield defaults; corrupt or newer
// files are moved aside (never silently overwritten) so the user can inspect them.
inline LoadStatus loadSettings(const std::filesystem::path& path, Settings& s) {
    std::string text;
    if (!readFile(path, text)) { s = Settings{}; return LoadStatus::Missing; }
    int bad = 0;
    const LoadStatus st = parseSettings(text, s, bad);
    if (st == LoadStatus::Corrupt || st == LoadStatus::NewerVersion) {
        s = Settings{};
        auto aside = path;
        aside += (st == LoadStatus::Corrupt) ? ".corrupt" : ".newer";
        std::error_code ec;
        std::filesystem::remove(aside, ec);
        std::filesystem::rename(path, aside, ec);
    }
    return st;
}

// ---- Engine ----------------------------------------------------------------
struct TickResult {
    bool measured = false;     // false only if all weights are 0
    double rawPercent = 0;     // calibrated percent of this sample alone
    double brightness = 0;     // weighted 0-255 of this sample
    double percent = 0;        // smoothed 0-100 (what drives the output)
    Profile target{};          // values for the display (interpolated from the smoothed percent)
    bool applyNeeded = false;  // true only if target differs from the last value actually applied
    bool darkLeaning = true;   // for the "active profile" label (percent < 50)
};

class Engine {
public:
    explicit Engine(const Settings& s = Settings{}) : s_(s) { sanitize(s_); applyConfig(); }
    void setSettings(const Settings& s) { s_ = s; sanitize(s_); applyConfig(); reset(); }
    const Settings& settings() const { return s_; }
    // Forgets the smoothing state and the last applied values. Call when auto-brightness (re)starts,
    // when the game starts or stops, and after the display ramp was restored.
    void reset() { smoother_.reset(); hasApplied_ = false; }

    // dtSec: seconds since the previous sample (normally intervalMs / 1000).
    TickResult process(const int medians[kRegionCount], double dtSec) {
        TickResult r;
        if (!weightedBrightness(medians, s_.weights, r.brightness)) return r;
        r.measured = true;
        r.rawPercent = normalizePercent(r.brightness, s_.calDark, s_.calBright);
        r.percent = smoother_.update(r.rawPercent, dtSec);
        r.darkLeaning = r.percent < 50.0;
        r.target = interpolate(s_.dark, s_.bright, r.percent);
        r.applyNeeded = !hasApplied_ || profileChanged(r.target, lastApplied_, thr_);
        return r;
    }
    // Call only after the display backend accepted the values.
    void notifyApplied(const Profile& p) { lastApplied_ = p; hasApplied_ = true; }

private:
    void applyConfig() {
        smoother_.setConfig({s_.riseSec, s_.fallSec, s_.maxRatePerSec});
    }
    Settings s_;
    Thresholds thr_;
    SceneSmoother smoother_;
    Profile lastApplied_{};
    bool hasApplied_ = false;
};

}  // namespace rr
