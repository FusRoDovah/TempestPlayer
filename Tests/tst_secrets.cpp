#include "CredentialManagerStore.h"

#include <QTest>
#include <QUuid>

using namespace tempest;

// Uses the real Windows Credential Manager under a unique test name and
// removes what it wrote.
class TestSecrets : public QObject {
    Q_OBJECT

    const QString m_key = QStringLiteral("token");
    CredentialManagerStore m_store{QStringLiteral("TempestPlayerTest-")
                                   + QUuid::createUuid().toString(QUuid::WithoutBraces)};

private slots:
    void cleanup() { m_store.remove(m_key); }

    void storesReplacesAndDeletes()
    {
        QCOMPARE(m_store.read(m_key).status, SecretStatus::NotFound);
        QCOMPARE(m_store.write(m_key, QStringLiteral("first")), SecretStatus::Ok);
        QCOMPARE(m_store.write(m_key, QStringLiteral("zweiter 秘密")), SecretStatus::Ok);
        const SecretReadResult result = m_store.read(m_key);
        QCOMPARE(result.status, SecretStatus::Ok);
        QCOMPARE(result.value, QStringLiteral("zweiter 秘密"));

        QCOMPARE(m_store.remove(m_key), SecretStatus::Ok);
        QCOMPARE(m_store.read(m_key).status, SecretStatus::NotFound);
        QCOMPARE(m_store.remove(m_key), SecretStatus::NotFound);
    }

    void enforcesTheSizeLimit()
    {
        QCOMPARE(m_store.write(m_key, QString(2560, u'a')), SecretStatus::Ok);
        QCOMPARE(m_store.read(m_key).value.size(), 2560);
        QCOMPARE(m_store.write(m_key, QString(2561, u'a')), SecretStatus::TooLarge);
    }
};

QTEST_GUILESS_MAIN(TestSecrets)
#include "tst_secrets.moc"
