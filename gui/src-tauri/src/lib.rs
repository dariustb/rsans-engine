mod engine;
mod fonts;
mod models;
mod project;
mod settings;

use std::path::{Path, PathBuf};
use std::time::{Duration, Instant};

use tauri::ipc::Response;
use tauri::window::Color;
use tauri::{AppHandle, Manager, RunEvent, WebviewUrl, WebviewWindowBuilder};

/// Where the engine's build puts the pronouncing dictionary, from the repository root.
const CMUDICT: &str = "engine/cmudict/cmudict.dict";

/// The app's version. Lets the frontend confirm it can reach the Rust backend.
#[tauri::command]
fn app_version() -> &'static str {
    env!("CARGO_PKG_VERSION")
}

/// The nearest dictionary in `start` or any folder above it.
fn find_cmudict(start: &Path) -> Option<PathBuf> {
    start
        .ancestors()
        .map(|folder| folder.join(CMUDICT))
        .find(|path| path.is_file())
}

/// The dictionary new projects start with: the one chosen last time if it's
/// still there, else the bundled one. The app can be started from anywhere in
/// the repository, so this looks up from both the working folder and the
/// executable, and answers with a full path.
#[tauri::command]
fn default_cmudict() -> Option<String> {
    if let Some(remembered) = settings::remembered_cmudict() {
        return Some(remembered);
    }
    let starts = [std::env::current_dir(), std::env::current_exe()];
    starts
        .into_iter()
        .flatten()
        .find_map(|start| find_cmudict(&start))
        .and_then(|path| path.into_os_string().into_string().ok())
}

#[tauri::command(async)]
fn list_fonts() -> &'static [fonts::FontFamily] {
    fonts::library()
}

/// The face new projects start with on this system.
#[tauri::command(async)]
fn standard_font() -> Option<&'static fonts::FontFace> {
    fonts::standard_face(fonts::library())
}

#[tauri::command(async)]
fn inspect_font(path: String) -> Result<Vec<fonts::FontFace>, String> {
    fonts::faces_in_file(&path)
}

fn has_extension(path: &str, extensions: &[&str]) -> bool {
    Path::new(path)
        .extension()
        .and_then(|extension| extension.to_str())
        .is_some_and(|extension| extensions.iter().any(|wanted| extension.eq_ignore_ascii_case(wanted)))
}

/// A cover image, for the preview. Only files of the types a cover can be are
/// read. The webview can't draw TGA, so those are converted to PNG.
fn cover_bytes(path: &str) -> Result<Vec<u8>, String> {
    if !has_extension(path, &["png", "jpg", "jpeg", "bmp", "gif", "tga"]) {
        return Err("Not a cover image type".to_owned());
    }
    let data = std::fs::read(path).map_err(|error| error.to_string())?;
    if !has_extension(path, &["tga"]) {
        return Ok(data);
    }
    let image = image::load_from_memory_with_format(&data, image::ImageFormat::Tga).map_err(|error| error.to_string())?;
    let mut png = std::io::Cursor::new(Vec::new());
    image.write_to(&mut png, image::ImageFormat::Png).map_err(|error| error.to_string())?;
    Ok(png.into_inner())
}

#[tauri::command(async)]
fn read_cover(path: String) -> Result<Response, String> {
    cover_bytes(&path).map(Response::new)
}

/// A font file, so the preview can draw with fonts that aren't installed.
#[tauri::command(async)]
fn read_font(path: String) -> Result<Response, String> {
    if !has_extension(&path, &["ttf", "otf", "ttc"]) {
        return Err("Not a font file type".to_owned());
    }
    std::fs::read(&path).map(Response::new).map_err(|error| error.to_string())
}

/// The program that opens a file with the system's default application for it.
/// Each takes the path as one argument, so no shell reads it.
#[cfg(target_os = "linux")]
const OPENER: &str = "xdg-open";
#[cfg(target_os = "macos")]
const OPENER: &str = "open";
#[cfg(target_os = "windows")]
const OPENER: &str = "explorer";

/// Checks the file is an exported video that's still there.
fn video_to_open(path: &str) -> Result<&Path, String> {
    if !has_extension(path, &["mp4"]) {
        return Err("Not an MP4 video".to_owned());
    }
    let video = Path::new(path);
    if !video.is_file() {
        return Err(format!("{path} isn't there any more"));
    }
    Ok(video)
}

/// Plays an exported video in the system's default video player.
#[tauri::command(async)]
fn open_video(path: String) -> Result<(), String> {
    let video = video_to_open(&path)?;
    let mut opener = std::process::Command::new(OPENER)
        .arg(video)
        .spawn()
        .map_err(|error| format!("Couldn't open the video with {OPENER}: {error}"))?;
    // The opener hands the file on and exits; wait for it so it doesn't linger
    std::thread::spawn(move || opener.wait());
    Ok(())
}

/// The audio types the engine reads (AAC/M4A isn't one of them).
const AUDIO_TYPES: [&str; 7] = ["wav", "flac", "ogg", "opus", "mp3", "aif", "aiff"];

/// The song's audio file, for playing in the Lyrics view.
#[tauri::command(async)]
fn read_audio(path: String) -> Result<Response, String> {
    if !has_extension(&path, &AUDIO_TYPES) {
        return Err("Not an audio file type the engine reads".to_owned());
    }
    std::fs::read(&path).map(Response::new).map_err(|error| error.to_string())
}

/// The splash window stays up at least this long, so a quick start doesn't
/// flash it on and off.
const SPLASH_MIN: Duration = Duration::from_millis(600);

/// Longest the app stays hidden behind the splash if the frontend never says
/// it's ready (an error while starting, say): better shown than stuck.
const SPLASH_MAX: Duration = Duration::from_secs(15);

