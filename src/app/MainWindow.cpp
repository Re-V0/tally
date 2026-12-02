// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#include "MainWindow.h"

#include "Appearance.h"
#include "Paths.h"
#include "Preprocess.h"
#include "SettingsDialog.h"
#include "Mover.h"
#include "Sidecar.h"
#include "TagFilter.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QCompleter>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QImageReader>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QSlider>
#include <QSplitter>
#include <QStatusBar>
#include <QStringListModel>
#include <QThread>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace {

const QString kThreshold = QStringLiteral("guess/threshold");
const QString kConfident = QStringLiteral("guess/confident");
const QString kLastFolder = QStringLiteral("review/lastFolder");

QStringList sorted(const QSet<QString> &set)
{
    QStringList out(set.begin(), set.end());
    out.sort();
    return out;
}

// The accepted tags of a picture: the guessed ones by confidence, then the
// ones the user added.
QStringList ordered(const ReviewModel::Item &item)
{
    QStringList out;
    for (const TagModel::Suggestion &s : item.guess.tags) {
        if (item.accepted.contains(s.tag))
            out.append(s.tag);
    }
    QStringList extra;
    for (const QString &tag : item.accepted) {
        if (!out.contains(tag))
            extra.append(tag);
    }
    extra.sort();
    return out + extra;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    m_db = std::make_unique<TallyDb>(Paths::cacheDatabase());
    m_model = new ReviewModel(this);
    buildUi();

    m_thread = new QThread(this);
    m_engine = new Engine(Paths::cacheDatabase(), Paths::clipModel());
    m_engine->moveToThread(m_thread);
    connect(m_thread, &QThread::finished, m_engine, &QObject::deleteLater);
    connect(m_engine, &Engine::progress, this, &MainWindow::onProgress);
    connect(m_engine, &Engine::learnt, this, &MainWindow::onLearnt);
    connect(m_engine, &Engine::scanned, this, &MainWindow::onScanned);
    connect(m_engine, &Engine::failed, this, &MainWindow::onFailed);
    connect(m_engine, &Engine::scanFinished, this, [this](const QString &, int pictures) {
        setBusy(false);
        m_status->setText(pictures < 0 ? tr("Stopped.") : tr("Pictures in the folder: %1").arg(pictures));
        updateCounts();
    });
    m_thread->start();

    QSettings s;
    restoreGeometry(s.value(QStringLiteral("window/geometry")).toByteArray());
    QTimer::singleShot(0, this, &MainWindow::startLearning);
}

MainWindow::~MainWindow()
{
    if (m_engine)
        m_engine->cancel();
    m_thread->quit();
    m_thread->wait();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings().setValue(QStringLiteral("window/geometry"), saveGeometry());
    m_engine->cancel();
    QMainWindow::closeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    showPreview();
}

