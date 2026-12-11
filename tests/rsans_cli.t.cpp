// Tests of the command line program itself: its --json events, its exit codes,
// and how it stops when signalled. They run the real binary. Rendering uses a
// stand-in for ffmpeg, so a step can be caught partway through every time.

#include <rsans_args.h>
#include <rsans_data.h>
#include <rsans_events.h>
#include <rsans_io.h>
#include <rsans_signals.h>
#include <rsans_test_utils.h>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

constexpr int exitCancelled = 130;
const char* const testFont = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";

// The program running in its own process group, as a GUI would start it
class RunningCli {
  private:
    pid_t d_pid = -1;
    int d_stdout = -1;
    std::string d_buffer;

    // Reads more output, waiting up to timeoutMs. False at the end of output or on timeout.
    bool readMore(int timeoutMs) {
        pollfd pfd{d_stdout, POLLIN, 0};
        if (poll(&pfd, 1, timeoutMs) <= 0) {
            return false;
        }
        char chunk[4096];
        const ssize_t count = read(d_stdout, chunk, sizeof(chunk));
        if (count <= 0) {
            return false;
        }
        d_buffer.append(chunk, static_cast<std::size_t>(count));
        return true;
    }

  public:
    explicit RunningCli(const std::vector<std::string>& arguments) {
        std::vector<std::string> args = {RSANS_BINARY};
        args.insert(args.end(), arguments.begin(), arguments.end());
        std::vector<char*> argv;
        for (std::string& arg : args) {
            argv.push_back(arg.data());
        }
        argv.push_back(nullptr);

        int fds[2];
        EXPECT_EQ(pipe(fds), 0);

        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
        posix_spawn_file_actions_addclose(&actions, fds[0]);
        posix_spawn_file_actions_addclose(&actions, fds[1]);
        posix_spawnattr_t attributes;
        posix_spawnattr_init(&attributes);
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
        posix_spawnattr_setpgroup(&attributes, 0);

        EXPECT_EQ(posix_spawn(&d_pid, args[0].c_str(), &actions, &attributes, argv.data(), environ), 0);
        posix_spawn_file_actions_destroy(&actions);
        posix_spawnattr_destroy(&attributes);
        close(fds[1]);
        d_stdout = fds[0];
    }

    ~RunningCli() {
        closeOutput();
        if (d_pid > 0) {
            kill(-d_pid, SIGKILL);
            waitpid(d_pid, nullptr, 0);
        }
    }

    RunningCli(const RunningCli&) = delete;
    RunningCli& operator=(const RunningCli&) = delete;
    RunningCli(RunningCli&&) = delete;
    RunningCli& operator=(RunningCli&&) = delete;

    pid_t pid() const { return d_pid; }

    void closeOutput() {
        if (d_stdout >= 0) {
            close(d_stdout);
            d_stdout = -1;
        }
    }

    // Reads events until one matches. False if the output ended or none came in time.
    bool waitForEvent(const std::function<bool(const json&)>& matches) {
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (std::chrono::steady_clock::now() < deadline) {
            const std::size_t lineEnd = d_buffer.find('\n');
            if (lineEnd != std::string::npos) {
                const json event = json::parse(d_buffer.substr(0, lineEnd));
                d_buffer.erase(0, lineEnd + 1);
                if (matches(event)) {
                    return true;
                }
            } else if (!readMore(1000) && kill(d_pid, 0) != 0) {
                return false;
            }
        }
        return false;
    }

    bool waitForStage(const std::string& stage) {
        return waitForEvent([&](const json& e) { return e.value("stage", "") == stage; });
    }

    // Reads every event still to come, up to the end of the output
    std::vector<json> readRemainingEvents() {
        while (readMore(20000)) {
        }
        std::vector<json> events;
        std::istringstream lines(d_buffer);
        for (std::string line; std::getline(lines, line);) {
            events.push_back(json::parse(line));
        }
        d_buffer.clear();
        return events;
    }