/// When the app started, for the splash's shortest showing.
struct Started(Instant);

/// The window shown while the app starts (static/splash.html), made here rather
/// than in tauri.conf.json so it can be told the app's version.
fn open_splash(app: &tauri::App) -> tauri::Result<()> {
    let version = serde_json::to_string(&app.package_info().version.to_string())?;
    WebviewWindowBuilder::new(app, "splash", WebviewUrl::App("splash.html".into()))
        .title("RSANS")
        .inner_size(440.0, 260.0)
        .resizable(false)
        .maximizable(false)
        .decorations(false)
        .center()
        .skip_taskbar(true)
        // The app's background (src/app.css), so the webview's white never shows
        .background_color(Color(0x14, 0x15, 0x18, 0xff))
        .initialization_script(format!("window.__RSANS_VERSION__ = {version};"))
        .build()?;
    Ok(())
}

/// Shows the main window and closes the splash. Safe to call more than once.
fn reveal(app: &AppHandle) {
    if let Some(main) = app.get_webview_window("main")
        && !main.is_visible().unwrap_or(false)
    {
        let _ = main.show();
        let _ = main.set_focus();
    }
    if let Some(splash) = app.get_webview_window("splash") {
        let _ = splash.close();
    }
}

/// The frontend has drawn the app with everything it needs to start.
#[tauri::command(async)]
fn app_ready(app: AppHandle, started: tauri::State<'_, Started>) {
    if let Some(remaining) = SPLASH_MIN.checked_sub(started.0.elapsed()) {
        std::thread::sleep(remaining);
    }
    reveal(&app);
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .manage(engine::Runs::default())
        .manage(models::Downloads::default())
        .manage(Started(Instant::now()))
        .setup(|app| {
            open_splash(app)?;
            // Reading every font takes a moment, so it's ready before it's needed
            std::thread::spawn(fonts::library);
            let handle = app.handle().clone();
            std::thread::spawn(move || {
                std::thread::sleep(SPLASH_MAX);
                let _ = handle.clone().run_on_main_thread(move || reveal(&handle));
            });
            Ok(())
        })
        .invoke_handler(tauri::generate_handler![
            app_version,
            app_ready,
            default_cmudict,
            list_fonts,
            standard_font,
            inspect_font,
            read_cover,
            read_font,
            read_audio,
            open_video,
            engine::engine_run,
            engine::engine_control,
            project::open_project,
            project::save_project,
            settings::load_settings,
            settings::save_setting,
            models::whisper_models,
            models::download_model,
            models::cancel_download
        ])
        .build(tauri::generate_context!())
        .expect("error while building tauri application")
        .run(|app, event| {
            if let RunEvent::Exit = event {
                engine::stop_all(&app.state::<engine::Runs>());
                models::stop_download(&app.state::<models::Downloads>());
            }
        });
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::fs;

    fn temp_folder(name: &str) -> PathBuf {
        let folder = std::env::temp_dir().join(format!("rsans-gui-{name}-{}", std::process::id()));
        let _ = fs::remove_dir_all(&folder);
        fs::create_dir_all(&folder).unwrap();
        folder
    }

    #[test]
    fn a_tga_cover_is_converted_to_png() {
        let folder = temp_folder("tga");
        let path = folder.join("cover.TGA");
        image::RgbImage::new(2, 1).save_with_format(&path, image::ImageFormat::Tga).unwrap();

        let bytes = cover_bytes(path.to_str().unwrap()).unwrap();

        assert_eq!(image::guess_format(&bytes).unwrap(), image::ImageFormat::Png);
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn only_existing_mp4_files_are_opened_as_videos() {
        let folder = temp_folder("video");
        let video = folder.join("song.MP4");
        fs::write(&video, b"x").unwrap();

        assert!(video_to_open(video.to_str().unwrap()).is_ok());
        assert!(video_to_open("/etc/passwd").unwrap_err().contains("Not an MP4"));
        let missing = folder.join("gone.mp4");
        assert!(video_to_open(missing.to_str().unwrap()).unwrap_err().contains("isn't there"));
        fs::remove_dir_all(&folder).unwrap();
    }

    #[test]
    fn only_audio_types_are_read_as_audio() {
        let error = |path: &str| read_audio(path.to_owned()).err().unwrap();
        assert!(error("/etc/passwd").contains("Not an audio"));
        assert!(error("song.m4a").contains("Not an audio"));
        // Upper-case extensions count; this one fails only because it isn't there
        assert!(!error("/no/such/song.FLAC").contains("Not an audio"));
    }

    #[test]
    fn files_of_other_types_are_not_read_as_covers_or_fonts() {
        assert!(cover_bytes("/etc/passwd").is_err());
        assert!(!has_extension("/etc/passwd", &["ttf", "otf", "ttc"]));
    }

    #[test]
    fn finds_the_dictionary_from_a_folder_below_the_root() {
        let root = temp_folder("found");
        fs::create_dir_all(root.join("engine/cmudict")).unwrap();
        fs::write(root.join(CMUDICT), "").unwrap();
        let nested = root.join("gui/src-tauri/target/debug");
        fs::create_dir_all(&nested).unwrap();

        assert_eq!(find_cmudict(&nested), Some(root.join(CMUDICT)));

        fs::remove_dir_all(&root).unwrap();
    }

    #[test]
    fn a_folder_named_like_the_dictionary_does_not_count() {
        let root = temp_folder("folder");
        fs::create_dir_all(root.join(CMUDICT)).unwrap();

        assert_ne!(find_cmudict(&root), Some(root.join(CMUDICT)));

        fs::remove_dir_all(&root).unwrap();
    }
}