void MainWindow::buildUi()
{
    QSettings s;
    auto *bar = addToolBar(tr("Main"));
    bar->setMovable(false);
    bar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_openAction = bar->addAction(tr("Open folder…"), this, &MainWindow::chooseFolder);
    m_openAction->setShortcut(QKeySequence::Open);
    m_learnAction = bar->addAction(tr("Learn again"), this, &MainWindow::startLearning);
    m_learnAction->setShortcut(QKeySequence::Refresh);
    m_learnAction->setToolTip(tr("Read the library again: for pictures added to it or tags changed (F5)"));
    bar->addAction(tr("Settings…"), this, &MainWindow::openSettings);

    // Theme and language: TALLY's own, the system's, or B.LAIR_QT's.
    auto *look = new QToolButton(this);
    look->setText(tr("Appearance"));
    look->setPopupMode(QToolButton::InstantPopup);
    auto *lookMenu = new QMenu(look);
    look->setMenu(lookMenu);
    bar->addWidget(look);
    QMenu *themes = lookMenu->addMenu(tr("Theme"));
    auto *themeGroup = new QActionGroup(themes);
    auto addTheme = [themes, themeGroup](const QString &code, const QString &name) {
        QAction *a = themes->addAction(name, [code] { Appearance::setTheme(code); });
        a->setCheckable(true);
        a->setChecked(code == Appearance::theme());
        themeGroup->addAction(a);
    };
    addTheme(QString(), tr("As the system"));
    addTheme(Appearance::kAsBlairqt, tr("As B.LAIR_QT"));
    themes->addSeparator();
    for (const QString &name : Appearance::themeNames())
        addTheme(name, name);
    QMenu *languages = lookMenu->addMenu(tr("Language"));
    auto *languageGroup = new QActionGroup(languages);
    auto addLanguage = [this, languages, languageGroup](const QString &code, const QString &name) {
        QAction *a = languages->addAction(name, this, [this, code] {
            Appearance::setLanguage(code);
            QMessageBox::information(this, tr("Language"), tr("The language changes when TALLY starts again."));
        });
        a->setCheckable(true);
        a->setChecked(code == Appearance::language());
        languageGroup->addAction(a);
    };
    addLanguage(QString(), tr("As the system"));
    addLanguage(Appearance::kAsBlairqt, tr("As B.LAIR_QT"));
    languages->addSeparator();
    for (const auto &[code, name] : Appearance::languages())
        addLanguage(code, name);
    bar->addSeparator();

    auto slider = [&](int value, QLabel *&label, const QString &tip) {
        auto *sl = new QSlider(Qt::Horizontal, this);
        sl->setRange(5, 100);
        sl->setSingleStep(5);
        sl->setPageStep(10);
        sl->setValue(value);
        sl->setFixedWidth(130);
        sl->setToolTip(tip);
        label = new QLabel(this);
        label->setMinimumWidth(label->fontMetrics().horizontalAdvance(QStringLiteral("Tick from 100% ")));
        bar->addWidget(label);
        bar->addWidget(sl);
        return sl;
    };
    m_threshold = slider(s.value(kThreshold, 35).toInt(), m_thresholdLabel,
                         tr("Tags are shown when at least this share of the similar pictures has them."));
    bar->addSeparator();
    m_confident = slider(s.value(kConfident, 70).toInt(), m_confidentLabel,
                         tr("Tags this sure are ticked already when you first look at a picture."));
    bar->addSeparator();
    m_saveAction = bar->addAction(tr("Write tags files…"), this, &MainWindow::saveTags);
    m_saveAction->setShortcut(QKeySequence::Save);
    m_saveAction->setToolTip(tr("Write the accepted tags of the reviewed pictures next to them, for B.LAIR_QT's import (Ctrl+S)"));
    m_moveAction = bar->addAction(tr("Move to B.LAIR_QT's folder…"), this, &MainWindow::addToBlairqt);
    m_moveAction->setToolTip(tr("Move the reviewed pictures with their tags into B.LAIR_QT's folder and take them out of "
                                "this one; B.LAIR_QT's import then indexes them where they are, without a copy"));

    auto onSlider = [this] {
        m_thresholdLabel->setText(tr("Show from %1%").arg(m_threshold->value()));
        m_confidentLabel->setText(tr("Tick from %1%").arg(m_confident->value()));
        QSettings st;
        st.setValue(kThreshold, m_threshold->value());
        st.setValue(kConfident, m_confident->value());
        updateQuality();
        fillTags();
    };
    connect(m_threshold, &QSlider::valueChanged, this, onSlider);
    connect(m_confident, &QSlider::valueChanged, this, onSlider);
    m_thresholdLabel->setText(tr("Show from %1%").arg(m_threshold->value()));
    m_confidentLabel->setText(tr("Tick from %1%").arg(m_confident->value()));

    auto *split = new QSplitter(Qt::Horizontal, this);

    // Left: the folder's pictures.
    auto *left = new QWidget(split);
    auto *leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    m_grid = new QListView(left);
    m_grid->setModel(m_model);
    m_grid->setItemDelegate(new ReviewDelegate(m_grid));
    m_grid->setViewMode(QListView::IconMode);
    m_grid->setResizeMode(QListView::Adjust);
    m_grid->setMovement(QListView::Static);
    m_grid->setUniformItemSizes(true);
    m_grid->setSpacing(4);
    m_grid->setSelectionMode(QAbstractItemView::ExtendedSelection);
    leftLayout->addWidget(m_grid);
    auto *bulk = new QPushButton(tr("Accept the ticked tags of the selected pictures"), left);
    bulk->setToolTip(tr("Marks every selected picture reviewed with the tags that are sure enough (Tick from)."));
    connect(bulk, &QPushButton::clicked, this, &MainWindow::acceptConfidentForSelected);
    leftLayout->addWidget(bulk);
    m_counts = new QLabel(left);
    leftLayout->addWidget(m_counts);
    connect(m_grid->selectionModel(), &QItemSelectionModel::currentChanged, this, &MainWindow::showCurrent);

    // Right: the picture under review.
    auto *right = new QWidget(split);
    auto *rl = new QVBoxLayout(right);
    m_quality = new QLabel(right);
    m_quality->setWordWrap(true);
    rl->addWidget(m_quality);
    m_fileLabel = new QLabel(right);
    m_fileLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    rl->addWidget(m_fileLabel);
    m_preview = new QLabel(right);
    m_preview->setAlignment(Qt::AlignCenter);
    m_preview->setMinimumSize(280, 240);
    m_preview->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
    rl->addWidget(m_preview, 3);
    m_warning = new QLabel(right);
    m_warning->setWordWrap(true);
    m_warning->setStyleSheet(QStringLiteral("QLabel { padding: 4px; border-radius: 3px; background: rgba(230, 160, 40, 60); }"));
    m_warning->hide();
    rl->addWidget(m_warning);

    rl->addWidget(new QLabel(tr("Tags (ticked ones are written):"), right));
    m_tags = new QListWidget(right);
    m_tags->setToolTip(tr("Space ticks or unticks. Selecting a tag marks the similar pictures that have it."));
    rl->addWidget(m_tags, 2);
    connect(m_tags, &QListWidget::itemChanged, this, &MainWindow::onTagChanged);
    connect(m_tags, &QListWidget::itemSelectionChanged, this, &MainWindow::onTagSelected);

    auto *addRow = new QHBoxLayout;
    m_addTag = new QLineEdit(right);
    m_addTag->setPlaceholderText(tr("Add a tag (to every selected picture)…"));
    auto *completer = new QCompleter(new QStringListModel(m_addTag), m_addTag);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    completer->setFilterMode(Qt::MatchContains);
    completer->setModelSorting(QCompleter::UnsortedModel);
    m_addTag->setCompleter(completer);
    auto *addButton = new QPushButton(tr("Add"), right);
    addRow->addWidget(m_addTag);
    addRow->addWidget(addButton);
    rl->addLayout(addRow);
    connect(m_addTag, &QLineEdit::returnPressed, this, &MainWindow::addTag);
    connect(addButton, &QPushButton::clicked, this, &MainWindow::addTag);

    rl->addWidget(new QLabel(tr("The most similar pictures of your library:"), right));
    m_neighbours = new QListWidget(right);
    m_neighbours->setViewMode(QListView::IconMode);
    m_neighbours->setFlow(QListView::LeftToRight);
    m_neighbours->setWrapping(false);
    m_neighbours->setIconSize(QSize(80, 80));
    m_neighbours->setFixedHeight(112);
    m_neighbours->setSelectionMode(QAbstractItemView::MultiSelection);
    m_neighbours->setFocusPolicy(Qt::NoFocus);
    rl->addWidget(m_neighbours);

    auto *buttons = new QHBoxLayout;
    auto *prev = new QPushButton(tr("◀ Previous"), right);
    prev->setToolTip(tr("Alt+Left"));
    m_skipButton = new QPushButton(tr("Skip"), right);
    m_skipButton->setToolTip(tr("Leave this picture without tags (Ctrl+Shift+Enter)"));
    m_doneButton = new QPushButton(tr("Done ▶"), right);
    m_doneButton->setToolTip(tr("Accept the ticked tags and go on (Ctrl+Enter)"));
    m_doneButton->setDefault(true);
    buttons->addWidget(prev);
    buttons->addStretch();
    buttons->addWidget(m_skipButton);
    buttons->addWidget(m_doneButton);
    rl->addLayout(buttons);
    connect(prev, &QPushButton::clicked, this, [this] { step(-1); });
    connect(m_skipButton, &QPushButton::clicked, this, &MainWindow::markSkipped);
    connect(m_doneButton, &QPushButton::clicked, this, &MainWindow::markDone);

    auto shortcut = [this](const QKeySequence &keys, auto slot) {
        auto *sc = new QShortcut(keys, this);
        sc->setContext(Qt::WindowShortcut);
        connect(sc, &QShortcut::activated, this, slot);
    };
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), &MainWindow::markDone);
    shortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), &MainWindow::markDone);
    shortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Return), &MainWindow::markSkipped);
    shortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Enter), &MainWindow::markSkipped);
    shortcut(QKeySequence(Qt::ALT | Qt::Key_Right), [this] { step(1); });
    shortcut(QKeySequence(Qt::ALT | Qt::Key_Left), [this] { step(-1); });

    split->addWidget(left);
    split->addWidget(right);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    setCentralWidget(split);

    m_status = new QLabel(this);
    m_progress = new QProgressBar(this);
    m_progress->setMaximumWidth(260);
    m_progress->hide();
    m_stop = new QPushButton(tr("Stop"), this);
    m_stop->hide();
    connect(m_stop, &QPushButton::clicked, this, [this] { m_engine->cancel(); });
    statusBar()->addWidget(m_status, 1);
    statusBar()->addPermanentWidget(m_progress);
    statusBar()->addPermanentWidget(m_stop);
    resize(1280, 820);
    showCurrent();
}

