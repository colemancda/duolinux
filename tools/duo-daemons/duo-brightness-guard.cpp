// Backlight floor guard and PID-leased bottom-screen dim watchdog for the two-panel handheld.
// Deliberately touches only sysfs (never kscreen-doctor) so it never triggers KWin modesets.

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <optional>
#include <poll.h>
#include <string>
#include <sys/file.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

constexpr int kFloorPercent = 12;
constexpr int kPollActiveDimMs = 1000;
constexpr int kPollIdleMs = 3000;
const fs::path kBacklightRoot("/sys/class/backlight");
const char *kTop = "backlight";
const char *kBottom = "serial0-0";
const fs::path kBottomOffFlag("/run/duo-bottom-off");
const fs::path kBottomLevelFile("/run/duo-bottom-level");
const fs::path kBottomDimPidFile("/run/duo-bottom-dim.pid");
const char *kLockFile = "/run/duo-bottom-backlight.lock";

volatile std::sig_atomic_t gStop = 0;

void handleSignal(int) {
    gStop = 1;
}

class ScopedFileLock {
public:
    explicit ScopedFileLock(const char *path) {
        fd_ = ::open(path, O_CREAT | O_RDWR, 0644);
        if (fd_ >= 0) {
            while (::flock(fd_, LOCK_EX) < 0 && errno == EINTR) {}
        }
    }
    ~ScopedFileLock() {
        if (fd_ >= 0) {
            ::flock(fd_, LOCK_UN);
            ::close(fd_);
        }
    }

private:
    int fd_ = -1;
};

std::optional<int> readInt(const fs::path &path) {
    std::ifstream in(path);
    if (!in)
        return std::nullopt;
    std::string raw;
    if (!std::getline(in, raw))
        return std::nullopt;
    char *end = nullptr;
    long val = std::strtol(raw.c_str(), &end, 10);
    if (end == raw.c_str())
        return std::nullopt;
    return static_cast<int>(val);
}

bool isPidAlive(int pid) {
    if (pid <= 1)
        return false;
    return ::kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM;
}

int floorFor(int maximum) {
    return std::max(1, maximum * kFloorPercent / 100);
}

void clampFloor(const char *device) {
    const fs::path devDir = kBacklightRoot / device;
    auto maximum = readInt(devDir / "max_brightness");
    auto current = readInt(devDir / "brightness");
    if (!maximum || !current)
        return;
    int floorVal = floorFor(*maximum);
    if (*current < floorVal) {
        std::ofstream out(devDir / "brightness");
        if (out) {
            out << floorVal;
            out.flush();
            if (out) {
                std::printf("brightness-guard: %s %d -> %d\n", device, *current, floorVal);
                std::fflush(stdout);
            }
        }
    }
}

void checkStaleBottomDim() {
    std::error_code ec;
    if (!fs::exists(kBottomDimPidFile, ec))
        return;

    ScopedFileLock lock(kLockFile);
    if (!fs::exists(kBottomDimPidFile, ec))
        return;

    auto ownerPid = readInt(kBottomDimPidFile);
    if (ownerPid && isPidAlive(*ownerPid))
        return;

    // Owning app died/crashed/was SIGKILLed without calling undim -> recover immediately!
    fs::remove(kBottomDimPidFile, ec);
    if (fs::exists(kBottomOffFlag, ec))
        return;

    const fs::path botDir = kBacklightRoot / kBottom;
    auto botMax = readInt(botDir / "max_brightness");
    if (!botMax || *botMax <= 0)
        return;
    const int floorVal = floorFor(*botMax);
    auto saved = readInt(kBottomLevelFile);
    const int restoreVal = saved ? std::clamp(*saved, floorVal, *botMax) : *botMax;

    std::ofstream out(botDir / "brightness");
    if (out) {
        out << restoreVal;
        out.flush();
        if (out) {
            std::printf("brightness-guard: recovered stale bottom dim (dead pid=%d) -> %d\n",
                        ownerPid ? *ownerPid : -1, restoreVal);
            std::fflush(stdout);
        }
    }
}

// On cold boot, serial0-0 defaults to 255 (100% full blast, +0.80 W waste heat) even when
// the user dimmed the top DSI-1 panel (e.g. 18% / 47). Sync serial0-0 once on startup if
// no explicit user level (/run/duo-bottom-level) or off flag (/run/duo-bottom-off) exists.
void syncInitialBottomToTop() {
    std::error_code ec;
    if (fs::exists(kBottomOffFlag, ec) || fs::exists(kBottomLevelFile, ec))
        return;

    ScopedFileLock lock(kLockFile);
    if (fs::exists(kBottomOffFlag, ec) || fs::exists(kBottomLevelFile, ec))
        return;

    auto topCur = readInt(kBacklightRoot / kTop / "brightness");
    auto topMax = readInt(kBacklightRoot / kTop / "max_brightness");
    auto botCur = readInt(kBacklightRoot / kBottom / "brightness");
    auto botMax = readInt(kBacklightRoot / kBottom / "max_brightness");
    if (!topCur || !topMax || !botCur || !botMax || *topMax <= 0 || *botMax <= 0)
        return;
    if (*botCur < *botMax || *topCur >= *topMax)
        return;

    const int floorVal = floorFor(*botMax);
    const int scaled = static_cast<int>(
        std::lround(static_cast<double>(*topCur) * (*botMax) / (*topMax)));
    const int target = std::clamp(scaled, floorVal, *botMax);
    if (target == *botCur)
        return;

    std::ofstream out(kBacklightRoot / kBottom / "brightness");
    if (out) {
        out << target;
        out.flush();
        if (out) {
            std::printf("brightness-guard: initial sync %s %d -> %d (matching %s=%d)\n",
                        kBottom, *botCur, target, kTop, *topCur);
            std::fflush(stdout);
        }
    }
}

}  // namespace

int main() {
    struct sigaction sa{};
    sa.sa_handler = handleSignal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGTERM, &sa, nullptr);
    sigaction(SIGINT, &sa, nullptr);

    syncInitialBottomToTop();

    std::error_code ec;
    while (!gStop) {
        checkStaleBottomDim();
        clampFloor(kTop);
        if (!fs::exists(kBottomOffFlag, ec))
            clampFloor(kBottom);
        const int pollMs = fs::exists(kBottomDimPidFile, ec) ? kPollActiveDimMs : kPollIdleMs;
        ::poll(nullptr, 0, pollMs);
    }
    return 0;
}