    // The exit code, or minus the signal that ended it
    int wait() {
        int status = 0;
        EXPECT_EQ(waitpid(d_pid, &status, 0), d_pid);
        d_pid = -1;
        return WIFEXITED(status) ? WEXITSTATUS(status) : -WTERMSIG(status);
    }

};

bool hasEvent(const std::vector<json>& events, const std::string& name) {
    for (const json& event : events) {
        if (event.at("event") == name) {
            return true;
        }
    }
    return false;
}

std::vector<std::string> stagesOf(const std::vector<json>& events) {
    std::vector<std::string> stages;
    for (const json& event : events) {
        if (event.at("event") == "stage") {
            stages.push_back(event.at("stage").get<std::string>());
        }
    }
    return stages;
}

// True if a file or folder in the temp folder starts with this name
bool tempEntryExists(const std::string& prefix) {
    for (const auto& entry : fs::directory_iterator(fs::temp_directory_path())) {
        if (entry.path().filename().string().rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return false;
}

class CliTest : public ::testing::Test {
  protected:
    fs::path dir;
    ProjectData project;
    std::string projectPath;
    std::string videoPath;
    std::string fakeFfmpeg;
    std::string fakePidFile;

    void SetUp() override {
        if (!fs::exists(testFont)) {
            GTEST_SKIP() << "Test font not found: " << testFont;
        }
        dir = fs::temp_directory_path() / "rsans cli test";
        fs::create_directories(dir);

        const std::string cover = (dir / "cover.bmp").string();
        writeTestBmp(cover);
        const std::string dict = (dir / "test.dict").string();
        writeFile(dict, "cat K AE1 T\nhat HH AE1 T\norange AO1 R AH0 N JH\n");
        const std::string model = (dir / "model.bin").string();
        writeFile(model, "not a real model");

        project.header = {"DejaVu Sans", testFont, "Title", 24, "Artist", 18, cover};
        project.audio.path = writeTestWav("rsans_cli_test.wav", 2, 44100, 100);  // Needs converting
        project.audio.length = 5.0;
        project.video = {1280, 720, "white"};
        project.layout = {"DejaVu Sans", testFont, 20, 26};
        project.model.base = model;
        project.cmudict = dict;
        project.tokens = {Token(0, "cat", 0, 1000, 0, std::nullopt), Token(1, "hat", 1000, 2000, 0, std::nullopt)};
        project.colorSwatch = {Color("#FF8800")};

        projectPath = (dir / "project.rsans").string();
        videoPath = (dir / "out.mp4").string();
        fakePidFile = (dir / "ffmpeg.pid").string();
        fakeFfmpeg = (dir / "fake-ffmpeg").string();
        saveProject();
    }

    void TearDown() override {
        if (!dir.empty()) {
            fs::remove_all(dir);
            fs::remove(project.audio.path);
        }
    }

    void saveProject() {
        writeFile(projectPath, project.toJson());
    }

    // A stand-in for ffmpeg that runs the given shell commands after creating
    // its output file and recording its process id
    void writeFakeFfmpeg(const std::string& body) {
        writeFile(fakeFfmpeg,
                  "#!/bin/sh\n"
                  "for last; do :; done\n"
                  ": > \"$last\"\n"
                  "echo $$ > \"" + fakePidFile + ".tmp\"\n"
                  "mv \"" + fakePidFile + ".tmp\" \"" + fakePidFile + "\"\n" + body + "\n");
        fs::permissions(fakeFfmpeg, fs::perms::owner_all);
    }

    // Reports a little progress, then runs until stopped
    void writeHangingFakeFfmpeg() {
        writeFakeFfmpeg("echo out_time_us=1000000\n"
                        "while :; do echo working; sleep 0.05; done");
    }

    pid_t waitForFakeFfmpeg() const {
        for (int i = 0; i < 400; ++i) {
            if (fs::exists(fakePidFile)) {
                return std::stoi(readFile(fakePidFile));
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
        }
        ADD_FAILURE() << "The stand-in for ffmpeg never started";
        return -1;
    }

    std::vector<std::string> exportArgs() const {
        return {"--json", "--ffmpeg", fakeFfmpeg, "export", "-i", projectPath, "-o", videoPath};
    }

    // Everything an interrupted export must not leave behind
    void expectExportCleanedUp(pid_t ffmpegPid) const {
        EXPECT_FALSE(fs::exists(videoPath));
        EXPECT_FALSE(fs::exists((dir / "out.ass")));
        EXPECT_FALSE(tempEntryExists("rsans-fonts-"));
        EXPECT_NE(kill(ffmpegPid, 0), 0) << "ffmpeg is still running";
    }
};

} // namespace

// --- Signals, in-process

TEST(CancelOnSignalsTest, SignalRequestsCancel) {
    const CancelOnSignals signals;
    EXPECT_FALSE(signals.flag().isRequested());

    raise(SIGTERM);

    EXPECT_TRUE(signals.flag().isRequested());
}

TEST(CancelOnSignalsTest, SecondSignalEndsProcess) {
    EXPECT_EXIT({
        const CancelOnSignals signals;
        raise(SIGTERM);
        raise(SIGTERM);
        std::_Exit(0);
    }, ::testing::KilledBySignal(SIGTERM), "");
}

TEST(CancelOnSignalsTest, RepeatedSigpipeDoesNotEndProcess) {
    EXPECT_EXIT({
        const CancelOnSignals signals;
        raise(SIGPIPE);
        raise(SIGPIPE);
        std::_Exit(signals.flag().isRequested() ? 0 : 1);
    }, ::testing::ExitedWithCode(0), "");
}

TEST(CancelOnSignalsTest, RestoresPreviousHandlerWhenDestroyed) {
    struct sigaction before{};
    sigaction(SIGTERM, nullptr, &before);
    {
        const CancelOnSignals signals;
    }
    struct sigaction after{};
    sigaction(SIGTERM, nullptr, &after);
    EXPECT_EQ(before.sa_handler, after.sa_handler);
}

// --- Stopping the program

TEST_F(CliTest, SigtermToProgramStopsFfmpegAndCleansUp) {
    // Given: an export partway through rendering
    writeHangingFakeFfmpeg();
    RunningCli cli(exportArgs());
    ASSERT_TRUE(cli.waitForEvent([](const json& e) { return e.at("event") == "progress"; }));
    const pid_t ffmpeg = waitForFakeFfmpeg();
    ASSERT_TRUE(fs::exists(videoPath));

    // When: only the program itself is told to stop
    ASSERT_EQ(kill(cli.pid(), SIGTERM), 0);
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), exitCancelled);
    EXPECT_TRUE(hasEvent(events, "cancelled"));
    EXPECT_FALSE(hasEvent(events, "error"));
    expectExportCleanedUp(ffmpeg);
}

