#include <rsans_events.h>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {

json errorList(const std::vector<ValidationError>& errors) {
    json list = json::array();
    for (const ValidationError& error : errors) {
        list.push_back({{"field", error.field}, {"message", error.message}});
    }
    return list;
}

void writeLine(std::ostream& out, std::mutex& mutex, const json& event) {
    // Log lines can hold anything, so text that isn't valid UTF-8 is replaced
    // (with U+FFFD) rather than failing the step
    const std::string line = event.dump(-1, ' ', false, json::error_handler_t::replace);
    const std::lock_guard<std::mutex> lock(mutex);
    out << line << std::endl;
}

} // namespace

void EventReporter::stage(const std::string& step, const std::string& stage) {
    if (d_out != nullptr) {
        writeLine(*d_out, d_mutex, {{"event", "stage"}, {"step", step}, {"stage", stage}});
    }
}

void EventReporter::progress(const std::string& step, double fraction) {
    if (d_out != nullptr) {
        writeLine(*d_out, d_mutex, {{"event", "progress"}, {"step", step}, {"fraction", fraction}});
    }
}

void EventReporter::log(const std::string& step, const std::string& level, const std::string& message) {
    if (d_out != nullptr) {
        writeLine(*d_out, d_mutex,
                  {{"event", "log"}, {"step", step}, {"level", level}, {"message", message}});
    }
}

void EventReporter::done(const std::string& step, const std::string& output) {
    if (d_out != nullptr) {
        json event = {{"event", "done"}, {"step", step}};
        if (!output.empty()) {
            event["output"] = output;
        }
        writeLine(*d_out, d_mutex, event);
    }
}

void EventReporter::error(const std::string& message, const std::vector<ValidationError>& errors) {
    if (d_out != nullptr) {
        writeLine(*d_out, d_mutex,
                  {{"event", "error"}, {"message", message}, {"errors", errorList(errors)}});
    }
}

void EventReporter::cancelled() {
    if (d_out != nullptr) {
        writeLine(*d_out, d_mutex, {{"event", "cancelled"}});
    }
}

void EventReporter::validation(const StepChecks& steps) {
    if (d_out != nullptr) {
        json stepsJson = json::object();
        for (const auto& [step, errors] : steps) {
            stepsJson[step] = {{"ready", errors.empty()}, {"errors", errorList(errors)}};
        }
        writeLine(*d_out, d_mutex, {{"event", "validation"}, {"steps", stepsJson}});
    }
}