void MainWindow::setBusy(bool busy)
{
    m_busy = busy;
    m_openAction->setEnabled(!busy);
    m_learnAction->setEnabled(!busy);
    m_saveAction->setEnabled(!busy);
    m_moveAction->setEnabled(!busy);
    m_progress->setVisible(busy);
    m_stop->setVisible(busy);
    if (!busy)
        m_progress->setRange(0, 1);
}

void MainWindow::startLearning()
{
    if (m_busy)
        return;
    if (Paths::clipModel().isEmpty()) {
        m_status->setText(tr("The CLIP model is missing."));
        QMessageBox::warning(
            this, tr("CLIP model missing"),
            tr("TALLY compares pictures with OpenAI's CLIP, which it cannot find.\n\n"
               "Put %1 into:\n%2\n\nand start TALLY again. tools/export_clip_onnx.py makes it from "
               "OpenAI's ViT-B-32.pt.")
                .arg(QString::fromLatin1(Paths::kClipModelFile), Paths::clipModelHome()));
        return;
    }
    QSettings s;
    Engine::LearnOptions options;
    options.useBlairqt = s.value(QStringLiteral("learn/useBlairqt"), true).toBool();
    options.blairqtDatabase = s.value(QStringLiteral("learn/blairqtDatabase"), Paths::blairqtLibrary()).toString();
    options.folders = s.value(QStringLiteral("learn/folders")).toStringList();
    options.metaPatterns = s.value(QStringLiteral("learn/metaPatterns"), TagFilter::defaultPatterns()).toStringList();
    options.neighbours = s.value(QStringLiteral("guess/neighbours"), 10).toInt();
    if ((!options.useBlairqt || options.blairqtDatabase.isEmpty()) && options.folders.isEmpty()) {
        m_status->setText(tr("Nothing to learn from: choose B.LAIR_QT's library or folders in the settings."));
        return;
    }
    setBusy(true);
    QMetaObject::invokeMethod(m_engine, [engine = m_engine, options] { engine->learn(options); }, Qt::QueuedConnection);
}

