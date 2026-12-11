//! The Whisper models whisper.cpp can download, as the terminal UI lists them
//! (engine/src/tui/rsans_whisper_models.cpp). They're read from a whisper.cpp
//! checkout rather than written here, so the list stays current:
//!   - names from models/download-ggml-model.sh (its `models="..."` list)
//!   - sizes from the disk-size table in models/README.md
//!
//! Models are stored in the engine's own models folder, `engine/models/` (see
//! build.rs), where the engine's build downloads its first one. That script
//! downloads them there too.

use std::collections::HashMap;
use std::io::{BufReader, Read};
use std::os::unix::process::CommandExt;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};
use std::sync::{LazyLock, Mutex, mpsc};
use std::time::{Duration, Instant};

use regex::Regex;
use serde::Serialize;
use serde_json::{Value, json};
use tauri::State;
use tauri::ipc::Channel;

use crate::settings::expand_home;

#[derive(Clone, Debug, PartialEq, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct WhisperModel {
    name: String,
    /// `<models folder>/ggml-<name>.bin`, as a full path
    path: String,
    installed: bool,
    /// The download size, if it's known
    size_bytes: Option<u64>,
    /// Worked out from a related model's size
    size_estimated: bool,
    /// One of the models worth offering without "Show all"
    main: bool,
}

/// Where models are stored: the engine's `engine/models/`, set when the app
/// was built (see build.rs)
pub fn models_folder() -> PathBuf {
    full_path(Path::new(env!("RSANS_MODELS_DIR")))
}

/// As a full path without `..` in it, since model paths are saved in projects
fn full_path(folder: &Path) -> PathBuf {
    folder.canonicalize().or_else(|_| std::path::absolute(folder)).unwrap_or_else(|_| folder.to_owned())
}

/// The checkout's models folder, with its download script and size table
fn catalog_dir(whisper_dir: &str) -> PathBuf {
    full_path(&expand_home(whisper_dir.trim())).join("models")
}

fn download_script(whisper_dir: &str) -> PathBuf {
    catalog_dir(whisper_dir).join("download-ggml-model.sh")
}

fn is_installed(path: &Path) -> bool {
    std::fs::metadata(path).is_ok_and(|file| file.is_file() && file.len() > 0)
}

