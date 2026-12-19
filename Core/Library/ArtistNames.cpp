#include "ArtistNames.h"

#include <QRegularExpression>

namespace tempest {

QStringList separateArtists(const QStringList &names)
{
    static const QRegularExpression separator(
        QStringLiteral(R"(\s*;\s*|\s+/\s+|\s+(?:feat\.?|ft\.|featuring)\s+)"), QRegularExpression::CaseInsensitiveOption);
    QStringList parts = names;
    if (names.size() == 1)
        parts = names.first().split(separator);
    QStringList artists;
    for (const QString &part : std::as_const(parts)) {
        const QString name = part.trimmed();
        const bool known = std::ranges::any_of(artists, [&](const QString &artist) {
            return artist.compare(name, Qt::CaseInsensitive) == 0;
        });
        if (!name.isEmpty() && !known)
            artists.append(name);
    }
    return artists;
}

} // namespace tempest
