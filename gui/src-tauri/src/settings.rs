//! Settings that belong to this computer rather than a project, shared with the
//! terminal UI: `$XDG_CONFIG_HOME/rsans/settings.json`, else
//! `~/.config/rsans/settings.json`. An empty or missing value means "not set".

use std::io::Write;
use std::path::{Path, PathBuf};

use serde::{Deserialize, Serialize};
use serde_json::Value;

/// The whisper.cpp checkout chosen when the app was built (see build.rs): by
/// default the copy CMake fetched to build the engine.
const BUILT_WHISPER_DIR: &str = env!("RSANS_WHISPER_CPP_DIR");

#[derive(Clone, Debug, Default, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Settings {
    pub ffmpeg_path: String,
    pub whisper_dir: String,
    pub cmudict_path: String,
}

#[derive(Clone, Copy, Debug, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum Setting {
    FfmpegPath,
    WhisperDir,
    CmudictPath,
}

pub fn settings_path() -> Option<PathBuf> {
    let from = |variable: &str| std::env::var_os(variable).filter(|value| !value.is_empty()).map(PathBuf::from);
    from("XDG_CONFIG_HOME")
        .or_else(|| from("HOME").map(|home| home.join(".config")))
        .map(|config| config.join("rsans").join("settings.json"))
}

/// A path with a leading `~` made the home folder, as the terminal UI reads them.
pub fn expand_home(path: &str) -> PathBuf {
    let home = std::env::var_os("HOME").filter(|home| !home.is_empty());
    match (path, home) {
        ("~", Some(home)) => PathBuf::from(home),
        (path, Some(home)) if path.starts_with("~/") => PathBuf::from(home).join(&path[2..]),
        (path, _) => PathBuf::from(path),
    }
}

/// The saved settings. A missing file gives none; so does a damaged one, as in
/// the terminal UI, and a value of the wrong type is skipped.
fn load(path: &Path) -> Settings {
    let Ok(text) = std::fs::read_to_string(path) else {
        return Settings::default();
    };
    let Ok(Value::Object(saved)) = serde_json::from_str::<Value>(&text) else {
        return Settings::default();
    };
    let text_of = |key: &str| saved.get(key).and_then(Value::as_str).unwrap_or_default().to_owned();
    Settings {
        ffmpeg_path: text_of("ffmpegPath"),
        whisper_dir: text_of("whisperDir"),
        cmudict_path: text_of("cmudictPath"),
    }
}

/// Written as the terminal UI writes it: only the values that are set, indented
/// by four, through a temporary file renamed into place.
fn save(path: &Path, settings: &Settings) -> Result<(), String> {
    let mut saved = serde_json::Map::new();
    for (key, value) in [
        ("ffmpegPath", &settings.ffmpeg_path),
        ("whisperDir", &settings.whisper_dir),
        ("cmudictPath", &settings.cmudict_path),
    ] {
        if !value.is_empty() {
            saved.insert(key.to_owned(), Value::String(value.clone()));
        }
    }
    let mut text = Vec::new();
    let formatter = serde_json::ser::PrettyFormatter::with_indent(b"    ");
    serde::Serialize::serialize(&saved, &mut serde_json::Serializer::with_formatter(&mut text, formatter))
        .map_err(|error| error.to_string())?;
    text.push(b'\n');

    let fail = |error: std::io::Error| format!("Can't save settings to {}: {error}", path.display());
    if let Some(folder) = path.parent() {
        std::fs::create_dir_all(folder).map_err(fail)?;
    }
    let mut temporary = path.as_os_str().to_owned();
    temporary.push(".tmp");
    let temporary = PathBuf::from(temporary);
    let written = std::fs::File::create(&temporary)
        .and_then(|mut file| file.write_all(&text))
        .and_then(|()| std::fs::rename(&temporary, path));
    if let Err(error) = written {
        let _ = std::fs::remove_file(&temporary);
        return Err(fail(error));
    }
    Ok(())
}

/// The whisper.cpp checkout to use when none is saved: `$WHISPER_CPP_DIR` if
/// set, otherwise the one chosen when building.
fn whisper_override() -> Option<String> {
    std::env::var("WHISPER_CPP_DIR").ok().filter(|dir| !dir.is_empty())
}

