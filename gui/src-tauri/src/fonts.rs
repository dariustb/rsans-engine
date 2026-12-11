//! Finding fonts and reading the names inside them.
//!
//! Each face's `name` is what a project stores as its font name. The engine's
//! subtitles find a font by name among the two files staged for the render, so
//! it has to be a name libass knows, and only the full name tells apart two
//! styles of one family when both are staged.

use std::sync::OnceLock;

use serde::Serialize;
use ttf_parser::{Face, Language, Width, name_id};

#[derive(Clone, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct FontFace {
    /// The full name, which the engine's subtitles use to find this face
    pub name: String,
    /// The family and style to show in the menus
    pub family: String,
    pub style: String,
    pub path: String,
    /// How tall a line of this face is, relative to its font size, as libass
    /// draws it (and as the engine scales sizes: rsans_font_metrics.cpp)
    pub line_scale: f64,
    #[serde(skip)]
    rank: u32,
}

#[derive(Clone, Serialize)]
pub struct FontFamily {
    pub family: String,
    /// The standard face comes first
    pub faces: Vec<FontFace>,
}

/// Lower is closer to standard: upright, normal width and regular weight. With
/// no regular face, a heavier one (medium) beats an equally lighter one (light).
fn rank(weight: u16, slanted: bool, width: Width) -> u32 {
    let weight = u32::from(weight);
    u32::from(slanted) * 10_000
        + u32::from(width != Width::Normal) * 1_000
        + weight.abs_diff(400) * 2
        + u32::from(weight < 400)
}

fn name_text(face: &Face, id: u16) -> Option<String> {
    let mut fallback = None;
    for name in face.names().into_iter().filter(|name| name.name_id == id) {
        // Older Mac name tables hold plain ASCII that isn't marked as Unicode
        let text = name.to_string().or_else(|| {
            name.name.is_ascii().then(|| String::from_utf8_lossy(name.name).into_owned())
        });
        let Some(text) = text.filter(|text| !text.trim().is_empty()) else {
            continue;
        };
        if name.language() == Language::English_UnitedStates {
            return Some(text);
        }
        fallback.get_or_insert(text);
    }
    fallback
}

/// The face's ascender to descender over its em, read as libass reads them:
/// the OS/2 Windows metrics when set, else hhea, else OS/2 typographic. The same
/// as the engine's assFontSizeScale.
fn line_scale(face: &Face) -> f64 {
    let units_per_em = f64::from(face.units_per_em());
    if units_per_em == 0.0 {
        return 1.0;
    }
    let hhea = face.tables().hhea;
    let (mut ascender, mut descender) = (i32::from(hhea.ascender), i32::from(hhea.descender));
    let os2 = face.tables().os2;
    if let Some(os2) = os2 {
        let (win_ascent, win_descent) = (i32::from(os2.windows_ascender()), -i32::from(os2.windows_descender()));
        if win_ascent + win_descent != 0 {
            (ascender, descender) = (win_ascent, -win_descent);
        }
    }
    if ascender - descender == 0
        && let Some(os2) = os2
    {
        (ascender, descender) = (i32::from(os2.typographic_ascender()), i32::from(os2.typographic_descender()));
    }
    if ascender - descender <= 0 { 1.0 } else { f64::from(ascender - descender) / units_per_em }
}

fn read_face(data: &[u8], index: u32, path: &str) -> Option<FontFace> {
    let face = Face::parse(data, index).ok()?;
    let tables = face.tables();
    if tables.glyf.is_none() && tables.cff.is_none() && tables.cff2.is_none() {
        return None; // Bitmaps only: libass needs outlines
    }
    let id1_family = name_text(&face, name_id::FAMILY)?;
    let name = name_text(&face, name_id::FULL_NAME).unwrap_or_else(|| id1_family.clone());
    Some(FontFace {
        family: name_text(&face, name_id::TYPOGRAPHIC_FAMILY).unwrap_or(id1_family),
        style: name_text(&face, name_id::TYPOGRAPHIC_SUBFAMILY)
            .or_else(|| name_text(&face, name_id::SUBFAMILY))
            .unwrap_or_else(|| "Regular".to_owned()),
        name,
        path: path.to_owned(),
        line_scale: line_scale(&face),
        rank: rank(face.weight().to_number(), face.is_italic() || face.is_oblique(), face.width()),
    })
}

fn by_rank(a: &FontFace, b: &FontFace) -> std::cmp::Ordering {
    a.rank.cmp(&b.rank).then_with(|| a.style.cmp(&b.style)).then_with(|| a.path.cmp(&b.path))
}

/// The faces in a font file, installed or not, the standard one first.
pub fn faces_in_file(path: &str) -> Result<Vec<FontFace>, String> {
    let data = std::fs::read(path).map_err(|error| format!("Can't read this file: {error}"))?;
    let count = ttf_parser::fonts_in_collection(&data).unwrap_or(1);
    let mut faces: Vec<FontFace> = (0..count).filter_map(|index| read_face(&data, index, path)).collect();
    if faces.is_empty() {
        return Err("This isn't a usable font file".to_owned());
    }
    faces.sort_by(by_rank);
    Ok(faces)
}