/// The script's list of models:
/// ```text
/// models="tiny
/// tiny.en
/// ..."
/// ```
fn parse_model_names(script: &str) -> Vec<String> {
    static LIST: LazyLock<Regex> = LazyLock::new(|| Regex::new(r#"(?m)^models="([^"]*)""#).unwrap());
    LIST.captures(script)
        .map(|list| list[1].split_whitespace().map(str::to_owned).collect())
        .unwrap_or_default()
}

/// The README's table: `| base.en             | 142 MiB | `137c...` |`
fn parse_model_sizes(readme: &str) -> HashMap<String, u64> {
    static ROW: LazyLock<Regex> =
        LazyLock::new(|| Regex::new(r"^\|\s*([A-Za-z0-9._-]+)\s*\|\s*([0-9.]+)\s*(MiB|GiB|MB|GB)\s*\|").unwrap());
    readme
        .lines()
        .filter_map(|line| ROW.captures(line))
        .filter_map(|row| {
            let amount: f64 = row[2].parse().ok()?;
            let scale = if row[3].starts_with('G') { 1024.0 * 1024.0 * 1024.0 } else { 1024.0 * 1024.0 };
            Some((row[1].to_owned(), (amount * scale) as u64))
        })
        .collect()
}

/// Quantized models aren't all in the README's table, so their size is worked
/// out from the full model's: about 37% for 5-bit and 53% for 8-bit, the ratios
/// of the quantized models the table does list.
fn estimate_size(name: &str, sizes: &HashMap<String, u64>) -> Option<u64> {
    [("-q5_0", 0.37), ("-q5_1", 0.37), ("-q8_0", 0.53)].iter().find_map(|(suffix, ratio)| {
        let full = name.strip_suffix(suffix).filter(|full| !full.is_empty())?;
        sizes.get(full).map(|bytes| (*bytes as f64 * ratio) as u64)
    })
}

/// The models worth offering by default: one per size, English-only where there
/// is one (RSANS transcribes English), the newest large models, and no
/// quantized or tinydiarize variants. Installed models are always offered.
fn is_main(model: &WhisperModel, names: &[String]) -> bool {
    static LARGE: LazyLock<Regex> = LazyLock::new(|| Regex::new(r"^large-v(\d+)(.*)$").unwrap());
    let large_version = |name: &str| {
        LARGE.captures(name).and_then(|large| Some((large[1].parse::<u32>().ok()?, large[2].to_owned())))
    };
    // large-v<N><rest>: only the highest N for each rest ("", "-turbo")
    let superseded = large_version(&model.name).is_some_and(|(version, rest)| {
        names.iter().filter_map(|other| large_version(other)).any(|(other, other_rest)| other_rest == rest && other > version)
    });
    let variant = model.name.contains("-q") || model.name.contains("-tdrz");
    let has_english_only = names.iter().any(|other| *other == format!("{}.en", model.name));
    model.installed || (!variant && !has_english_only && !superseded)
}

/// The models installed in `folder`, by name: `ggml-<name>.bin` files
fn installed_names(folder: &Path) -> Vec<String> {
    let mut names: Vec<String> = std::fs::read_dir(folder)
        .into_iter()
        .flatten()
        .flatten()
        .filter(|entry| is_installed(&entry.path()))
        .filter_map(|entry| {
            let file = entry.file_name().into_string().ok()?;
            Some(file.strip_prefix("ggml-")?.strip_suffix(".bin")?.to_owned())
        })
        .collect();
    names.sort();
    names
}

/// Every model the checkout can download, in the script's order, stored in
/// `folder`, then any other model installed there. Only the installed ones if
/// whisper.cpp's folder isn't a checkout (it has no download script).
fn list_models(whisper_dir: &str, folder: &Path) -> Vec<WhisperModel> {
    let catalog = catalog_dir(whisper_dir);
    let mut names = if whisper_dir.trim().is_empty() {
        Vec::new()
    } else {
        parse_model_names(&std::fs::read_to_string(download_script(whisper_dir)).unwrap_or_default())
    };
    let sizes = parse_model_sizes(&std::fs::read_to_string(catalog.join("README.md")).unwrap_or_default());
    for name in installed_names(folder) {
        if !names.contains(&name) {
            names.push(name);
        }
    }

    let mut models: Vec<WhisperModel> = names
        .iter()
        .map(|name| {
            let path = folder.join(format!("ggml-{name}.bin"));
            let known = sizes.get(name).copied();
            let estimated = known.is_none().then(|| estimate_size(name, &sizes)).flatten();
            WhisperModel {
                name: name.clone(),
                installed: is_installed(&path),
                path: path.to_string_lossy().into_owned(),
                size_bytes: known.or(estimated),
                size_estimated: estimated.is_some(),
                main: false,
            }
        })
        .collect();
    for model in &mut models {
        model.main = is_main(model, &names);
    }
    models
}

#[tauri::command(async)]
pub fn whisper_models(whisper_dir: String) -> Vec<WhisperModel> {
    list_models(&whisper_dir, &models_folder())
}

/// Download progress (0 to 1) from a line of curl, wget or wget2 output, if the
/// line is a progress update.
fn parse_download_progress(line: &str) -> Option<f64> {
    // curl's meter: " 45  142M   45 64.0M    0     0  10.2M      0  0:00:13 ..."
    static CURL: LazyLock<Regex> = LazyLock::new(|| Regex::new(r"^\s*(\d{1,3})\s+[0-9.]+[kMGTP]?\s+\d{1,3}\s").unwrap());
    // wget and wget2: "ggml-base.bin   45%[=====>      ]  64.0M  10.2MB/s"
    static PERCENT: LazyLock<Regex> = LazyLock::new(|| Regex::new(r"(\d{1,3})%").unwrap());
    let found = CURL.captures(line).or_else(|| PERCENT.captures(line))?;
    let value: u32 = found[1].parse().ok()?;
    (value <= 100).then(|| f64::from(value) / 100.0)
}

/// The one download that's going, if any. Asking to cancel before its process
/// has started is remembered, and done once it starts.
#[derive(Default)]
struct Download {
    pid: Option<u32>,
    cancelled: bool,
}

#[derive(Default)]
pub struct Downloads(Mutex<Option<Download>>);

/// The script and the curl or wget it runs share a process group of their own,
/// so stopping the group stops both.
fn stop_group(pid: u32) {
    unsafe {
        libc::kill(-(pid as i32), libc::SIGTERM);
    }
}

impl Downloads {
    fn cancel(&self) {
        if let Some(download) = self.0.lock().unwrap().as_mut() {
            download.cancelled = true;
            if let Some(pid) = download.pid {
                stop_group(pid);
            }
        }
    }

    fn running(&self) -> bool {
        self.0.lock().unwrap().as_ref().is_some_and(|download| download.pid.is_some())
    }
}

/// Splits a stream into lines at `\n` or `\r`, since curl and wget redraw their
/// progress with `\r`, and sends each one that has something on it.
fn send_lines(stream: impl Read, lines: mpsc::Sender<String>) {
    let mut reader = BufReader::new(stream);
    let mut buffer = [0u8; 4096];
    let mut line = Vec::new();
    while let Ok(count) = reader.read(&mut buffer) {
        if count == 0 {
            break;
        }
        for &byte in &buffer[..count] {
            if byte == b'\n' || byte == b'\r' {
                if !line.is_empty() {
                    let _ = lines.send(String::from_utf8_lossy(&line).into_owned());
                    line.clear();
                }
            } else {
                line.push(byte);
            }
        }
    }
    if !line.is_empty() {
        let _ = lines.send(String::from_utf8_lossy(&line).into_owned());
    }
}

fn error_event(message: String) -> Value {
    json!({ "event": "error", "message": message })
}

/// Downloads a model into `folder` with whisper.cpp's own script, reporting
/// "stage", "progress", "log", then "done", "error" or "cancelled", as engine
/// steps do. A failed or cancelled download leaves no partial file, which
/// would look installed. Answers the model's path if it was downloaded.
fn download(downloads: &Downloads, whisper_dir: &str, folder: &Path, name: &str, on_event: &Channel<Value>) -> Result<Option<String>, String> {
    if !download_script(whisper_dir).is_file() {
        return Err(format!("whisper.cpp in {whisper_dir} has no download script"));
    }
    let model = list_models(whisper_dir, folder)
        .into_iter()
        .find(|model| model.name == name)
        .ok_or_else(|| format!("whisper.cpp in {whisper_dir} doesn't offer a model named {name}"))?;
    let target = PathBuf::from(&model.path);
    std::fs::create_dir_all(folder).map_err(|error| format!("Can't create {}: {error}", folder.display()))?;

    // The script skips models that already exist, so clear out an empty file
    if target.is_file() && !is_installed(&target) {
        let _ = std::fs::remove_file(&target);
    }

    let _ = on_event.send(json!({ "event": "stage", "stage": format!("Downloading {name}") }));
    let mut child = Command::new("sh")
        .arg(download_script(whisper_dir))
        .arg(name)
        .arg(folder)
        .stdin(Stdio::null())
        .stdout(Stdio::piped())
        .stderr(Stdio::piped())
        .process_group(0)
        .spawn()
        .map_err(|error| format!("Can't start whisper.cpp's download script: {error}"))?;

    let cancelled_early = {
        let mut current = downloads.0.lock().unwrap();
        let download = current.get_or_insert_with(Download::default);
        download.pid = Some(child.id());
        download.cancelled
    };
    if cancelled_early {
        stop_group(child.id());
    }

    let (sender, lines) = mpsc::channel();
    let readers: Vec<_> = [child.stdout.take().map(|s| Box::new(s) as Box<dyn Read + Send>), child.stderr.take().map(|s| Box::new(s) as Box<dyn Read + Send>)]
        .into_iter()
        .flatten()
        .map(|stream| {
            let sender = sender.clone();
            std::thread::spawn(move || send_lines(stream, sender))
        })
        .collect();
    drop(sender);
    for line in lines {
        let event = match parse_download_progress(&line) {
            Some(fraction) => json!({ "event": "progress", "fraction": fraction }),
            None => json!({ "event": "log", "level": "info", "message": line }),
        };
        let _ = on_event.send(event);
    }
    for reader in readers {
        let _ = reader.join();
    }

    // Unregistered before it's reaped, so a cancel can't reach a reused process id
    let cancelled = downloads.0.lock().unwrap().as_mut().is_some_and(|download| {
        download.pid = None;
        download.cancelled
    });
    let status = child.wait().map_err(|error| error.to_string())?;

    if status.success() && !cancelled && is_installed(&target) {
        let _ = on_event.send(json!({ "event": "progress", "fraction": 1.0 }));
        let _ = on_event.send(json!({ "event": "done", "output": model.path }));
        return Ok(Some(model.path));
    }
    let _ = std::fs::remove_file(&target);
    let _ = on_event.send(if cancelled {
        json!({ "event": "cancelled" })
    } else if status.success() {
        error_event(format!("The download finished but {} is missing or empty", target.display()))
    } else {
        error_event(format!("whisper.cpp's download script failed ({status}); see the log"))
    });
    Ok(None)
}

#[tauri::command(async)]
pub fn download_model(downloads: State<'_, Downloads>, whisper_dir: String, name: String, on_event: Channel<Value>) -> Option<String> {
    {
        let mut current = downloads.0.lock().unwrap();
        if current.as_ref().is_some_and(|download| download.pid.is_some()) {
            let _ = on_event.send(error_event("Another model is downloading. Wait for it, or cancel it first.".to_owned()));
            return None;
        }
        // A cancel that came first belongs to this download
        let cancelled = current.as_ref().is_some_and(|download| download.cancelled);
        *current = Some(Download { pid: None, cancelled });
    }
    let result = download(&downloads, &whisper_dir, &models_folder(), &name, &on_event).unwrap_or_else(|message| {
        let _ = on_event.send(error_event(message));
        None
    });
    *downloads.0.lock().unwrap() = None;
    result
}

#[tauri::command]
pub fn cancel_download(downloads: State<'_, Downloads>) {
    let mut current = downloads.0.lock().unwrap();
    match current.as_mut() {
        Some(_) => {
            drop(current);
            downloads.cancel();
        }
        // The download hasn't registered yet: it will find this and stop
        None => *current = Some(Download { pid: None, cancelled: true }),
    }
}

/// Stops a download as the app closes, giving it a moment to remove its partial file.
pub fn stop_download(downloads: &Downloads) {
    downloads.cancel();
    let deadline = Instant::now() + Duration::from_secs(3);
    while downloads.running() && Instant::now() < deadline {
        std::thread::sleep(Duration::from_millis(50));
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const SCRIPT: &str = "#!/bin/sh\n# comment\nmodels=\"tiny\ntiny.en\nbase\nbase.en\nlarge-v1\nlarge-v2\nlarge-v3\nlarge-v3-q5_0\nlarge-v3-turbo\nsmall.en-tdrz\"\n\nlist_models() {\n";
    const README: &str = "| Model | Disk | SHA |\n| ----- | ---- | --- |\n| tiny               | 75 MiB  | `bd57` |\n| base.en            | 142 MiB | `137c` |\n| large-v3           | 2.9 GiB | `ad82` |\n";

    /// A whisper.cpp checkout, and beside it the folder models are stored in
    fn checkout(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-gui-models-test-{}-{name}", std::process::id()));
        let _ = std::fs::remove_dir_all(&folder);
        std::fs::create_dir_all(folder.join("models")).unwrap();
        std::fs::create_dir_all(folder.join("stored")).unwrap();
        std::fs::write(folder.join("models/download-ggml-model.sh"), SCRIPT).unwrap();
        std::fs::write(folder.join("models/README.md"), README).unwrap();
        folder
    }

    fn list(folder: &Path) -> Vec<WhisperModel> {
        list_models(folder.to_str().unwrap(), &folder.join("stored"))
    }

    #[test]
    fn names_come_from_the_scripts_list() {
        assert_eq!(parse_model_names(SCRIPT)[..3], ["tiny", "tiny.en", "base"]);
        assert_eq!(parse_model_names(SCRIPT).len(), 10);
        assert!(parse_model_names("echo hi").is_empty());
    }

    #[test]
    fn sizes_come_from_the_readmes_table() {
        let sizes = parse_model_sizes(README);
        assert_eq!(sizes["base.en"], 142 * 1024 * 1024);
        assert_eq!(sizes["large-v3"], (2.9 * 1024.0 * 1024.0 * 1024.0) as u64);
        assert_eq!(sizes.len(), 3);
    }

    #[test]
    fn models_are_listed_with_full_paths_and_what_is_installed() {
        let folder = checkout("list");
        std::fs::write(folder.join("stored/ggml-base.en.bin"), "weights").unwrap();
        std::fs::write(folder.join("stored/ggml-tiny.en.bin"), "").unwrap();
        // One in the checkout's own folder is no longer where models are kept
        std::fs::write(folder.join("models/ggml-tiny.bin"), "weights").unwrap();
        let models = list(&folder);
        let find = |name: &str| models.iter().find(|model| model.name == name).unwrap();

        assert_eq!(find("base.en").path, folder.join("stored/ggml-base.en.bin").to_str().unwrap());
        assert!(!find("tiny").installed);
        assert!(find("base.en").installed);
        assert!(!find("tiny.en").installed, "an empty file isn't a model");

        let q5 = find("large-v3-q5_0");
        assert!(q5.size_estimated);
        assert_eq!(q5.size_bytes, Some((find("large-v3").size_bytes.unwrap() as f64 * 0.37) as u64));
        assert_eq!(find("tiny.en").size_bytes, None);

        let main: Vec<&str> = models.iter().filter(|model| model.main).map(|model| model.name.as_str()).collect();
        assert_eq!(main, ["tiny.en", "base.en", "large-v3", "large-v3-turbo"]);
    }

    #[test]
    fn installed_models_are_always_offered() {
        let folder = checkout("installed");
        std::fs::write(folder.join("stored/ggml-base.bin"), "weights").unwrap();
        let models = list(&folder);
        assert!(models.iter().find(|model| model.name == "base").unwrap().main);
    }

    #[test]
    fn models_the_script_doesnt_offer_are_listed_once_installed() {
        let folder = checkout("extra");
        std::fs::write(folder.join("stored/ggml-custom-finetune.bin"), "weights").unwrap();
        let models = list(&folder);
        let custom = models.last().unwrap();
        assert_eq!(custom.name, "custom-finetune");
        assert!(custom.installed && custom.main);
    }

    #[test]
    fn without_a_checkout_only_installed_models_are_listed() {
        let folder = checkout("no-checkout");
        std::fs::write(folder.join("stored/ggml-base.en.bin"), "weights").unwrap();
        for whisper_dir in ["/no/such/whisper.cpp", ""] {
            let models = list_models(whisper_dir, &folder.join("stored"));
            assert_eq!(models.iter().map(|model| model.name.as_str()).collect::<Vec<_>>(), ["base.en"]);
        }
        assert!(list_models("", Path::new("/no/such/models")).is_empty());
    }

    #[test]
    fn progress_is_read_from_curl_and_wget() {
        assert_eq!(parse_download_progress(" 45  142M   45 64.0M    0     0  10.2M      0  0:00:13"), Some(0.45));
        assert_eq!(parse_download_progress("ggml-base.bin   7%[=>     ]  10.0M  10.2MB/s"), Some(0.07));
        assert_eq!(parse_download_progress("Downloading ggml model base.en ..."), None);
    }

    #[test]
    fn output_is_split_at_carriage_returns_too() {
        let (sender, lines) = mpsc::channel();
        send_lines(&b"one\r two\n\nthree"[..], sender);
        assert_eq!(lines.iter().collect::<Vec<_>>(), ["one", " two", "three"]);
    }

    /// Runs a download with a stand-in script that "downloads" by writing the file.
    fn run_download(folder: &Path, script: &str, cancel: bool) -> (Option<String>, Vec<Value>) {
        std::fs::write(folder.join("models/download-ggml-model.sh"), script).unwrap();
        let events = std::sync::Arc::new(Mutex::new(Vec::new()));
        let collected = events.clone();
        let channel = Channel::new(move |body| {
            if let tauri::ipc::InvokeResponseBody::Json(text) = body {
                collected.lock().unwrap().push(serde_json::from_str(&text).unwrap());
            }
            Ok(())
        });
        let downloads = Downloads::default();
        if cancel {
            *downloads.0.lock().unwrap() = Some(Download { pid: None, cancelled: true });
        }
        let result = download(&downloads, folder.to_str().unwrap(), &folder.join("stored"), "base.en", &channel).unwrap();
        let events = events.lock().unwrap().clone();
        (result, events)
    }

    fn last_event(events: &[Value]) -> &str {
        events.last().unwrap()["event"].as_str().unwrap()
    }

    #[test]
    fn a_finished_download_answers_the_models_path() {
        let folder = checkout("download");
        let script = "models=\"base.en\"\necho ' 50  142M   50 71.0M'\nprintf weights > \"$2/ggml-$1.bin\"\n";
        let (result, events) = run_download(&folder, script, false);
        assert_eq!(result.as_deref(), folder.join("stored/ggml-base.en.bin").to_str());
        assert!(!folder.join("models/ggml-base.en.bin").exists(), "downloaded to the models folder, not the checkout");
        assert!(events.iter().any(|event| event["event"] == "progress" && event["fraction"] == 0.5));
        assert_eq!(last_event(&events), "done");
    }

    #[test]
    fn a_failed_download_leaves_no_file() {
        let folder = checkout("failed");
        let script = "models=\"base.en\"\nprintf half > \"$2/ggml-$1.bin\"\necho 'Failed to download' >&2\nexit 1\n";
        let (result, events) = run_download(&folder, script, false);
        assert!(result.is_none());
        assert_eq!(last_event(&events), "error");
        assert!(events.iter().any(|event| event["message"] == "Failed to download"));
        assert!(!folder.join("stored/ggml-base.en.bin").exists());
    }

    #[test]
    fn a_cancelled_download_stops_and_leaves_no_file() {
        let folder = checkout("cancelled");
        let script = "models=\"base.en\"\nprintf half > \"$2/ggml-$1.bin\"\nsleep 30\n";
        let started = Instant::now();
        let (result, events) = run_download(&folder, script, true);
        assert!(result.is_none());
        assert_eq!(last_event(&events), "cancelled");
        assert!(started.elapsed() < Duration::from_secs(10));
        assert!(!folder.join("stored/ggml-base.en.bin").exists());
    }
}