void MainWindow::onLearnt(std::shared_ptr<const TagModel> model, const QVector<TagModel::Trial> &trials,
                          const Engine::LearnReport &report)
{
    setBusy(false);
    m_tagModel = std::move(model);
    m_trials = trials;
    m_model->setTagModel(m_tagModel);

    QStringList vocabulary;
    for (const auto &[tag, count] : m_tagModel->vocabulary())
        vocabulary.append(tag);
    static_cast<QStringListModel *>(m_addTag->completer()->model())->setStringList(vocabulary);

    QString text = tr("Learnt from %1 tagged pictures (%2 of B.LAIR_QT, %3 from folders); %4 read now, the rest remembered.")
                       .arg(report.pictures)
                       .arg(report.fromBlairqt)
                       .arg(report.fromFolders)
                       .arg(report.computed);
    if (report.unreadable)
        text += QLatin1Char(' ') + tr("Unreadable: %1.").arg(report.unreadable);
    if (!report.blairqtError.isEmpty())
        text += QLatin1Char(' ') + tr("B.LAIR_QT's library could not be read: %1").arg(report.blairqtError);
    m_status->setText(text);
    updateQuality();
    showCurrent();

    if (report.pictures == 0) {
        QMessageBox::information(this, tr("Nothing to learn from"),
                                 tr("No tagged pictures were found. Check the settings: B.LAIR_QT's library or "
                                    "folders with tags files."));
        return;
    }
    if (m_folder.isEmpty()) {
        const QString last = QSettings().value(kLastFolder).toString();
        if (!last.isEmpty() && QFileInfo(last).isDir())
            openFolder(last);
    }
}

void MainWindow::onScanned(const QVector<Engine::Scanned> &batch)
{
    QStringList paths;
    for (const auto &s : batch)
        paths.append(s.path);
    const QHash<QString, TallyDb::Review> reviews = m_db->reviews(paths);
    QVector<ReviewModel::Item> items;
    for (const auto &s : batch) {
        ReviewModel::Item it;
        it.path = s.path;
        it.thumb = QPixmap::fromImage(s.thumb);
        it.md5 = s.md5;
        it.vector = s.vector;
        it.error = s.error;
        const auto r = reviews.constFind(s.path);
        if (r != reviews.cend()) {
            it.status = r->status;
            it.accepted = QSet<QString>(r->accepted.begin(), r->accepted.end());
            it.rejected = QSet<QString>(r->rejected.begin(), r->rejected.end());
            it.started = true;
        }
        items.append(std::move(it));
    }
    const bool first = m_model->size() == 0;
    m_model->append(std::move(items));
    if (first && m_model->size() > 0)
        m_grid->setCurrentIndex(m_model->index(0));
    updateCounts();
}

