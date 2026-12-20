#pragma once

#include "Library/ITagWriter.h"

namespace tempest {

/// Works on a hidden copy next to the file and puts it in the file's place
/// once it is complete and was read back without a difference.
class TagWriter final : public ITagWriter {
public:
    TagWriteResult writeTags(const QString &path, const TagChanges &changes) override;
    QByteArray prepareCover(const QString &path) override;
};

} // namespace tempest
