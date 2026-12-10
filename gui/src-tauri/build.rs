use std::path::{Path, PathBuf};

/// The engine Tauri bundles as a sidecar, from the engine's CMake build in the
/// repository root, or from `RSANS_ENGINE` if set. Tauri looks for it as
/// `binaries/rsans-<target triple>` and installs it beside the app as `rsans`.
fn copy_engine() {
    println!("cargo:rerun-if-env-changed=RSANS_ENGINE");
    let manifest = PathBuf::from(std::env::var("CARGO_MANIFEST_DIR").unwrap());
    let source = std::env::var_os("RSANS_ENGINE")
        .map(PathBuf::from)
        .unwrap_or_else(|| manifest.join("../../build/src/rsans"));
    println!("cargo:rerun-if-changed={}", source.display());

    let target = std::env::var("TARGET").unwrap();
    let sidecar = manifest.join("binaries").join(format!("rsans-{target}"));
    if source.is_file() {
        std::fs::create_dir_all(sidecar.parent().unwrap()).unwrap();
        if !same_file_contents(&source, &sidecar) {
            std::fs::copy(&source, &sidecar)
                .unwrap_or_else(|error| panic!("Can't copy the engine from {}: {error}", source.display()));
        }
    } else if !sidecar.is_file() {
        panic!(
            "The RSANS engine isn't built: {} not found.\n\
             Build it from the repository root with `cmake -S . -B build && cmake --build build`,\n\
             or set RSANS_ENGINE to an rsans binary.",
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

fn main() {
    copy_engine();
    tauri_build::build()
}
