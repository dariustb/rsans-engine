#ifndef INCLUDED_RSANS_EVENTS
#define INCLUDED_RSANS_EVENTS

#include <rsans_data.h>

#include <mutex>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

// Reports a command's progress and results for --json: one JSON object per
// line, flushed straight away so another program can follow along. Every
// object has an "event" field. See "Machine-readable output" in the readme.
//
// Given a null stream, every call does nothing, so commands can report the
// same way whether or not --json was passed.
class EventReporter {
  public:
    using StepChecks = std::vector<std::pair<std::string, std::vector<ValidationError>>>;

    explicit EventReporter(std::ostream* out) : d_out(out) {}

    void stage(const std::string& step, const std::string& stage);
    void progress(const std::string& step, double fraction);  // 0.0 to 1.0
    void log(const std::string& step, const std::string& level, const std::string& message);
    // A step finished. output is the file it wrote, or "" if it wrote none.
    void done(const std::string& step, const std::string& output = "");
    // The command failed. errors lists each setting's problem if that was why.
    void error(const std::string& message, const std::vector<ValidationError>& errors = {});
    void cancelled();
    // What each step still needs, from the validate command
    void validation(const StepChecks& steps);

  private:
    std::ostream* d_out;
    std::mutex d_mutex;
};

#endif
