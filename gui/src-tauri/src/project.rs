//! Opening and saving project files: `.rsans` files with JSON inside, in the
//! same format the engine and the terminal UI read and write.

use std::io::Write;
use std::path::{Path, PathBuf};
use std::process::{Command, Stdio};

use serde_json::Value;

use crate::engine;

/// The fields that hold paths, by their place in the project.
const PATH_FIELDS: [&str; 6] = [
    "/header/fontPath",
    "/header/media",
    "/layout/fontPath",
    "/audio/path",
    "/model/path",
    "/cmudict",
];

/// Has the engine read the project the way every step will, so the app takes
/// the same files and gives the same reasons for refusing one.
fn check_with_engine(engine: &Path, path: &Path) -> Result<(), String> {
    let output = Command::new(engine)
        .args(["--json", "validate", "-i"])
        .arg(path)
        .stdin(Stdio::null())
        .stderr(Stdio::null())
        .output()
        .map_err(|error| format!("Can't start the engine ({}): {error}", engine.display()))?;
    if output.status.success() {
        return Ok(());
    }
    let reason = String::from_utf8_lossy(&output.stdout)
        .lines()
        .filter_map(|line| serde_json::from_str::<Value>(line).ok())
        .find(|event| event["event"] == "error")
        .and_then(|event| event["message"].as_str().map(str::to_owned));
    Err(reason.unwrap_or_else(|| format!("The engine couldn't read the project ({})", output.status)))
}

/// Makes the project's relative paths full ones, read from the project's folder.
/// The engine reads them from the folder it's started in, which for the app
/// would be wherever it happened to be started.
fn resolve_paths(project: &mut Value, folder: &Path) {
    for field in PATH_FIELDS {
        if let Some(Value::String(path)) = project.pointer_mut(field)
            && !path.trim().is_empty()
            && Path::new(path.as_str()).is_relative()
            && let Some(full) = folder.join(path.as_str()).to_str()
        {
            *path = full.to_owned();
        }
    }
}

fn read_project(engine: &Path, path: &Path) -> Result<Value, String> {
    check_with_engine(engine, path)?;
    let text = std::fs::read_to_string(path).map_err(|error| format!("Can't read {}: {error}", path.display()))?;
    let mut project: Value =
        serde_json::from_str(&text).map_err(|error| format!("{} isn't valid JSON: {error}", path.display()))?;
    // The one field a project file may leave out
    if let Some(fields) = project.as_object_mut() {
        fields.entry("cmudict").or_insert(Value::Null);
    }
    let folder = std::path::absolute(path)
        .ok()
        .and_then(|full| full.parent().map(Path::to_path_buf))
        .unwrap_or_default();
    resolve_paths(&mut project, &folder);
    Ok(project)
}

#[tauri::command(async)]
pub fn open_project(path: String) -> Result<Value, String> {
    read_project(&engine::engine_path()?, Path::new(&path))
}

/// Writes a temporary file beside the project and renames it over the project,
/// so a failed write (a full disk, say) never leaves half a project behind.
fn write_project(path: &Path, project: &Value) -> Result<(), String> {
    let fail = |error: std::io::Error| format!("Can't save to {}: {error}", path.display());
    let mut temporary = path.as_os_str().to_owned();
    temporary.push(".tmp");
    let temporary = PathBuf::from(temporary);

    // Compact, with sorted keys, as the engine writes it
    let text = serde_json::to_string(project).map_err(|error| error.to_string())?;
    let written = std::fs::File::create(&temporary)
        .and_then(|mut file| file.write_all(text.as_bytes()).and_then(|()| file.sync_all()))
        .and_then(|()| std::fs::rename(&temporary, path));
    if let Err(error) = written {
        let _ = std::fs::remove_file(&temporary);
        return Err(fail(error));
    }
    Ok(())
}

/// Saves the project. Unless `replace` is set, answers false instead of
/// saving over a file that's already there, so the app can ask first.
#[tauri::command(async)]
pub fn save_project(path: String, project: Value, replace: bool) -> Result<bool, String> {
    let path = Path::new(&path);
    if !replace && path.exists() {
        return Ok(false);
    }
    write_project(path, &project)?;
    Ok(true)
}

#[cfg(test)]
mod tests {
    use super::*;
    use serde_json::json;

    fn temp_folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-gui-project-test-{}-{name}", std::process::id()));
        let _ = std::fs::remove_dir_all(&folder);
        std::fs::create_dir_all(&folder).unwrap();
        folder
    }

    fn engine() -> PathBuf {
        Path::new(env!("CARGO_MANIFEST_DIR")).join("../../engine/build/src/rsans-engine")
    }

    fn project() -> Value {
        json!({
            "header": { "fontName": "", "fontPath": "fonts/a.ttf", "title": "T", "titleSize": 64, "artist": "A", "artistSize": 36, "media": "/covers/c.png" },
            "audio": { "path": "song.flac", "length": null },
            "video": { "width": 1080, "height": 1920, "background": "white" },
            "layout": { "fontName": "", "fontPath": "", "fontSize": 48, "lineHeight": 60 },
            "model": { "path": "" },
            "colorSwatch": ["#FF8800"],
            "tokens": [],
        })
    }

    #[test]
    fn a_saved_project_opens_with_its_relative_paths_made_full() {
        let folder = temp_folder("round-trip");
        let path = folder.join("song.rsans");
        assert!(save_project(path.to_str().unwrap().to_owned(), project(), false).unwrap());

        let opened = read_project(&engine(), &path).unwrap();
        assert_eq!(opened["audio"]["path"], folder.join("song.flac").to_str().unwrap());
        assert_eq!(opened["header"]["fontPath"], folder.join("fonts/a.ttf").to_str().unwrap());
        assert_eq!(opened["header"]["media"], "/covers/c.png");
        assert_eq!(opened["model"]["path"], "");
        assert_eq!(opened["cmudict"], Value::Null);
        assert!(!folder.join("song.rsans.tmp").exists());
    }

    #[test]
    fn saving_over_a_file_needs_replace() {
        let folder = temp_folder("replace");
        let path = folder.join("song.rsans");
        std::fs::write(&path, "keep").unwrap();
        assert!(!save_project(path.to_str().unwrap().to_owned(), project(), false).unwrap());
        assert_eq!(std::fs::read_to_string(&path).unwrap(), "keep");
        assert!(save_project(path.to_str().unwrap().to_owned(), project(), true).unwrap());
        assert!(std::fs::read_to_string(&path).unwrap().starts_with("{\"audio\":"));
    }

    #[test]
    fn a_file_the_engine_cant_read_gives_its_reason() {
        let folder = temp_folder("invalid");
        let path = folder.join("broken.rsans");
        std::fs::write(&path, r#"{"header":{}}"#).unwrap();
        let error = read_project(&engine(), &path).unwrap_err();
        assert!(error.starts_with("Invalid project file:"), "{error}");
    }

    #[test]
    fn a_failed_save_leaves_no_temporary_file() {
        let folder = temp_folder("no-folder");
        let path = folder.join("missing/song.rsans");
        assert!(save_project(path.to_str().unwrap().to_owned(), project(), false).is_err());
        assert!(std::fs::read_dir(&folder).unwrap().next().is_none());
    }
}
