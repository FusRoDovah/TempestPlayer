#include "Migrator.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace tempest;

class TestDatabase : public QObject {
    Q_OBJECT

    static qint64 number(Database &db, const QString &sql)
    {
        Statement statement = db.prepare(sql);
        return statement.step() ? statement.integer(0) : -1;
    }

    static void addTrack(Database &db, const QString &id, const QString &title)
    {
        db.prepare(QStringLiteral("INSERT INTO entities(id, kind, created_at, updated_at) "
                                  "VALUES (?, 'track', 1, 1)")).bind(1, id).step();
        db.prepare(QStringLiteral("INSERT INTO tracks(id, title, sort_title) VALUES (?, ?, ?)"))
            .bind(1, id).bind(2, title).bind(3, title).step();
        db.prepare(QStringLiteral("INSERT INTO search_index VALUES (?, 'track', ?, '', '')"))
            .bind(1, id).bind(2, title).step();
    }

private slots:
    void createsSchemaAndReopens()
    {
        QTemporaryDir dir;
        // SQLite needs UTF-8 paths, so check one that is not ASCII.
        const QString path = dir.filePath(QStringLiteral("ライブラリ.db"));
        {
            Database db(path);
            migrate(db, builtInMigrations());
            QCOMPARE(schemaVersion(db), builtInMigrations().constLast().version);
            QCOMPARE(number(db, QStringLiteral("PRAGMA foreign_keys")), 1);
            addTrack(db, QStringLiteral("a"), QStringLiteral("Great Sage"));
        }
        QVERIFY(QFile::exists(path));
        Database db(path);
        migrate(db, builtInMigrations());
        QCOMPARE(number(db, QStringLiteral("SELECT count(*) FROM tracks")), 1);
        Statement mode = db.prepare(QStringLiteral("PRAGMA journal_mode"));
        QVERIFY(mode.step());
        QCOMPARE(mode.text(0), QStringLiteral("wal"));
    }

    void enforcesForeignKeysAndCascades()
    {
        Database db(QStringLiteral(":memory:"));
        migrate(db, builtInMigrations());
        QVERIFY_THROWS_EXCEPTION(DatabaseError,
            db.execute(QStringLiteral("INSERT INTO favorites(entity_id, created_at, updated_at) "
                                      "VALUES ('missing', 1, 1)")));
        addTrack(db, QStringLiteral("a"), QStringLiteral("x"));
        db.execute(QStringLiteral("DELETE FROM entities WHERE id = 'a'"));
        QCOMPARE(number(db, QStringLiteral("SELECT count(*) FROM tracks")), 0);
    }

    void findsJapaneseTitles()
    {
        Database db(QStringLiteral(":memory:"));
        migrate(db, builtInMigrations());
        addTrack(db, QStringLiteral("a"), QStringLiteral("転生したらスライムだった件"));
        Statement search = db.prepare(
            QStringLiteral("SELECT entity_id FROM search_index WHERE search_index MATCH ?"));
        search.bind(1, QStringLiteral("スライム"));
        QVERIFY(search.step());
        QCOMPARE(search.text(0), QStringLiteral("a"));
    }

    void uncommittedTransactionRollsBack()
    {
        Database db(QStringLiteral(":memory:"));
        db.execute(QStringLiteral("CREATE TABLE t(x)"));
        {
            Transaction transaction(db);
            db.execute(QStringLiteral("INSERT INTO t VALUES (1)"));
        }
        QCOMPARE(number(db, QStringLiteral("SELECT count(*) FROM t")), 0);
        {
            Transaction transaction(db);
            db.execute(QStringLiteral("INSERT INTO t VALUES (1)"));
            transaction.commit();
        }
        QCOMPARE(number(db, QStringLiteral("SELECT count(*) FROM t")), 1);
    }

    void failedUpgradeKeepsOldVersionAndBackup()
    {
        QTemporaryDir dir;
        const QString backup = dir.filePath(QStringLiteral("backup.db"));
        const Migration first{1, QStringLiteral("CREATE TABLE a(x); INSERT INTO a VALUES (42);")};
        const Migration second{2, QStringLiteral("CREATE TABLE b(x);")};
        const Migration broken{3, QStringLiteral("CREATE TABLE c(x); NOT SQL;")};

        Database db(dir.filePath(QStringLiteral("library.db")));
        migrate(db, {first}, backup);
        QVERIFY(!QFile::exists(backup)); // Nothing to back up in a new database.

        QVERIFY_THROWS_EXCEPTION(DatabaseError, migrate(db, {first, second, broken}, backup));
        QCOMPARE(schemaVersion(db), 2);
        QCOMPARE(number(db, QStringLiteral("SELECT count(*) FROM sqlite_master WHERE name = 'c'")), 0);

        Database saved(backup);
        QCOMPARE(schemaVersion(saved), 1);
        QCOMPARE(number(saved, QStringLiteral("SELECT x FROM a")), 42);
    }

    void refusesNewerDatabase()
    {
        Database db(QStringLiteral(":memory:"));
        db.execute(QStringLiteral("PRAGMA user_version = 999"));
        QVERIFY_THROWS_EXCEPTION(DatabaseError, migrate(db, builtInMigrations()));
        QCOMPARE(schemaVersion(db), 999);
    }
};

QTEST_GUILESS_MAIN(TestDatabase)
#include "tst_database.moc"
