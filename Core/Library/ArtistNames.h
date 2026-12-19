#pragma once

#include <QStringList>

namespace tempest {

/// The separate artists of a song. A list of several names is taken as it
/// is. One text is only split where that is unambiguous: at ";", " / " and
/// "feat.", "ft." or "featuring". Commas and "&" stay, because they are part
/// of names such as "Simon & Garfunkel" or "Earth, Wind & Fire".
QStringList separateArtists(const QStringList &names);

} // namespace tempest
