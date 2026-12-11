#include <rsans_signals.h>

#include <atomic>
#include <cstddef>

namespace {

// A signal handler may only use atomics that don't need a lock
static_assert(std::atomic<bool>::is_always_lock_free);
static_assert(std::atomic<CancelFlag*>::is_always_lock_free);

constexpr std::array<int, 4> handledSignals = {SIGTERM, SIGINT, SIGHUP, SIGPIPE};

std::atomic<CancelFlag*> activeFlag{nullptr};

void onSignal(int signalNumber) {
    CancelFlag* const flag = activeFlag.load();
    if (flag == nullptr) {
        return;
    }
    if (signalNumber != SIGPIPE && flag->isRequested()) {
        signal(signalNumber, SIG_DFL);
        raise(signalNumber);
        return;
    }
    flag->request();
}

} // namespace

CancelOnSignals::CancelOnSignals() {
    activeFlag.store(&d_flag);

    struct sigaction action{};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;  // So signals don't interrupt whisper's or ggml's system calls
    for (std::size_t i = 0; i < handledSignals.size(); ++i) {
        sigaction(handledSignals[i], &action, &d_previous[i]);
    }
}

CancelOnSignals::~CancelOnSignals() {
    for (std::size_t i = 0; i < handledSignals.size(); ++i) {
        sigaction(handledSignals[i], &d_previous[i], nullptr);
    }
    activeFlag.store(nullptr);
}