void MainWindow::onProgress(const QString &what, int done, int total)
{
    m_status->setText(what);
    m_progress->setRange(0, total);
    m_progress->setValue(done);
}

void MainWindow::onFailed(const QString &message)
{
    setBusy(false);
    m_status->setText(message);
    if (message != tr("Stopped."))
        QMessageBox::warning(this, QStringLiteral("TALLY"), message);
}

void MainWindow::chooseFolder()
{
    const QString dir = QFileDialog::getExistingDirectory(this, tr("Folder with pictures to tag"),
                                                          m_folder.isEmpty() ? QDir::homePath() : m_folder);
    if (!dir.isEmpty())
        openFolder(dir);
}

void MainWindow::openFolder(const QString &folder)
{
    if (m_busy)
        return;
    m_folder = folder;
    QSettings().setValue(kLastFolder, folder);
    setWindowTitle(QDir::toNativeSeparators(folder));
    m_model->clear();
    showCurrent();
    setBusy(true);
    QMetaObject::invokeMethod(m_engine, [engine = m_engine, folder] { engine->scan(folder); }, Qt::QueuedConnection);
}

void MainWindow::openSettings()
{
    SettingsDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted && !m_busy)
        startLearning();
}

int MainWindow::currentRow() const
{
    const QModelIndex i = m_grid->currentIndex();
    return i.isValid() ? i.row() : -1;
}

QList<int> MainWindow::selectedRows() const
{
    QList<int> rows;
    for (const QModelIndex &i : m_grid->selectionModel()->selectedIndexes())
        rows.append(i.row());
    if (rows.isEmpty() && currentRow() >= 0)
        rows.append(currentRow());
    std::sort(rows.begin(), rows.end());
    return rows;
}

float MainWindow::threshold() const
{
    return m_threshold->value() / 100.f;
}

float MainWindow::confident() const
{
    return m_confident->value() / 100.f;
}

void MainWindow::store(int row)
{
    const ReviewModel::Item &it = m_model->item(row);
    m_db->putReview(it.path, {it.status, sorted(it.accepted), sorted(it.rejected)});
    m_model->changed(row);
}

void MainWindow::showCurrent()
{
    const int row = currentRow();
    const bool has = row >= 0;
    m_doneButton->setEnabled(has);
    m_skipButton->setEnabled(has);
    m_addTag->setEnabled(has);
    if (has) {
        ReviewModel::Item &it = m_model->item(row);
        if (m_tagModel)
            m_model->start(it, confident());
        m_fileLabel->setText(QDir::toNativeSeparators(it.path));

        QString warning;
        if (!it.error.isEmpty()) {
            warning = tr("This picture cannot be read: %1").arg(it.error);
        } else if (!m_tagModel) {
            warning = tr("Still learning from the library…");
        } else if (it.inLibrary >= 0) {
            warning = tr("This file is already in B.LAIR_QT's library: importing it will not change its tags there.");
        } else if (it.guess.duplicateOf >= 0) {
            const TaggedPicture &dupe = m_tagModel->picture(it.guess.duplicateOf);
            warning = dupe.source == QStringLiteral("Local")
                          ? tr("The same file is already in B.LAIR_QT's library (imported from disk): the import "
                               "will skip it. The tags below are that copy's.")
                          : tr("The same file is already in B.LAIR_QT's library, downloaded from %1: importing it "
                               "adds a second copy. The tags below are that copy's.")
                                .arg(dupe.source);
        }
        m_warning->setText(warning);
        m_warning->setVisible(!warning.isEmpty());
    } else {
        m_fileLabel->clear();
        m_warning->hide();
    }
    showPreview();
    fillTags();
    fillNeighbours();
}

void MainWindow::showPreview()
{
    const int row = currentRow();
    if (row < 0 || !m_preview) {
        if (m_preview)
            m_preview->clear();
        return;
    }
    QImageReader reader(m_model->item(row).path);
    reader.setAutoTransform(true);
    QSize size = reader.size();
    if (reader.transformation() & QImageIOHandler::TransformationRotate90)
        size.transpose();
    const QSize box = m_preview->size();
    if (size.isValid() && (size.width() > box.width() || size.height() > box.height())) {
        QSize target = size.scaled(box, Qt::KeepAspectRatio);
        if (reader.transformation() & QImageIOHandler::TransformationRotate90)
            target.transpose();
        reader.setScaledSize(target);
    }
    const QImage image = reader.read();
    m_preview->setPixmap(image.isNull() ? m_model->item(row).thumb : QPixmap::fromImage(image));
}