TEST_F(CliTest, SigtermToProcessGroupReportsCancelledNotFfmpegFailure) {
    // Given
    writeHangingFakeFfmpeg();
    RunningCli cli(exportArgs());
    ASSERT_TRUE(cli.waitForEvent([](const json& e) { return e.at("event") == "progress"; }));
    const pid_t ffmpeg = waitForFakeFfmpeg();

    // When: ffmpeg gets the signal at the same moment, and may exit first
    ASSERT_EQ(kill(-cli.pid(), SIGTERM), 0);
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), exitCancelled);
    EXPECT_TRUE(hasEvent(events, "cancelled"));
    EXPECT_FALSE(hasEvent(events, "error"));
    expectExportCleanedUp(ffmpeg);
}

TEST_F(CliTest, ClosedOutputStopsFfmpegAndCleansUp) {
    // Given: an export whose ffmpeg keeps producing log lines to report
    writeHangingFakeFfmpeg();
    RunningCli cli(exportArgs());
    ASSERT_TRUE(cli.waitForEvent([](const json& e) { return e.at("event") == "progress"; }));
    const pid_t ffmpeg = waitForFakeFfmpeg();

    // When: whatever was reading the output goes away
    cli.closeOutput();

    // Then
    EXPECT_EQ(cli.wait(), exitCancelled);
    expectExportCleanedUp(ffmpeg);
}

