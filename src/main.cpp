#include <rsans_args.h>
#include <rsans_ass.h>
#include <rsans_data.h>
#include <rsans_events.h>
#include <rsans_export.h>
#include <rsans_io.h>
#include <rsans_rhyme.h>
#include <rsans_signals.h>
#include <rsans_task.h>
#include <rsans_tui.h>
#include <rsans_whisper.h>

#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

// Exit code when a step stopped because it was asked to (see CancelOnSignals)
constexpr int exitCancelled = 130;

// A step's checks found problems with the project's settings
class NotReadyError : public std::runtime_error {
  private:
    std::vector<ValidationError> d_errors;

  public:
    NotReadyError(const std::string& message, std::vector<ValidationError> errors)
    : std::runtime_error(message)
    , d_errors(std::move(errors)) {}

    const std::vector<ValidationError>& errors() const { return d_errors; }
};

// Throws with every problem listed if a step's checks found any
void requireReady(const std::vector<ValidationError>& errors, const std::string& step) {
    if (errors.empty()) {
        return;
    }
    std::string message = "Project is not ready to " + step + ":";
    for (const ValidationError& error : errors) {
        message += "\n  " + error.field + ": " + error.message;
    }
    throw NotReadyError(message, errors);
}

// What the steps need from the command being run
struct CommandContext {
    const std::string& ffmpegPath;
    EventReporter& report;
    const CancelFlag& cancel;
};

std::string logLevelName(WhisperLogLevel level) {
    switch (level) {
    case WhisperLogLevel::Debug: return "debug";
    case WhisperLogLevel::Warn:  return "warn";
    case WhisperLogLevel::Error: return "error";
    case WhisperLogLevel::Info:  break;
    }
    return "info";
}

ProjectData runAnalyze(const ProjectData& data, const CommandContext& context) {
    EventReporter& report = context.report;
    ProjectData result = tokenizeAudio(
        data,
        context.ffmpegPath,
        [&report](WhisperLogLevel level, const std::string& line) {
            if (level != WhisperLogLevel::Debug) {
                report.log("analyze", logLevelName(level), line);
            }
        },
        [&report](double fraction) { report.progress("analyze", fraction); },
        &context.cancel,
        [&report](const std::string& stage) { report.stage("analyze", stage); });
    throwIfCancelled(&context.cancel, "Analyze cancelled");
    return result;
}

ProjectData runRhyme(const ProjectData& data, const CommandContext& context) {
    context.report.stage("rhyme", "detecting-rhymes");
    ProjectData result = detectRhymes(data);
    throwIfCancelled(&context.cancel, "Rhyme detection cancelled");
    context.report.progress("rhyme", 1.0);
    return result;
}

int runExport(const ProjectData& data, const std::string& output, const CommandContext& context) {
    EventReporter& report = context.report;
    const int code = exportVideo(
        data,
        output,
        context.ffmpegPath,
        [&report](const std::string& line) { report.log("export", "info", line); },
        [&report](double fraction) { report.progress("export", fraction); },
        &context.cancel,
        [&report](const std::string& stage) { report.stage("export", stage); });
    report.done("export", output);
    return code;
}

// Lists what each step still needs. Not being ready isn't a failure: the exit
// code says only whether the project could be read and checked.
int runValidate(const Args& args, EventReporter& report) {
    const ProjectData data(readFile(args.validate.input));
    const EventReporter::StepChecks steps = {
        {"analyze", data.validateForAnalyze()},
        {"rhyme", data.validateForRhyme()},
        {"export", data.validateForExport()},
        {"full", data.validateForFull()},
    };
    report.validation(steps);
    if (!args.json) {
        for (const auto& [step, errors] : steps) {
            std::cout << step << ": " << (errors.empty() ? "ready" : "not ready") << "\n";
            for (const ValidationError& error : errors) {
                std::cout << "  " << error.field << ": " << error.message << "\n";
            }
        }
    }
    return 0;
}

int runCommand(const Args& args, const CommandContext& context) {
    switch (args.command) {
    case CommandType::Validate:
        return runValidate(args, context.report);
    case CommandType::Analyze: {
        const ProjectData data(readFile(args.analyze.input));
        requireReady(data.validateForAnalyze(), "analyze");
        const ProjectData result = runAnalyze(data, context);
        writeFile(args.analyze.output, result.toJson());
        context.report.done("analyze", args.analyze.output);
        return 0;
    }
    case CommandType::Rhyme: {
        const ProjectData data(readFile(args.rhyme.input));
        requireReady(data.validateForRhyme(), "detect rhymes");
        const ProjectData result = runRhyme(data, context);
        writeFile(args.rhyme.output, result.toJson());
        context.report.done("rhyme", args.rhyme.output);
        return 0;
    }
    case CommandType::Export: {
        const ProjectData data(readFile(args.exportOpt.input));
        requireReady(data.validateForExport(), "export");
        return runExport(data, args.exportOpt.output, context);
    }
    case CommandType::Full: {
        const ProjectData data(readFile(args.full.input));
        requireReady(data.validateForFull(), "run");
        const ProjectData analyzed = runAnalyze(data, context);
        context.report.done("analyze");
        const ProjectData rhymed = runRhyme(analyzed, context);
        context.report.done("rhyme");
        return runExport(rhymed, args.full.output, context);
    }
    default:
        throw std::runtime_error("No command selected");
    }
}

}

int main(int argc, char** argv) {
    // parseArgs ends the process itself if the command line is wrong
    const Args args = parseArgs(argc, argv);

    if (args.command == CommandType::Help) {
        std::cout << args.helpText;
        return 1;
    }

    EventReporter report(args.json ? &std::cout : nullptr);

    try {
        if (args.command == CommandType::Tui) {
            return runTui(args.ffmpegPath, args.ffmpegGiven);
        }

        const CancelOnSignals signals;
        const CommandContext context{args.ffmpegPath, report, signals.flag()};
        return runCommand(args, context);
    } catch (const CancelledError& e) {
        report.cancelled();
        if (!args.json) {
            std::cerr << e.what() << std::endl;
        }
        return exitCancelled;
    } catch (const NotReadyError& e) {
        report.error(e.what(), e.errors());
        if (!args.json) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
        return 1;
    } catch (const std::exception& e) {
        report.error(e.what());
        if (!args.json) {
            std::cerr << "Error: " << e.what() << std::endl;
        }
        return 1;
    }
}