void MainWindow::fillTags()
{
    m_filling = true;
    m_tags->clear();
    const int row = currentRow();
    if (row >= 0) {
        const ReviewModel::Item &it = m_model->item(row);
        QSet<QString> shown;
        const int voters = int(it.guess.neighbours.size());
        for (const TagModel::Suggestion &s : it.guess.tags) {
            if (s.confidence < threshold() && !it.accepted.contains(s.tag))
                continue;
            shown.insert(s.tag);
            auto *item = new QListWidgetItem(
                QStringLiteral("%1   %2%").arg(s.tag).arg(int(std::lround(s.confidence * 100))), m_tags);
            item->setData(Qt::UserRole, s.tag);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(it.accepted.contains(s.tag) ? Qt::Checked : Qt::Unchecked);
            item->setToolTip(it.guess.duplicateOf >= 0
                                 ? tr("The same file in the library has it.")
                                 : tr("%1 of the %2 most similar pictures have it.").arg(s.support.size()).arg(voters));
        }
        for (const QString &tag : sorted(it.accepted)) {
            if (shown.contains(tag))
                continue;
            auto *item = new QListWidgetItem(tr("%1   (added)").arg(tag), m_tags);
            item->setData(Qt::UserRole, tag);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Checked);
        }
        if (m_tags->count() == 0 && m_tagModel && it.error.isEmpty()) {
            auto *item = new QListWidgetItem(tr("No tag is sure enough. Lower \"Show from\" or add tags by hand."), m_tags);
            item->setFlags(Qt::NoItemFlags);
        }
    }
    m_filling = false;
}

QPixmap MainWindow::libraryThumb(const QString &path)
{
    if (QPixmap *hit = m_thumbs.object(path))
        return *hit;
    const QPixmap pix = QPixmap::fromImage(Preprocess::thumbnail(path, 80));
    m_thumbs.insert(path, new QPixmap(pix));
    return pix;
}

void MainWindow::fillNeighbours()
{
    m_neighbours->clear();
    const int row = currentRow();
    if (row < 0 || !m_tagModel)
        return;
    const ReviewModel::Item &it = m_model->item(row);
    for (int j = 0; j < it.guess.neighbours.size(); ++j) {
        const int i = it.guess.neighbours[j];
        const TaggedPicture &p = m_tagModel->picture(i);
        auto *item = new QListWidgetItem(QIcon(libraryThumb(p.path)), QString(), m_neighbours);
        item->setData(Qt::UserRole, i);
        item->setToolTip(QStringLiteral("%1\n%2 · %3%\n\n%4")
                             .arg(QDir::toNativeSeparators(p.path), p.source)
                             .arg(int(std::lround(it.guess.similarity[j] * 100)))
                             .arg(m_tagModel->usableTags(i).join(QLatin1Char(' '))));
    }
}

void MainWindow::onTagSelected()
{
    const int row = currentRow();
    if (row < 0)
        return;
    const QList<QListWidgetItem *> selected = m_tags->selectedItems();
    QSet<int> support;
    if (!selected.isEmpty()) {
        const QString tag = selected.first()->data(Qt::UserRole).toString();
        for (const TagModel::Suggestion &s : m_model->item(row).guess.tags) {
            if (s.tag == tag)
                support = QSet<int>(s.support.begin(), s.support.end());
        }
    }
    for (int k = 0; k < m_neighbours->count(); ++k) {
        QListWidgetItem *item = m_neighbours->item(k);
        item->setSelected(support.contains(item->data(Qt::UserRole).toInt()));
    }
}

void MainWindow::onTagChanged(QListWidgetItem *item)
{
    const int row = currentRow();
    if (m_filling || row < 0)
        return;
    ReviewModel::Item &it = m_model->item(row);
    const QString tag = item->data(Qt::UserRole).toString();
    it.started = true;
    if (item->checkState() == Qt::Checked) {
        it.accepted.insert(tag);
        it.rejected.remove(tag);
    } else {
        it.accepted.remove(tag);
        it.rejected.insert(tag);
    }
    if (it.status == TallyDb::Written || it.status == TallyDb::Skipped)
        it.status = TallyDb::Reviewed;
    store(row);
    updateCounts();
}

void MainWindow::addTag()
{
    QString tag = m_addTag->text().trimmed();
    tag.replace(QLatin1Char(' '), QLatin1Char('_'));
    if (tag.isEmpty())
        return;
    for (int row : selectedRows()) {
        ReviewModel::Item &it = m_model->item(row);
        m_model->start(it, confident());
        it.accepted.insert(tag);
        it.rejected.remove(tag);
        if (it.status == TallyDb::Written || it.status == TallyDb::Skipped)
            it.status = TallyDb::Reviewed;
        store(row);
    }
    m_addTag->clear();
    fillTags();
    updateCounts();
}

