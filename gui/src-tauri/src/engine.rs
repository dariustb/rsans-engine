//! Runs the engine, the `rsans-engine` sidecar, one step at a time.
//!
//! The project goes to the engine as a file and comes back as one. While the
//! step runs, every line `rsans-engine --json` prints is passed to the frontend as it
//! arrives (see "Machine-readable output" in the engine's readme).
//!
//! Each run gets its own process group, which ffmpeg joins, so pausing stops
//! both. Cancelling sends SIGTERM to rsans-engine alone: it stops ffmpeg and deletes
//! its partial files itself.

use std::collections::HashMap;
use std::io::{BufRead, BufReader, Read};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{Child, Command, Stdio};
use std::sync::Mutex;
use std::time::{Duration, Instant};

use serde::Deserialize;
use serde_json::{Value, json};
use tauri::State;
use tauri::ipc::Channel;

use crate::settings::expand_home;

/// The engine's name, as `bundle.externalBin` installs it beside the app.
const ENGINE: &str = "rsans-engine";

/// The exit code rsans-engine uses for a step stopped by a signal.
const EXIT_CANCELLED: i32 = 130;

/// How long closing the app waits for running steps to clean up.
const EXIT_GRACE: Duration = Duration::from_secs(5);

#[derive(Clone, Copy, Debug, Deserialize, PartialEq)]
#[serde(rename_all = "lowercase")]
pub enum Step {
    Analyze,
    Rhyme,
    Export,
}

impl Step {
    fn command(self) -> &'static str {
        match self {
            Step::Analyze => "analyze",
            Step::Rhyme => "rhyme",
            Step::Export => "export",
        }
    }
}

#[derive(Clone, Copy, Debug, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Control {
    Pause,
    Resume,
    Cancel,
}

/// A run that's still going. Asking to pause or cancel before its process has
/// started is remembered, and done once it starts.
#[derive(Default)]
struct Run {
    pid: Option<u32>,
    paused: bool,
    cancelled: bool,
}

/// Every run that's still going, by the id the frontend gave it. A run's entry
/// is removed before its process is reaped, so a signal sent through here can't
/// reach another process that reused the id.
#[derive(Default)]
pub struct Runs(Mutex<HashMap<String, Run>>);

/// The engine beside this app's executable, where Tauri puts sidecars both in
/// development and in an installed app.
pub fn engine_path() -> Result<PathBuf, String> {
    let exe = std::env::current_exe().map_err(|error| error.to_string())?;
    let folder = exe.parent().ok_or("The app's folder can't be found")?;
    Ok(folder.join(ENGINE))
}

fn signal(target: i32, signal: libc::c_int) {
    // Fails only if the process has already ended, which is fine here
    unsafe {
        libc::kill(target, signal);
    }
}

fn control(pid: u32, action: Control) {
    let pid = pid as i32;
    match action {
        Control::Pause => signal(-pid, libc::SIGSTOP),
        Control::Resume => signal(-pid, libc::SIGCONT),
        Control::Cancel => {
            // A paused process only acts on SIGTERM once it's running again
            signal(-pid, libc::SIGCONT);
            signal(pid, libc::SIGTERM);
        }
    }
}

impl Runs {
    /// Pauses, resumes or cancels a run. The request can reach here before the
    /// run itself does, so it may be the first to make the run's entry.
    fn control(&self, run_id: &str, action: Control) {
        let mut runs = self.0.lock().unwrap();
        let run = runs.entry(run_id.to_owned()).or_default();
        match action {
        Control::Pause => run.paused = true,
        Control::Resume => run.paused = false,
            Control::Cancel => run.cancelled = true,
        }
        if let Some(pid) = run.pid {
            control(pid, action);
        }
    }
}

#[tauri::command]
pub fn engine_control(runs: State<'_, Runs>, run_id: String, action: Control) {
    runs.control(&run_id, action);
}

/// A folder of its own for one run's project files, deleted when dropped.
struct TempFolder(PathBuf);