TEST_F(CliTest, SigtermDuringAudioConversionRemovesTempAudio) {
    // Given: analyze partway through converting the audio
    writeHangingFakeFfmpeg();
    RunningCli cli({"--json", "--ffmpeg", fakeFfmpeg, "analyze", "-i", projectPath,
                    "-o", (dir / "out.rsans").string()});
    ASSERT_TRUE(cli.waitForStage("converting-audio"));
    const pid_t ffmpeg = waitForFakeFfmpeg();
    ASSERT_TRUE(tempEntryExists("rsans-whisper-"));

    // When
    ASSERT_EQ(kill(cli.pid(), SIGTERM), 0);
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), exitCancelled);
    EXPECT_TRUE(hasEvent(events, "cancelled"));
    EXPECT_FALSE(tempEntryExists("rsans-whisper-"));
    EXPECT_FALSE(fs::exists(dir / "out.rsans"));
    EXPECT_NE(kill(ffmpeg, 0), 0) << "ffmpeg is still running";
}

// --- Events

TEST_F(CliTest, ExportReportsStagesProgressAndWhereItWrote) {
    // Given: a render that finishes
    writeFakeFfmpeg("echo 'a log line'\necho out_time_us=2500000\necho progress=end");

    // When
    RunningCli cli(exportArgs());
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 0);
    EXPECT_EQ(stagesOf(events), (std::vector<std::string>{"building-subtitles", "rendering"}));

    std::vector<double> fractions;
    for (const json& event : events) {
        if (event.at("event") == "progress") {
            EXPECT_EQ(event.at("step"), "export");
            fractions.push_back(event.at("fraction").get<double>());
        }
    }
    EXPECT_EQ(fractions, (std::vector<double>{0.5, 1.0}));

    EXPECT_TRUE(hasEvent(events, "log"));
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().at("event"), "done");
    EXPECT_EQ(events.back().at("output"), videoPath);
}

TEST_F(CliTest, FfmpegFailureReportsErrorEvent) {
    // Given
    writeFakeFfmpeg("echo 'something broke'\nexit 3");

    // When
    RunningCli cli(exportArgs());
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 1);
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().at("event"), "error");
    EXPECT_NE(events.back().at("message").get<std::string>().find("something broke"), std::string::npos);
}

TEST_F(CliTest, RhymeReportsEventsAndWritesProject) {
    // Given
    const std::string output = (dir / "rhymed.rsans").string();

    // When
    RunningCli cli({"--json", "rhyme", "-i", projectPath, "-o", output});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 0);
    EXPECT_EQ(stagesOf(events), std::vector<std::string>{"detecting-rhymes"});
    ASSERT_FALSE(events.empty());
    EXPECT_EQ(events.back().at("event"), "done");
    EXPECT_EQ(events.back().at("output"), output);
    EXPECT_TRUE(ProjectData(readFile(output)).tokens[0].rhymeIndex.has_value());
}

TEST_F(CliTest, ProgramWritesNothingToStdoutWithoutJsonFlag) {
    // When
    RunningCli cli({"rhyme", "-i", projectPath, "-o", (dir / "rhymed.rsans").string()});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 0);
    EXPECT_TRUE(events.empty());
}

TEST_F(CliTest, NotReadyProjectReportsEachFieldInErrorEvent) {
    // Given
    project.cmudict = (dir / "missing.dict").string();
    saveProject();

    // When
    RunningCli cli({"--json", "rhyme", "-i", projectPath, "-o", (dir / "out.rsans").string()});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 1);
    ASSERT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].at("event"), "error");
    ASSERT_EQ(events[0].at("errors").size(), 1);
    EXPECT_EQ(events[0].at("errors")[0].at("field"), "cmudict");
}

