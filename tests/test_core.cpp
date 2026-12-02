// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "Mover.h"
#include "Preprocess.h"
#include "Sidecar.h"
#include "Sources.h"
#include "TagFilter.h"
#include "TagModel.h"
#include "TallyDb.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

namespace {

void writeFile(const QString &path, const QByteArray &bytes)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write(bytes);
}

QString picture(const QString &path, QColor colour = Qt::red)
{
    QImage image(40, 30, QImage::Format_RGB32);
    image.fill(colour);
    image.save(path);
    return QFileInfo(path).canonicalFilePath();
}

// Unit vectors in 4 dimensions, near the axis `axis`.
std::vector<float> near(int axis, float off)
{
    std::vector<float> v(4, off);
    v[size_t(axis)] = 1.f;
    float n = 0;
    for (float x : v)
        n += x * x;
    for (float &x : v)
        x /= std::sqrt(n);
    return v;
}

} // namespace

class TestCore : public QObject
{
    Q_OBJECT
private slots:
    void sidecarPathIsBlairqts()
    {
        QCOMPARE(Sidecar::pathFor(QStringLiteral("/a/b/kot.jpg")), QStringLiteral("/a/b/.kot.jpg.txt"));
    }

    void sidecarMergeKeepsWhatIsThere()
    {
        QTemporaryDir dir;
        const QString image = dir.filePath(QStringLiteral("kot.jpg"));
        writeFile(Sidecar::pathFor(image), "b a");

        const auto r = Sidecar::merge(image, {QStringLiteral("a"), QStringLiteral("c"), QStringLiteral("c"),
                                              QStringLiteral(" "), QStringLiteral("two words")});
        QVERIFY(r.ok);
        QVERIFY(r.existed);
        QCOMPARE(r.added, 1);
        QCOMPARE(Sidecar::read(image), (QStringList{"b", "a", "c"}));
    }

    void sidecarMergeWritesNothingWhenNothingIsNew()
    {
        QTemporaryDir dir;
        const QString image = dir.filePath(QStringLiteral("kot.jpg"));
        const auto r = Sidecar::merge(image, {});
        QVERIFY(r.ok);
        QVERIFY(!r.existed);
        QVERIFY(!QFile::exists(Sidecar::pathFor(image)));

        const auto w = Sidecar::merge(image, {QStringLiteral("cat")});
        QVERIFY(w.ok);
        QCOMPARE(w.added, 1);
        QFile f(Sidecar::pathFor(image));
        QVERIFY(f.open(QIODevice::ReadOnly));
        QCOMPARE(f.readAll(), QByteArray("cat"));
    }

    void movingTakesTheTagsAlong()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath(QStringLiteral("from"));
        QDir(dir.path()).mkpath(QStringLiteral("library"));
        const QString from = picture(dir.filePath(QStringLiteral("from/kot.png")));
        writeFile(Sidecar::pathFor(from), "old");
        const QByteArray md5 = Preprocess::md5Of(from);
        // The name is taken in the library, and so is " (2)" by a tags file alone.
        picture(dir.filePath(QStringLiteral("library/kot.png")), Qt::green);
        writeFile(Sidecar::pathFor(dir.filePath(QStringLiteral("library/kot (2).png"))), "stale");

        const QString library = dir.filePath(QStringLiteral("library"));
        const Mover::Result r = Mover::move(from, library, {QStringLiteral("cat"), QStringLiteral("old")});
        QVERIFY2(r.ok, qPrintable(r.error));
        QVERIFY(!r.originalLeft);
        QCOMPARE(QFileInfo(r.newPath).fileName(), QStringLiteral("kot (3).png"));
        QCOMPARE(Preprocess::md5Of(r.newPath), md5);
        QCOMPARE(Sidecar::read(r.newPath), (QStringList{"old", "cat"}));
        QVERIFY(!QFile::exists(from));
        QVERIFY(!QFile::exists(Sidecar::pathFor(from)));