impl TempFolder {
    fn new(run_id: &str) -> Result<Self, String> {
        let safe: String = run_id.chars().filter(|c| c.is_ascii_alphanumeric() || *c == '-').collect();
        let path = std::env::temp_dir().join(format!("rsans-gui-{}-{safe}", std::process::id()));
        std::fs::create_dir_all(&path).map_err(|error| format!("Can't make a temporary folder: {error}"))?;
        Ok(Self(path))
    }
}

impl Drop for TempFolder {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn error_event(message: String) -> Value {
    json!({ "event": "error", "message": message, "errors": [] })
}

/// Passes each event rsans-engine prints to `on_event`, and says whether one of them
/// ended the run (an error or a cancel).
fn forward_events(stdout: impl Read, on_event: &Channel<Value>) -> bool {
    let mut ended = false;
    for line in BufReader::new(stdout).lines() {
        let Ok(line) = line else { break };
        let Ok(event) = serde_json::from_str::<Value>(&line) else {
            continue;
        };
        if matches!(event["event"].as_str(), Some("error" | "cancelled")) {
            ended = true;
        }
        let _ = on_event.send(event);
    }
    ended
}

/// What one step is given.
struct Job<'a> {
    step: Step,
    project: &'a Value,
    /// The video, for an export
    output: Option<&'a str>,
    /// The ffmpeg program, if not the one on the PATH
    ffmpeg: Option<&'a str>,
}

/// Runs one step and answers with the project it produced: the transcribed or
/// rhymed project, or for an export the project as it was given. Answers null if
/// the step failed or was cancelled, after an "error" or "cancelled" event.
fn run_step(runs: &Runs, engine: &Path, run_id: &str, job: &Job, on_event: &Channel<Value>) -> Result<Option<Value>, String> {
    runs.0.lock().unwrap().entry(run_id.to_owned()).or_default();
    let result = run_process(runs, engine, run_id, job, on_event);
    runs.0.lock().unwrap().remove(run_id);
    result
}

fn run_process(runs: &Runs, engine: &Path, run_id: &str, job: &Job, on_event: &Channel<Value>) -> Result<Option<Value>, String> {
    let Job { step, project, output, ffmpeg } = *job;
    let folder = TempFolder::new(run_id)?;
    let input = folder.0.join("input.rsans");
    let project_text = serde_json::to_vec_pretty(project).map_err(|error| error.to_string())?;
    std::fs::write(&input, project_text).map_err(|error| format!("Can't write the project for the engine: {error}"))?;

    let output_path: PathBuf = match (step, output) {
        (Step::Export, Some(video)) => PathBuf::from(video),
        (Step::Export, None) => return Err("An export needs a video to save to".to_owned()),
        _ => folder.0.join("output.rsans"),
    };

    let mut command = Command::new(engine);
    command.arg("--json");
    if let Some(ffmpeg) = ffmpeg.map(str::trim).filter(|ffmpeg| !ffmpeg.is_empty()) {
        command.arg("--ffmpeg").arg(expand_home(ffmpeg));
    }
    let mut child: Child = command
        .arg(step.command())
        .arg("-i")
        .arg(&input)
        .arg("-o")
        .arg(&output_path)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .process_group(0)
        .spawn()
        .map_err(|error| format!("Can't start the engine ({}): {error}", engine.display()))?;

    if let Some(run) = runs.0.lock().unwrap().get_mut(run_id) {
        run.pid = Some(child.id());
        if run.cancelled {
            control(child.id(), Control::Cancel);
        } else if run.paused {
            control(child.id(), Control::Pause);
        }
    }

    // With --json rsans-engine writes nothing to stderr, so anything there is from a crash
    let stderr = child.stderr.take().map(|mut stream| {
        std::thread::spawn(move || {
            let mut text = String::new();
            let _ = stream.read_to_string(&mut text);
            text
        })
    });
    let ended = child.stdout.take().is_some_and(|stdout| forward_events(stdout, on_event));

    let cancelled = runs.0.lock().unwrap().get_mut(run_id).is_some_and(|run| {
        run.pid = None;
        run.cancelled
    });
    let status = child.wait().map_err(|error| error.to_string())?;
    let stderr = stderr.and_then(|thread| thread.join().ok()).unwrap_or_default();

    if status.success() {
        return match step {
            Step::Export => Ok(Some(project.clone())),
            _ => read_project(&output_path).map(Some),
        };
    }
    if !ended {
        // A cancel that arrives as rsans-engine starts can end it before it's ready to
        // clean up, by the signal itself rather than with its exit code
        let _ = on_event.send(if cancelled || status.code() == Some(EXIT_CANCELLED) {
            json!({ "event": "cancelled" })
        } else {
            error_event(unexpected_exit(status, &stderr))
        });
    }
    Ok(None)
}

