use std::path::{Path, PathBuf};

/// The engine Tauri bundles as a sidecar, from the engine's CMake build in the
/// repository root, or from `RSANS_ENGINE` if set. Tauri looks for it as
/// `binaries/rsans-engine-<target triple>` and installs it beside the app as
/// `rsans-engine`.
fn copy_engine() {
    println!("cargo:rerun-if-env-changed=RSANS_ENGINE");
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let source = std::env::var_os("RSANS_ENGINE")
        .map(PathBuf::from)
        .unwrap_or_else(|| manifest.join("../../engine/build/src/rsans-engine"));
    println!("cargo:rerun-if-changed={}", source.display());

    let target = std::env::var("TARGET").unwrap();
    let sidecar = manifest.join("binaries").join(format!("rsans-engine-{target}"));
    if source.is_file() {
        std::fs::create_dir_all(sidecar.parent().unwrap()).unwrap();
        if !same_file_contents(&source, &sidecar) {
            std::fs::copy(&source, &sidecar)
                .unwrap_or_else(|error| panic!("Can't copy the engine from {}: {error}", source.display()));
        }
    } else if !sidecar.is_file() {
        panic!(
            "The RSANS engine isn't built: {} not found.\n\
             Build it from the repository root with `cmake -S engine -B engine/build && cmake --build engine/build`,\n\
             or set RSANS_ENGINE to an rsans-engine binary.",
            source.display()
        );
    }
}

fn same_file_contents(a: &Path, b: &Path) -> bool {
    match (std::fs::read(a), std::fs::read(b)) {
        (Ok(a), Ok(b)) => a == b,
        _ => false,
    }
}

/// The whisper.cpp checkout models are listed from and downloaded to when none
/// is chosen, as the terminal UI's is: `RSANS_WHISPER_CPP_DIR` from the engine's
/// CMake configuration if set there, else the copy CMake fetched.
fn whisper_dir() {
    println!("cargo:rerun-if-env-changed=RSANS_WHISPER_CPP_DIR");
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let build = manifest.join("../../engine/build");
    let cache = build.join("CMakeCache.txt");
    println!("cargo:rerun-if-changed={}", cache.display());
    let configured = std::env::var("RSANS_WHISPER_CPP_DIR").ok().filter(|dir| !dir.is_empty()).or_else(|| {
        std::fs::read_to_string(&cache).ok()?.lines().find_map(|line| {
            let dir = line.strip_prefix("RSANS_WHISPER_CPP_DIR:PATH=")?.trim();
            (!dir.is_empty()).then(|| dir.to_owned())
        })
    });
    let fetched = build.join("_deps/whisper-src");
    let fetched = fetched.canonicalize().unwrap_or_else(|_| std::path::absolute(&fetched).unwrap());
    let dir = configured.unwrap_or_else(|| fetched.to_string_lossy().into_owned());
    println!("cargo:rustc-env=RSANS_WHISPER_CPP_DIR={dir}");
}

/// Where Whisper models are stored: the engine's `engine/models/`, which its
/// build downloads the first one to. Set as a full path, since model paths are
/// saved in projects.
fn models_dir() {
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let models = manifest.join("../../engine/models");
    let models = models.canonicalize().unwrap_or_else(|_| std::path::absolute(&models).unwrap());
    println!("cargo:rustc-env=RSANS_MODELS_DIR={}", models.display());
}

fn main() {
    copy_engine();
    whisper_dir();
    models_dir();
    tauri_build::build()
}
