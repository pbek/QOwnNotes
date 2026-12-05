#include "test_savedpropertyview.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include "services/savedpropertyviewstore.h"
#include "utils/savedpropertyview.h"

namespace {
using View = Utils::SavedPropertyView;
using Record = SavedPropertyViewStore::Record;
using MergeResult = SavedPropertyViewStore::MergeResult;

class Database {
   public:
    explicit Database(const QString &name, const QString &path = QStringLiteral(":memory:"))
        : db(QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), name)) {
        db.setDatabaseName(path);
        db.open();
    }

    ~Database() {
        const auto name = db.connectionName();
        db.close();
        db = {};
        QSqlDatabase::removeDatabase(name);
    }

    QSqlDatabase db;
};
}    // namespace

void TestSavedPropertyView::filtersAndSort() {
    const Utils::NoteFrontMatter frontMatter(QStringLiteral(
        "---\nstatus: unread\npages: 10\ndue: 2026-12-05\nfavorite: true\n---\nBody"));
    View::Properties properties;
    for (const auto &property : frontMatter.properties()) properties.insert(property.key, property);
    using Op = View::Operator;
    using Type = View::Type;
    View view;
    view.columns = QStringList{QStringLiteral("status"), QStringLiteral("due")};
    view.filters = {
        {QStringLiteral("status"), Op::Equals, Type::Text, QStringLiteral("unread")},
        {QStringLiteral("pages"), Op::Greater, Type::Number, QStringLiteral("2")},
        {QStringLiteral("due"), Op::Less, Type::Date, QStringLiteral("2026-12-06")},
        {QStringLiteral("favorite"), Op::Equals, Type::Boolean, QStringLiteral("true")}};
    view.sortKey = QStringLiteral("pages");
    view.descending = true;
    View decoded;
    QVERIFY(View::fromJson(view.toJson(), decoded));
    QCOMPARE(decoded.toJson(), view.toJson());
    QVERIFY(decoded.matches(properties, true));
    QVERIFY(!decoded.matches(properties, false));
    QVERIFY(View().matches(properties, false));
    QVERIFY(View::compare(properties.value(QStringLiteral("pages")),
                          {QStringLiteral("pages"), Type::Number, QStringLiteral("2")}) > 0);
    properties[QStringLiteral("pages")].type = Type::Text;
    QVERIFY(!decoded.matches(properties, true));
    decoded.filters = {{QStringLiteral("pages"), Op::Exists, Type::Text, QString()}};
    QVERIFY(decoded.matches(properties, true));
    properties.remove(QStringLiteral("pages"));
    QVERIFY(!decoded.matches(properties, true));

    auto future = view.toJson();
    future.insert(QStringLiteral("version"), 2);
    QVERIFY(!View::fromJson(future, decoded));
}

void TestSavedPropertyView::optionalStorage() {
    using namespace SavedPropertyViewStore;
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    Database folder(QStringLiteral("saved_views_folder"),
                    directory.filePath(QStringLiteral("notes.sqlite")));
    QSqlQuery query(folder.db);
    QVERIFY(query.exec(QStringLiteral("CREATE TABLE appData (name TEXT PRIMARY KEY, value TEXT)")));
    QVERIFY(query.exec(QStringLiteral("INSERT INTO appData VALUES ('database_version', '16')")));
    QVERIFY(query.exec(QStringLiteral("CREATE TABLE tag (id INTEGER PRIMARY KEY, name TEXT)")));

    QVector<Record> records;
    QVERIFY(load(folder.db, records));
    QVERIFY(records.isEmpty());
    QVERIFY(!folder.db.tables().contains(QStringLiteral("savedPropertyView")));
    const Record original{QStringLiteral("uuid"), QStringLiteral("Unread books"), QByteArray("{}")};
    QVERIFY(insert(folder.db, original));
    QVERIFY(!insert(folder.db, original));
    QVERIFY(
        query.exec(QStringLiteral("SELECT value FROM appData WHERE name = 'database_version'")));
    QVERIFY(query.next());
    QCOMPARE(query.value(0).toString(), QStringLiteral("16"));
    query.finish();
    folder.db.close();
    {
        // A separate writer can still update the version-16 tag tables.
        Database tagWriter(QStringLiteral("saved_views_tag_writer"), folder.db.databaseName());
        QVERIFY(
            QSqlQuery(tagWriter.db).exec(QStringLiteral("INSERT INTO tag VALUES (1, 'books')")));
    }
    QVERIFY(folder.db.open());
    QVERIFY(load(folder.db, records));
    QCOMPARE(records.size(), 1);
    QCOMPARE(records.first().definition, original.definition);
    auto changed = original;
    changed.name = QStringLiteral("Finished books");
    QVERIFY(update(folder.db, original, changed));
    QVERIFY(!update(folder.db, original, original));
    QVERIFY(load(folder.db, records));
    QCOMPARE(records.first().name, changed.name);
}

void TestSavedPropertyView::mergePreservesDivergence() {
    using namespace SavedPropertyViewStore;
    Database target(QStringLiteral("saved_views_target"));
    Database source(QStringLiteral("saved_views_source"));
    const Record original{QStringLiteral("a"), QStringLiteral("Reading"), QByteArray("{}")};
    const Record other{QStringLiteral("b"), QStringLiteral("Other"), QByteArray("{\"version\":2}")};
    QVERIFY(insert(source.db, original));
    QCOMPARE(merge(target.db, source.db), MergeResult::Merged);
    QCOMPARE(merge(target.db, source.db), MergeResult::Merged);
    auto deleted = original;
    deleted.deleted = true;
    deleted.name = QStringLiteral("");
    deleted.definition = QByteArray("");
    QVERIFY(update(target.db, original, deleted));
    QVERIFY(insert(source.db, other));
    QCOMPARE(merge(target.db, source.db), MergeResult::Diverged);
    QVector<Record> records;
    QVERIFY(load(target.db, records));
    QCOMPARE(records.size(), 2);
    QVERIFY(records.first().deleted);
    QCOMPARE(records.last().definition, other.definition);
    QVERIFY(load(source.db, records));
    QCOMPARE(records.size(), 2);
    QVERIFY(!records.last().deleted);
}
