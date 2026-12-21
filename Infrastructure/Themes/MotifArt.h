#pragma once

#include "Themes/IThemeSource.h"

#include <QByteArray>
#include <QImage>
#include <QList>
#include <QSize>

namespace tempest::motif {

/// The background art of a theme (motif.svg), in parts that QML can draw and move.
///
/// The web apps animate the art with CSS classes of the motif library (tm-spin, tm-slime, ...).
/// Qt draws SVG still, so the art is split: one still part with everything that does not move,
/// then one part per moving element, each drawn alone, with the point it turns around. QML
/// (ThemeArt.qml) moves the parts like the CSS animations would.
///
/// The SVG is rebuilt with only the elements, attributes and classes of the motif allowlist
/// (TempestThemes schema/motif-allowlist.json), as every Tempest app does: nothing else can get
/// through, no scripts, styles, pictures, files or links. Art that is not allowed gives no parts.
/// As in a browser, an animation that moves an element replaces the element's own transform,
/// and one that fades it replaces its own opacity. Needs a QGuiApplication; without one: no parts.
QList<MotifPart> split(const QByteArray &svg);

/// Draws one part at the given size (the size of its box, in pixels).
QImage render(const MotifPart &part, const QSize &size);

/// What the allowlist allows, for the tests.
QStringList allowedElements();
QStringList allowedAttributes();
QStringList animationClasses();

} // namespace tempest::motif
