#ifndef INCLUDED_RSANS_FONT_METRICS
#define INCLUDED_RSANS_FONT_METRICS

#include <string>

// What to multiply a font size by so libass draws it at that size.
//
// A font size elsewhere (the GUI's preview, CSS, design tools) is the height of
// the font's em square. libass instead sizes a font so its ascender to its
// descender fills the size, which for most fonts is about 1.15 to 1.2 em, so it
// draws the same number noticeably smaller. This reads those metrics from the
// font file the way libass does (OS/2 Windows metrics, else hhea, else OS/2
// typographic) and returns (ascender - descender) / units per em.
//
// For a collection (.ttc), the first font's metrics are used. Returns 1.0, the
// size as given, if the file can't be read or has no usable metrics.
double assFontSizeScale(const std::string& fontPath);

#endif