/// What's in use now. `$WHISPER_CPP_DIR` wins over the saved folder for the
/// session it's given in, as it does in the terminal UI.
fn in_use(saved: Settings) -> Settings {
    Settings {
        ffmpeg_path: if saved.ffmpeg_path.is_empty() { "ffmpeg".to_owned() } else { saved.ffmpeg_path },
        whisper_dir: whisper_override()
            .or_else(|| Some(saved.whisper_dir).filter(|dir| !dir.is_empty()))
            .unwrap_or_else(|| BUILT_WHISPER_DIR.to_owned()),
        cmudict_path: Some(saved.cmudict_path).filter(|path| Path::new(path).is_file()).unwrap_or_default(),
    }
}

#[tauri::command]
pub fn load_settings() -> Settings {
    in_use(settings_path().map(|path| load(&path)).unwrap_or_default())
}

/// The dictionary chosen last time, if it's still there.
pub fn remembered_cmudict() -> Option<String> {
    Some(load_settings().cmudict_path).filter(|path| !path.is_empty())
}

/// Saves one setting, leaving the others as they're saved, so a value that's
/// only in use for this session (from `$WHISPER_CPP_DIR`, say) isn't written.
/// A dictionary is only remembered once it's a file, so a half-typed path never
/// becomes the next project's.
fn save_one(path: &Path, setting: Setting, value: &str) -> Result<(), String> {
    let mut settings = load(path);
    let value = value.trim().to_owned();
    match setting {
        Setting::FfmpegPath => settings.ffmpeg_path = value,
        Setting::WhisperDir => settings.whisper_dir = value,
        Setting::CmudictPath if !Path::new(&value).is_file() => return Ok(()),
        Setting::CmudictPath => settings.cmudict_path = value,
    }
    save(path, &settings)
}

#[tauri::command]
pub fn save_setting(setting: Setting, value: String) -> Result<(), String> {
    let path = settings_path().ok_or("There's no folder to keep settings in: HOME isn't set")?;
    save_one(&path, setting, &value)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn temp_file(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-gui-settings-test-{}-{name}", std::process::id()));
        let _ = std::fs::remove_dir_all(&folder);
        folder.join("rsans").join("settings.json")
    }

    #[test]
    fn only_the_edited_setting_is_saved() {
        let path = temp_file("one");
        save_one(&path, Setting::WhisperDir, " ~/whisper.cpp ").unwrap();
        assert_eq!(std::fs::read_to_string(&path).unwrap(), "{\n    \"whisperDir\": \"~/whisper.cpp\"\n}\n");
        save_one(&path, Setting::FfmpegPath, "/opt/ffmpeg").unwrap();
        let settings = load(&path);
        assert_eq!(settings.whisper_dir, "~/whisper.cpp");
        assert_eq!(settings.ffmpeg_path, "/opt/ffmpeg");
        save_one(&path, Setting::FfmpegPath, "").unwrap();
        assert_eq!(load(&path).ffmpeg_path, "");
    }

    #[test]
    fn a_dictionary_is_remembered_only_once_it_exists() {
        let path = temp_file("cmudict");
        save_one(&path, Setting::CmudictPath, "/no/such/cmudict.di").unwrap();
        assert!(!path.exists());
        let dictionary = path.with_file_name("cmudict.dict");
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(&dictionary, "a AH0\n").unwrap();
        save_one(&path, Setting::CmudictPath, dictionary.to_str().unwrap()).unwrap();
        assert_eq!(load(&path).cmudict_path, dictionary.to_str().unwrap());
    }

    #[test]
    fn damaged_settings_and_wrong_types_are_ignored() {
        let path = temp_file("damaged");
        std::fs::create_dir_all(path.parent().unwrap()).unwrap();
        std::fs::write(&path, "{ not json").unwrap();
        assert_eq!(load(&path), Settings::default());
        std::fs::write(&path, r#"{"ffmpegPath": 3, "whisperDir": "/w"}"#).unwrap();
        assert_eq!(load(&path), Settings { whisper_dir: "/w".to_owned(), ..Settings::default() });
    }

    #[test]
    fn unset_settings_use_the_defaults() {
        let settings = in_use(Settings::default());
        assert_eq!(settings.ffmpeg_path, "ffmpeg");
        assert!(!settings.whisper_dir.is_empty());
        assert_eq!(settings.cmudict_path, "");
    }

    #[test]
    fn home_is_expanded() {
        let home = std::env::var("HOME").unwrap();
        assert_eq!(expand_home("~/w"), Path::new(&home).join("w"));
        assert_eq!(expand_home("/a/~/b"), Path::new("/a/~/b"));
    }
}