fn unexpected_exit(status: std::process::ExitStatus, stderr: &str) -> String {
    let last_line = stderr.lines().rev().find(|line| !line.trim().is_empty());
    match last_line {
        Some(line) => format!("The engine stopped unexpectedly ({status}): {}", line.trim()),
        None => format!("The engine stopped unexpectedly ({status})"),
    }
}

fn read_project(path: &Path) -> Result<Value, String> {
    let text = std::fs::read_to_string(path).map_err(|error| format!("Can't read the engine's project: {error}"))?;
    serde_json::from_str(&text).map_err(|error| format!("The engine's project isn't valid JSON: {error}"))
}

#[tauri::command(async)]
pub fn engine_run(
    runs: State<'_, Runs>,
    run_id: String,
    step: Step,
    project: Value,
    output: Option<String>,
    ffmpeg: Option<String>,
    on_event: Channel<Value>,
) -> Option<Value> {
    engine_path()
        .and_then(|engine| {
            let job = Job { step, project: &project, output: output.as_deref(), ffmpeg: ffmpeg.as_deref() };
            run_step(&runs, &engine, &run_id, &job, &on_event)
        })
        .unwrap_or_else(|message| {
        let _ = on_event.send(error_event(message));
        None
    })
}

/// Stops every running step as the app closes, giving each a moment to delete
/// its partial files.
pub fn stop_all(runs: &Runs) {
    for run in runs.0.lock().unwrap().values_mut() {
        run.cancelled = true;
        if let Some(pid) = run.pid {
            control(pid, Control::Cancel);
        }
    }
    let deadline = Instant::now() + EXIT_GRACE;
    let running = || runs.0.lock().unwrap().values().any(|run| run.pid.is_some());
    while running() && Instant::now() < deadline {
        std::thread::sleep(Duration::from_millis(50));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// The engine CMake builds, which build.rs also bundles
    fn engine() -> PathBuf {
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../engine/build/src/rsans-engine")
    }

    fn project(cmudict: &Path, words: &[&str]) -> Value {
        let tokens: Vec<Value> = words
            .iter()
            .enumerate()
            .map(|(i, text)| {
                let start = i as u64 * 500;
                json!({ "id": i, "text": text, "startMs": start, "endMs": start + 400, "lineIndex": i / 2, "rhymeIndex": null })
            })
            .collect();
        json!({
            "header": { "fontName": "", "fontPath": "", "title": "Test", "titleSize": 64, "artist": "Tester", "artistSize": 36, "media": "" },
            "audio": { "path": "", "length": null },
            "video": { "width": 1080, "height": 1920, "background": "white" },
            "layout": { "fontName": "", "fontPath": "", "fontSize": 48, "lineHeight": 60 },
            "model": { "path": "" },
            "cmudict": cmudict,
            "colorSwatch": ["#FF8800", "#00AAFF"],
            "tokens": tokens,
        })
    }

    /// Runs a step as the app would, collecting the events it reports.
    fn run(runs: &Runs, run_id: &str, step: Step, project: &Value) -> (Option<Value>, Vec<Value>) {
        let events = std::sync::Arc::new(Mutex::new(Vec::new()));
        let collected = events.clone();
        let channel = Channel::new(move |body| {
            if let tauri::ipc::InvokeResponseBody::Json(text) = body {
                collected.lock().unwrap().push(serde_json::from_str(&text).unwrap());
            }
            Ok(())
        });
        let job = Job { step, project, output: None, ffmpeg: None };
        let result = run_step(runs, &engine(), run_id, &job, &channel).unwrap();
        let events = events.lock().unwrap().clone();
        (result, events)
    }

    fn kinds(events: &[Value]) -> Vec<&str> {
        events.iter().filter_map(|event| event["event"].as_str()).collect()
    }

    fn cmudict() -> PathBuf {
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../engine/cmudict/cmudict.dict")
    }

    #[test]
    fn a_step_answers_with_the_project_the_engine_wrote() {
        let runs = Runs::default();
        let (result, events) = run(&runs, "rhymes", Step::Rhyme, &project(&cmudict(), &["time", "rhyme", "cat", "hat"]));
        assert_eq!(kinds(&events).first(), Some(&"stage"));
        assert_eq!(kinds(&events).last(), Some(&"done"));
        let groups: Vec<Value> = result.unwrap()["tokens"].as_array().unwrap().iter().map(|t| t["rhymeIndex"].clone()).collect();
        assert_eq!(groups[0], groups[1]);
        assert_eq!(groups[2], groups[3]);
        assert_ne!(groups[0], groups[2]);
        assert!(groups[0].is_number());
        assert!(runs.0.lock().unwrap().is_empty());
    }

    #[test]
    fn the_engines_errors_are_passed_on() {
        let (result, events) = run(&Runs::default(), "missing", Step::Rhyme, &project(Path::new("/no/such/cmudict"), &["time"]));
        assert!(result.is_none());
        assert_eq!(kinds(&events), ["error"]);
        assert_eq!(events[0]["errors"][0]["field"], "cmudict");
    }

    #[test]
    fn a_cancel_sent_before_the_run_starts_cancels_it() {
        let runs = Runs::default();
        runs.control("early", Control::Cancel);
        let (result, events) = run(&runs, "early", Step::Rhyme, &project(&cmudict(), &["time", "rhyme"]));
        assert!(result.is_none());
        assert_eq!(kinds(&events), ["cancelled"]);
    }

    #[test]
    fn a_paused_run_waits_until_resumed() {
        let runs = std::sync::Arc::new(Runs::default());
        runs.control("paused", Control::Pause);
        let running = runs.clone();
        let step = std::thread::spawn(move || run(&running, "paused", Step::Rhyme, &project(&cmudict(), &["time", "rhyme"])));
        std::thread::sleep(Duration::from_millis(1500));
        assert!(!step.is_finished());
        runs.control("paused", Control::Resume);
        let (result, events) = step.join().unwrap();
        assert!(result.is_some());
        assert_eq!(kinds(&events).last(), Some(&"done"));
    }

    #[test]
    fn steps_name_the_engines_subcommands() {
        let step: Step = serde_json::from_value(json!("analyze")).unwrap();
        assert_eq!(step, Step::Analyze);
        assert_eq!(Step::Rhyme.command(), "rhyme");
        assert_eq!(Step::Export.command(), "export");
    }

    #[test]
    fn a_crash_message_ends_with_the_last_thing_it_printed() {
        let status = Command::new("false").status().unwrap();
        let message = unexpected_exit(status, "loading\nSegmentation fault\n\n");
        assert!(message.ends_with(": Segmentation fault"), "{message}");
    }

    #[test]
    fn the_temporary_folder_is_deleted_when_dropped() {
        let path = {
            let folder = TempFolder::new("../test-run").unwrap();
            assert!(folder.0.is_dir());
            assert!(folder.0.file_name().unwrap().to_str().unwrap().ends_with("test-run"));
            folder.0.clone()
        };
        assert!(!path.exists());
    }
}