        // The same bytes under the same name: tags to that file, no second copy.
        const QString again = picture(dir.filePath(QStringLiteral("from/kot (3).png")));
        QCOMPARE(Preprocess::md5Of(again), md5);
        const Mover::Result s = Mover::move(again, library, {QStringLiteral("more")});
        QVERIFY2(s.ok, qPrintable(s.error));
        QCOMPARE(s.newPath, r.newPath);
        QCOMPARE(Sidecar::read(r.newPath), (QStringList{"old", "cat", "more"}));
        QCOMPARE(QDir(library).entryList(QDir::Files).size(), 2);

        // Into its own folder, or a file that is not there: nothing happens.
        QVERIFY(!Mover::move(r.newPath, library, {}).ok);
        QVERIFY(QFile::exists(r.newPath));
        QVERIFY(!Mover::move(from, library, {}).ok);
    }

    void metaTagsAreNotUsable()
    {
        const TagFilter filter;
        QVERIFY(filter.usable(QStringLiteral("cat_ears")));
        QVERIFY(!filter.usable(QStringLiteral("highres")));
        QVERIFY(!filter.usable(QStringLiteral("translation_request")));
        QVERIFY(!filter.usable(QStringLiteral("english_commentary")));
        QVERIFY(!filter.usable(QStringLiteral("pixiv_id")));
        QVERIFY(!filter.usable(QString()));
        // Patterns match whole tags only.
        QVERIFY(filter.usable(QStringLiteral("highres_cat")));
        // A broken pattern is left out, not everything.
        const TagFilter custom({QStringLiteral("("), QStringLiteral("foo")});
        QVERIFY(!custom.usable(QStringLiteral("foo")));
        QVERIFY(custom.usable(QStringLiteral("bar")));
    }

    void foldersGivePicturesWithTagsFiles()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath(QStringLiteral("sub"));
        const QString tagged = picture(dir.filePath(QStringLiteral("sub/a.png")));
        picture(dir.filePath(QStringLiteral("b.png")));
        writeFile(Sidecar::pathFor(tagged), "cat  dog\n");
        writeFile(dir.filePath(QStringLiteral("notes.txt")), "x");
        picture(dir.filePath(QStringLiteral(".hidden.png")));

        QCOMPARE(Sources::picturesIn(dir.path()).size(), 2);
        const auto pics = Sources::fromFolder(dir.path());
        QCOMPARE(pics.size(), 1);
        QCOMPARE(pics[0].path, tagged);
        QCOMPARE(pics[0].tags, (QStringList{"cat", "dog"}));
        QCOMPARE(pics[0].source, QStringLiteral("folder"));
    }

    void blairqtLibraryIsReadOnly()
    {
        QTemporaryDir dir;
        const QString a = picture(dir.filePath(QStringLiteral("a.png")));
        const QString b = picture(dir.filePath(QStringLiteral("b.png")));
        const QString dbPath = dir.filePath(QStringLiteral("library.sqlite3"));
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), QStringLiteral("make"));
            db.setDatabaseName(dbPath);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE posts (id INTEGER PRIMARY KEY, source TEXT, post_id TEXT,"
                                          " file_path TEXT, tags TEXT)")));
            const QStringList rows = {
                QStringLiteral("('Danbooru', '1', '%1', 'cat dog')").arg(a),
                QStringLiteral("('Local', 'abc', '%1', '')").arg(b),
                QStringLiteral("('Danbooru', '2', '%1', 'gone')").arg(dir.filePath(QStringLiteral("gone.png"))),
                QStringLiteral("('Danbooru', '3', '%1', 'video')").arg(dir.filePath(QStringLiteral("v.mp4"))),
            };
            for (const QString &row : rows)
                QVERIFY(q.exec(QStringLiteral("INSERT INTO posts (source, post_id, file_path, tags) VALUES ") + row));
            db.close();
        }
        QSqlDatabase::removeDatabase(QStringLiteral("make"));
        const QByteArray before = Preprocess::md5Of(dbPath);

        QString error;
        const auto pics = Sources::fromBlairqt(dbPath, &error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(pics.size(), 1);
        QCOMPARE(pics[0].path, a);
        QCOMPARE(pics[0].source, QStringLiteral("Danbooru"));
        QCOMPARE(Preprocess::md5Of(dbPath), before);

        Sources::fromBlairqt(dir.filePath(QStringLiteral("none.sqlite3")), &error);
        QVERIFY(!error.isEmpty());
        QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("none.sqlite3"))));
    }

    void escapedTagsAreUndone()
    {
        QCOMPARE(Sources::unescapeTag(QStringLiteral("baldur&#039;s_gate")), QStringLiteral("baldur's_gate"));
        QCOMPARE(Sources::unescapeTag(QStringLiteral("a&amp;b&quot;&#x41;&gt;")), QStringLiteral("a&b\"A>"));
        // Not an entity, a broken one, or one that would make a space: left as it is.
        QCOMPARE(Sources::unescapeTag(QStringLiteral("rock_&_roll")), QStringLiteral("rock_&_roll"));
        QCOMPARE(Sources::unescapeTag(QStringLiteral("&#0;x&nbsp;")), QStringLiteral("&#0;x&nbsp;"));
        QCOMPARE(Sources::unescapeTag(QStringLiteral("a&#32;b")), QStringLiteral("a&#32;b"));
        QCOMPARE(Sources::cleanTags({QStringLiteral("x&#039;"), QStringLiteral("x'"), QStringLiteral("y")}),
                 (QStringList{"x'", "y"}));
    }

    void combineKeepsTheFirst()
    {
        const QVector<TaggedPicture> a{{QStringLiteral("/x"), QStringLiteral("Danbooru"), {QStringLiteral("t")}}};
        const QVector<TaggedPicture> b{{QStringLiteral("/x"), QStringLiteral("folder"), {QStringLiteral("u")}},
                                       {QStringLiteral("/y"), QStringLiteral("folder"), {QStringLiteral("v")}}};
        const auto all = Sources::combine({a, b});
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].source, QStringLiteral("Danbooru"));
    }

    void tensorIsClipsPreprocessing()
    {
        QImage image(448, 300, QImage::Format_RGB32);
        image.fill(QColor(255, 0, 0));
        const auto t = Preprocess::toTensor(image);
        QCOMPARE(t.size(), size_t(3 * 224 * 224));
        const int plane = 224 * 224;
        QVERIFY(std::abs(t[0] - (1.0f - 0.48145466f) / 0.26862954f) < 1e-4f);
        QVERIFY(std::abs(t[plane] - (0.0f - 0.4578275f) / 0.26130258f) < 1e-4f);
        QVERIFY(std::abs(t[2 * plane + plane - 1] - (0.0f - 0.40821073f) / 0.27577711f) < 1e-4f);

        QTemporaryDir dir;
        const QString path = picture(dir.filePath(QStringLiteral("p.png")), Qt::blue);
        const auto loaded = Preprocess::load(path, true);
        QVERIFY(loaded.ok);
        QCOMPARE(loaded.md5, Preprocess::md5Of(path));
        QCOMPARE(loaded.thumb.size(), QSize(40, 30).scaled(Preprocess::kThumb, Preprocess::kThumb, Qt::KeepAspectRatio));
        QVERIFY(!Preprocess::load(dir.filePath(QStringLiteral("none.png")), false).ok);
    }

    void neighboursVote()
    {
        // Three pictures near axis 0 with "cat", one also "highres"; two near axis 1 with "dog".
        QVector<TaggedPicture> pics;
        std::vector<float> flat;
        auto add = [&](const QString &path, QStringList tags, int axis, float off) {
            pics.append({path, QStringLiteral("folder"), tags});
            const auto v = near(axis, off);
            flat.insert(flat.end(), v.begin(), v.end());
        };
        add(QStringLiteral("/a"), {"cat", "highres"}, 0, 0.1f);
        add(QStringLiteral("/b"), {"cat", "cat"}, 0, 0.2f);
        add(QStringLiteral("/c"), {"cat", "ears"}, 0, 0.15f);
        add(QStringLiteral("/d"), {"dog"}, 1, 0.1f);
        add(QStringLiteral("/e"), {"dog"}, 1, 0.2f);
        const TagModel model(pics, flat, 4, {"m1", "m2", "m3", "m4", "m5"});

        QCOMPARE(model.vocabulary().first(), (QPair<QString, int>(QStringLiteral("cat"), 3)));
        QCOMPARE(model.usableTags(1), (QStringList{"cat"}));

        TagModel::Params p;
        p.neighbours = 3;
        const auto q = near(0, 0.12f);
        const auto g = model.guess(q.data(), {}, -1, p);
        QCOMPARE(g.neighbours.size(), 3);
        QCOMPARE(g.duplicateOf, -1);
        QVERIFY(!g.tags.isEmpty());
        QCOMPARE(g.tags.first().tag, QStringLiteral("cat"));
        QVERIFY(std::abs(g.tags.first().confidence - 1.f) < 1e-5f);
        QCOMPARE(g.tags.first().support.size(), 3);
        for (const auto &s : g.tags) {
            QVERIFY(s.tag != QStringLiteral("highres"));
            QVERIFY(s.tag != QStringLiteral("dog"));
        }

        // Without itself.
        const auto self = model.guess(flat.data(), {}, 0, p);
        QVERIFY(!self.neighbours.contains(0));

        // The same bytes as a library picture: its tags, certain.
        const auto dupe = model.guess(q.data(), "m4", -1, p);
        QCOMPARE(dupe.duplicateOf, 3);
        QCOMPARE(dupe.tags.size(), 1);
        QCOMPARE(dupe.tags[0].tag, QStringLiteral("dog"));
        QCOMPARE(dupe.tags[0].confidence, 1.f);
        // ...unless it is that picture itself.
        QCOMPARE(model.guess(flat.data() + 12, "m4", 3, p).duplicateOf, -1);

        const auto trials = model.trials(200);
        QCOMPARE(trials.size(), 5);
        const auto quality = TagModel::quality(trials, 0.5f);
        QCOMPARE(quality.pictures, 5);
        QVERIFY(quality.precision > 0.5);
        QVERIFY(quality.recall > 0.5);
    }

    void cacheKeepsVectorsAndReviews()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("t.sqlite3"));
        {
            TallyDb db(path);
            QVERIFY2(db.isOpen(), qPrintable(db.error()));
            TallyDb::Vector v;
            v.size = 10;
            v.mtime = 20;
            v.md5 = "abc";
            v.values = {1.f, 2.f, 3.f};
            db.begin();
            db.putVector(QStringLiteral("/p"), QStringLiteral("m"), v);
            db.commit();
            db.putReview(QStringLiteral("/p"), {TallyDb::Reviewed, {"a", "b"}, {"c"}});
        }
        {
            // Reading the reviews of several pictures, then writing.
            TallyDb db(path);
            QCOMPARE(db.reviews({QStringLiteral("/x"), QStringLiteral("/y"), QStringLiteral("/p")}).size(), 1);
            // Nothing accepted or rejected: still kept.
            db.putReview(QStringLiteral("/x"), {TallyDb::Skipped, {}, {}});
            db.putReview(QStringLiteral("/y"), {TallyDb::Written, {"t"}, {}});
        }
        TallyDb db(path);
        QCOMPARE(db.reviews({QStringLiteral("/x"), QStringLiteral("/y")}).size(), 2);
        const auto vectors = db.vectors(QStringLiteral("m"));
        QCOMPARE(vectors.size(), 1);
        QCOMPARE(vectors[QStringLiteral("/p")].values, (std::vector<float>{1.f, 2.f, 3.f}));
        QCOMPARE(vectors[QStringLiteral("/p")].md5, QByteArray("abc"));
        QVERIFY(db.vectors(QStringLiteral("other")).isEmpty());
        const auto reviews = db.reviews({QStringLiteral("/q"), QStringLiteral("/p")});
        QCOMPARE(reviews.size(), 1);
        QCOMPARE(reviews[QStringLiteral("/p")].status, int(TallyDb::Reviewed));
        QCOMPARE(reviews[QStringLiteral("/p")].accepted, (QStringList{"a", "b"}));
        QCOMPARE(reviews[QStringLiteral("/p")].rejected, (QStringList{"c"}));
    }
};

QTEST_GUILESS_MAIN(TestCore)
#include "test_core.moc"
