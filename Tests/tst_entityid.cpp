#include "Models/EntityId.h"

#include <QTest>

using tempest::EntityId;

class TestEntityId : public QObject {
    Q_OBJECT
private slots:
    void createsDistinctRoundTrippingIds()
    {
        const EntityId a = EntityId::create();
        const EntityId b = EntityId::create();
        QVERIFY(a != b);
        QVERIFY(EntityId::fromString(a.toString()) == a);
    }

    void normalizesText()
    {
        const auto id = EntityId::fromString(QStringLiteral("{0190A0B0-1234-7ABC-8DEF-0123456789AB}"));
        QVERIFY(id);
        QCOMPARE(id->toString(), QStringLiteral("0190a0b0-1234-7abc-8def-0123456789ab"));
    }

    void rejectsInvalidText()
    {
        QVERIFY(!EntityId::fromString({}));
        QVERIFY(!EntityId::fromString(QStringLiteral("12345")));
        QVERIFY(!EntityId::fromString(QStringLiteral("00000000-0000-0000-0000-000000000000")));
    }
};

QTEST_APPLESS_MAIN(TestEntityId)
#include "tst_entityid.moc"
