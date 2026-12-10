use std::path::{Path, PathBuf};

/// Where the engine's build puts the pronouncing dictionary, from the repository root.
const CMUDICT: &str = "data/cmudict.dict";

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

/// The dictionary new projects start with, if it's there. The app can be started
/// from anywhere in the repository, so this looks up from both the working folder
/// and the executable, and answers with a full path.
#[tauri::command]
fn default_cmudict() -> Option<String> {
    let starts = [std::env::current_dir(), std::env::current_exe()];
    starts
        .into_iter()
        .flatten()
        .find_map(|start| find_cmudict(&start))
        .and_then(|path| path.into_os_string().into_string().ok())
}

#[cfg_attr(mobile, tauri::mobile_entry_point)]
pub fn run() {
    tauri::Builder::default()
        .plugin(tauri_plugin_dialog::init())
        .invoke_handler(tauri::generate_handler![app_version, default_cmudict])
        .run(tauri::generate_context!())
        .expect("error while running tauri application");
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
    fn finds_the_dictionary_from_a_folder_below_the_root() {
        let root = temp_folder("found");
        fs::create_dir_all(root.join("data")).unwrap();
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
