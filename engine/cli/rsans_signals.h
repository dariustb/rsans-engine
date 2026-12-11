#ifndef INCLUDED_RSANS_SIGNALS
#define INCLUDED_RSANS_SIGNALS

#include <rsans_task.h>

#include <array>

#include <signal.h>

// While this exists, a request to terminate asks the running step to stop
// through flag(), so the step's own cleanup runs (stopping ffmpeg, deleting
// temporary files and partial videos).
//
// - SIGTERM, SIGINT and SIGHUP: the first asks the step to stop. A second one
//   ends the process at once, for a step that can't be interrupted (loading
//   a Whisper model).
// - SIGPIPE: whoever was reading our output has gone, so the step stops.
//   Later ones are ignored, so that reporting the cancellation can't kill us
//   before the cleanup is done.
//
// Only one can exist at a time. The previous handlers are restored when it's
// destroyed.
class CancelOnSignals {
  private:
    static constexpr int signalCount = 4;

    CancelFlag d_flag;
    std::array<struct sigaction, signalCount> d_previous{};

  public:
    CancelOnSignals();
    ~CancelOnSignals();
    CancelOnSignals(const CancelOnSignals&) = delete;
    CancelOnSignals& operator=(const CancelOnSignals&) = delete;
    CancelOnSignals(CancelOnSignals&&) = delete;
    CancelOnSignals& operator=(CancelOnSignals&&) = delete;

    const CancelFlag& flag() const { return d_flag; }
};

#endif