void MainWindow::markDone()
{
    const int row = currentRow();
    if (row < 0)
        return;
    ReviewModel::Item &it = m_model->item(row);
    m_model->start(it, confident());
    if (it.status != TallyDb::Written)
        it.status = TallyDb::Reviewed;
    store(row);
    updateCounts();
    step(1);
}

void MainWindow::markSkipped()
{
    const int row = currentRow();
    if (row < 0)
        return;
    m_model->item(row).status = TallyDb::Skipped;
    store(row);
    updateCounts();
    step(1);
}

void MainWindow::acceptConfidentForSelected()
{
    if (!m_tagModel)
        return;
    int count = 0;
    for (int row : selectedRows()) {
        ReviewModel::Item &it = m_model->item(row);
        if (!it.error.isEmpty() || it.status == TallyDb::Written)
            continue;
        m_model->start(it, confident());
        it.status = TallyDb::Reviewed;
        store(row);
        ++count;
    }
    fillTags();
    updateCounts();
    m_status->setText(tr("Marked reviewed: %1").arg(count));
}

void MainWindow::step(int delta)
{
    const int row = currentRow();
    const int next = std::clamp(row + delta, 0, m_model->size() - 1);
    if (m_model->size() == 0 || next == row)
        return;
    m_grid->setCurrentIndex(m_model->index(next));
    m_grid->selectionModel()->select(m_model->index(next), QItemSelectionModel::ClearAndSelect);
}

void MainWindow::updateQuality()
{
    if (!m_tagModel) {
        m_quality->setText(tr("Learning from your library…"));
        return;
    }
    if (m_trials.isEmpty()) {
        m_quality->setText(tr("Too few tagged pictures to measure how good the guesses are."));
        return;
    }
    const TagModel::Quality q = TagModel::quality(m_trials, threshold());
    m_quality->setText(tr("Tried on %1 pictures of your library at \"Show from\" %2%: %3% of the shown tags right, "
                          "%4% of their tags found, %5 tags per picture.")
                           .arg(q.pictures)
                           .arg(m_threshold->value())
                           .arg(int(std::lround(q.precision * 100)))
                           .arg(int(std::lround(q.recall * 100)))
                           .arg(QLocale().toString(q.perPicture, 'f', 1)));
}

void MainWindow::updateCounts()
{
    int reviewed = 0, written = 0, skipped = 0;
    for (int i = 0; i < m_model->size(); ++i) {
        switch (m_model->item(i).status) {
        case TallyDb::Reviewed: ++reviewed; break;
        case TallyDb::Written: ++written; break;
        case TallyDb::Skipped: ++skipped; break;
        default: break;
        }
    }
    m_counts->setText(tr("%1 pictures · %2 reviewed, not written · %3 written · %4 skipped")
                          .arg(m_model->size())
                          .arg(reviewed)
                          .arg(written)
                          .arg(skipped));
}

void MainWindow::saveTags()
{
    QList<int> rows;
    int existing = 0;
    for (int i = 0; i < m_model->size(); ++i) {
        const ReviewModel::Item &it = m_model->item(i);
        if (it.status != TallyDb::Reviewed || it.accepted.isEmpty())
            continue;
        rows.append(i);
        if (QFileInfo::exists(Sidecar::pathFor(it.path)))
            ++existing;
    }
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Write tags files"),
                                 tr("No reviewed picture with tags waits to be written. Mark pictures done "
                                    "(Done ▶) first."));
        return;
    }
    QString question = tr("Write tags files for %1 reviewed pictures?").arg(rows.size());
    if (existing)
        question += QLatin1Char('\n') + tr("%1 of them have a tags file already: what is in it stays, the new tags are added.").arg(existing);
    if (QMessageBox::question(this, tr("Write tags files"), question) != QMessageBox::Yes)
        return;

    int written = 0, tags = 0;
    QStringList errors;
    for (int row : rows) {
        ReviewModel::Item &it = m_model->item(row);
        const Sidecar::WriteResult r = Sidecar::merge(it.path, ordered(it));
        if (!r.ok) {
            errors.append(QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(it.path), r.error));
            continue;
        }
        ++written;
        tags += r.added;
        it.status = TallyDb::Written;
        store(row);
    }
    updateCounts();
    QString report = tr("Tags files written: %1 (new tags: %2).").arg(written).arg(tags);
    if (!errors.isEmpty())
        report += QStringLiteral("\n\n") + tr("Not written:") + QLatin1Char('\n') + errors.mid(0, 20).join(QLatin1Char('\n'));
    report += QStringLiteral("\n\n")
              + tr("Now in B.LAIR_QT: the Library tab → \"Import files...\" and choose these pictures (or drop the "
                   "folder onto the library). The import reads the tags files with them.");
    QMessageBox::information(this, tr("Write tags files"), report);
}