TEST_F(CliTest, MissingFieldReportsWhichOne) {
    // Given
    json file = json::parse(project.toJson());
    file["header"].erase("title");
    writeFile(projectPath, file.dump());

    // When
    RunningCli cli({"--json", "rhyme", "-i", projectPath, "-o", (dir / "out.rsans").string()});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 1);
    ASSERT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].at("message"), "Invalid project file: (/header) key 'title' not found");
}

// --- validate

TEST_F(CliTest, ValidateReportsWhatEachStepNeeds) {
    // Given: everything's in place except the dictionary
    project.cmudict = (dir / "missing.dict").string();
    saveProject();

    // When
    RunningCli cli({"--json", "validate", "-i", projectPath});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then: not being ready isn't a failure of the command itself
    EXPECT_EQ(cli.wait(), 0);
    ASSERT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].at("event"), "validation");
    const json& steps = events[0].at("steps");
    EXPECT_TRUE(steps.at("analyze").at("ready").get<bool>());
    EXPECT_FALSE(steps.at("rhyme").at("ready").get<bool>());
    EXPECT_EQ(steps.at("rhyme").at("errors")[0].at("field"), "cmudict");
    EXPECT_TRUE(steps.at("export").at("ready").get<bool>());
    EXPECT_FALSE(steps.at("full").at("ready").get<bool>());
}

TEST_F(CliTest, ValidateReportsBadColorByField) {
    // Given: too short to be a color at all
    json file = json::parse(project.toJson());
    file["colorSwatch"] = {"red"};
    writeFile(projectPath, file.dump());

    // When
    RunningCli cli({"--json", "validate", "-i", projectPath});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 0);
    ASSERT_EQ(events.size(), 1);
    const json& errors = events[0].at("steps").at("full").at("errors");
    ASSERT_EQ(errors.size(), 1);
    EXPECT_EQ(errors[0].at("field"), "colorSwatch[0]");
}

TEST_F(CliTest, ValidateFailsGivenUnreadableProject) {
    // Given
    writeFile(projectPath, "{not json");

    // When
    RunningCli cli({"--json", "validate", "-i", projectPath});
    const std::vector<json> events = cli.readRemainingEvents();

    // Then
    EXPECT_EQ(cli.wait(), 1);
    ASSERT_EQ(events.size(), 1);
    EXPECT_EQ(events[0].at("event"), "error");
    EXPECT_EQ(events[0].at("message").get<std::string>().rfind("Invalid project file: ", 0), 0);
}

TEST_F(CliTest, ValidateListsProblemsAsTextWithoutJsonFlag) {
    // When: the shell saves its output, which isn't events this time
    const std::string outputPath = (dir / "validate.txt").string();
    const std::string command = std::string("'") + RSANS_BINARY + "' validate -i '" + projectPath + "' > '" + outputPath + "'";
    ASSERT_EQ(std::system(command.c_str()), 0);

    // Then
    const std::string text = readFile(outputPath);
    EXPECT_NE(text.find("analyze: ready"), std::string::npos) << text;
}

// --- EventReporter

TEST(EventReporterTest, WritesOneJsonObjectPerLine) {
    std::ostringstream out;
    EventReporter report(&out);

    report.stage("analyze", "transcribing");
    report.progress("analyze", 0.25);

    EXPECT_EQ(out.str(),
              "{\"event\":\"stage\",\"stage\":\"transcribing\",\"step\":\"analyze\"}\n"
              "{\"event\":\"progress\",\"fraction\":0.25,\"step\":\"analyze\"}\n");
}

TEST(EventReporterTest, ReplacesInvalidUtf8InLogLines) {
    std::ostringstream out;
    EventReporter report(&out);

    report.log("export", "info", "bad \xFF byte");

    const json event = json::parse(out.str());
    EXPECT_EQ(event.at("message"), "bad \xEF\xBF\xBD byte");
}

TEST(EventReporterTest, DoesNothingGivenNoStream) {
    EventReporter report(nullptr);
    report.stage("analyze", "transcribing");
    report.progress("analyze", 0.5);
    report.log("analyze", "info", "line");
    report.done("analyze");
    report.error("message");
    report.cancelled();
    report.validation({});
    SUCCEED();
}