fn scan() -> Vec<FontFamily> {
    let mut database = fontdb::Database::new();
    database.load_system_fonts();

    let ids: Vec<_> = database
        .faces()
        .filter_map(|info| match &info.source {
            fontdb::Source::File(path) | fontdb::Source::SharedFile(path, _) => {
                path.to_str().map(|path| (info.id, path.to_owned()))
            }
            fontdb::Source::Binary(_) => None,
        })
        .collect();
    let mut faces: Vec<FontFace> = ids
        .into_iter()
        .filter_map(|(id, path)| database.with_face_data(id, |data, index| read_face(data, index, &path)).flatten())
        // A leading dot marks fonts macOS keeps for itself
        .filter(|face| !face.family.starts_with('.'))
        .collect();

    // The same face can be installed twice. As in the TUI, the first path wins.
    faces.sort_by(|a, b| a.path.cmp(&b.path));
    let mut seen = std::collections::HashSet::new();
    faces.retain(|face| seen.insert((face.family.to_lowercase(), face.name.to_lowercase())));

    let mut families: std::collections::BTreeMap<String, FontFamily> = Default::default();
    for face in faces {
        families
            .entry(face.family.to_lowercase())
            .or_insert_with(|| FontFamily { family: face.family.clone(), faces: Vec::new() })
            .faces
            .push(face);
    }
    let mut families: Vec<FontFamily> = families.into_values().collect();
    for family in &mut families {
        family.faces.sort_by(by_rank);
    }
    families
}

/// The installed fonts, sorted by family. The first call scans the system and
/// any others wait for it, so this is started in the background at launch.
pub fn library() -> &'static [FontFamily] {
    static LIBRARY: OnceLock<Vec<FontFamily>> = OnceLock::new();
    LIBRARY.get_or_init(scan)
}

/// New projects start with the first of these that's installed. DejaVu Sans
/// grew out of Bitstream Vera, as Verdana's look-alike, and Verdana comes with
/// both other systems.
const STANDARD_FAMILIES: &[&str] = if cfg!(target_os = "windows") {
    &["Verdana", "Segoe UI", "Arial"]
} else if cfg!(target_os = "macos") {
    &["Verdana", "Helvetica Neue", "Arial"]
} else {
    &["DejaVu Sans", "Liberation Sans", "Noto Sans"]
};

pub fn standard_face(families: &[FontFamily]) -> Option<&FontFace> {
    STANDARD_FAMILIES.iter().find_map(|wanted| {
        families
            .iter()
            .find(|family| family.family.eq_ignore_ascii_case(wanted))
            .and_then(|family| family.faces.first())
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    const DEJAVU: &str = "/usr/share/fonts/truetype/dejavu";

    #[test]
    fn regular_outranks_every_other_style() {
        let regular = rank(400, false, Width::Normal);
        for other in [rank(500, false, Width::Normal), rank(300, false, Width::Normal), rank(400, true, Width::Normal), rank(400, false, Width::Condensed)] {
            assert!(regular < other);
        }
    }

    #[test]
    fn medium_beats_light_when_there_is_no_regular() {
        assert!(rank(500, false, Width::Normal) < rank(300, false, Width::Normal));
    }

    #[test]
    fn a_non_font_file_is_refused() {
        let path = std::env::temp_dir().join(format!("rsans-gui-not-a-font-{}.ttf", std::process::id()));
        std::fs::write(&path, "not a font").unwrap();

        assert!(faces_in_file(path.to_str().unwrap()).is_err());

        std::fs::remove_file(&path).unwrap();
    }

    #[test]
    fn a_missing_file_is_refused() {
        assert!(faces_in_file("/no/such/font.ttf").is_err());
    }

    // As in the engine's tests, these need DejaVu Sans installed
    #[test]
    fn names_come_from_the_file() {
        let Ok(faces) = faces_in_file(&format!("{DEJAVU}/DejaVuSans-Bold.ttf")) else { return };

        assert_eq!(faces.len(), 1);
        assert_eq!(faces[0].name, "DejaVu Sans Bold");
        assert_eq!(faces[0].family, "DejaVu Sans");
        assert_eq!(faces[0].style, "Bold");
    }

    #[test]
    fn styles_outside_the_main_family_name_join_their_family() {
        let Ok(faces) = faces_in_file(&format!("{DEJAVU}/DejaVuSans-ExtraLight.ttf")) else { return };

        assert_eq!(faces[0].name, "DejaVu Sans ExtraLight");
        assert_eq!(faces[0].family, "DejaVu Sans");
    }

    #[test]
    fn a_regular_face_is_named_after_its_family() {
        let Ok(faces) = faces_in_file(&format!("{DEJAVU}/DejaVuSans.ttf")) else { return };

        assert_eq!(faces[0].name, "DejaVu Sans");
        // (1901 + 483) / 2048, as the engine's font metrics test reads it
        assert_eq!(faces[0].line_scale, 2384.0 / 2048.0);
    }

    #[test]
    fn the_standard_family_defaults_to_its_standard_face() {
        let families = library();
        if !families.iter().any(|family| family.family == "DejaVu Sans") || !cfg!(target_os = "linux") {
            return;
        }

        let face = standard_face(families).unwrap();

        assert_eq!(face.name, "DejaVu Sans");
        assert_eq!(face.path, format!("{DEJAVU}/DejaVuSans.ttf"));
    }
}