void MainWindow::addToBlairqt()
{
    if (m_busy)
        return;
    QList<int> rows;
    int inLibrary = 0;
    for (int i = 0; i < m_model->size(); ++i) {
        const ReviewModel::Item &it = m_model->item(i);
        if ((it.status != TallyDb::Reviewed && it.status != TallyDb::Written) || it.accepted.isEmpty()
            || !it.error.isEmpty())
            continue;
        // Moving these in would only make a second copy.
        if (it.inLibrary >= 0 || it.guess.duplicateOf >= 0) {
            ++inLibrary;
            continue;
        }
        rows.append(i);
    }
    if (rows.isEmpty()) {
        QMessageBox::information(this, tr("Move to B.LAIR_QT's folder"),
                                 inLibrary ? tr("The reviewed pictures are in B.LAIR_QT's library already.")
                                           : tr("No reviewed picture with tags to move. Mark pictures done (Done ▶) first."));
        return;
    }

    const QString root = Paths::blairqtDownloadDir();
    QSettings s;
    QString start = s.value(QStringLiteral("move/lastFolder")).toString();
    if (start.isEmpty() || !QFileInfo(start).isDir())
        start = root.isEmpty() ? QDir::homePath() : root;
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Folder in B.LAIR_QT's library"), start);
    if (folder.isEmpty())
        return;
    s.setValue(QStringLiteral("move/lastFolder"), folder);

    const QString canonicalRoot = root.isEmpty() ? QString() : QFileInfo(root).canonicalFilePath();
    const QString canonicalFolder = QFileInfo(folder).canonicalFilePath();
    const bool insideLibrary = !canonicalRoot.isEmpty()
                               && (canonicalFolder == canonicalRoot || canonicalFolder.startsWith(canonicalRoot + QLatin1Char('/')));
    QString question = tr("Move %1 pictures with their tags into %2?").arg(rows.size()).arg(QDir::toNativeSeparators(folder));
    question += QStringLiteral("\n\n") + tr("They leave %1: moved, or on another disk copied, checked and the originals put in the trash.")
                                            .arg(QDir::toNativeSeparators(m_folder));
    if (inLibrary)
        question += QLatin1Char('\n') + tr("Left here, already in B.LAIR_QT's library: %1.").arg(inLibrary);
    if (!insideLibrary)
        question += QStringLiteral("\n\n") + (root.isEmpty()
            ? tr("B.LAIR_QT's folder is unknown here (no download folder in its settings).")
            : tr("This folder is not inside B.LAIR_QT's folder (%1): its import will copy the pictures there instead of indexing them in place.")
                  .arg(QDir::toNativeSeparators(root)));
    if (QMessageBox::question(this, tr("Move to B.LAIR_QT's folder"), question) != QMessageBox::Yes)
        return;

    int moved = 0, left = 0;
    QStringList errors;
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) {
        const int row = *it;
        const ReviewModel::Item &item = m_model->item(row);
        const Mover::Result r = Mover::move(item.path, folder, ordered(item));
        if (!r.ok) {
            errors.append(QStringLiteral("%1: %2").arg(QDir::toNativeSeparators(item.path), r.error));
            continue;
        }
        ++moved;
        if (r.originalLeft) {
            ++left;
            m_model->item(row).status = TallyDb::Written;
            store(row);
            continue;
        }
        const QFileInfo fi(r.newPath);
        m_db->moved(item.path, r.newPath, fi.size(), fi.lastModified().toMSecsSinceEpoch());
        m_model->remove(row);
    }
    updateCounts();
    showCurrent();

    QString report = tr("Moved into %1: %2.").arg(QDir::toNativeSeparators(folder)).arg(moved);
    if (left)
        report += QLatin1Char('\n') + tr("Copied, but the original could not go to the trash, so it is still here: %1.").arg(left);
    if (!errors.isEmpty())
        report += QStringLiteral("\n\n") + tr("Not moved:") + QLatin1Char('\n') + errors.mid(0, 20).join(QLatin1Char('\n'));
    if (moved)
        report += QStringLiteral("\n\n")
                  + tr("Now in B.LAIR_QT: the Library tab → \"Import files...\" and choose them in that folder. "
                       "Pictures inside its folder are indexed where they are, with their tags, not copied.");
    QMessageBox::information(this, tr("Move to B.LAIR_QT's folder"), report);
}
