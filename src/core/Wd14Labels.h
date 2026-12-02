// Copyright (c) 2026 re-v0
// SPDX-License-Identifier: MPL-2.0
//
// This Source Code Form is subject to the terms of the Mozilla Public
// License, v. 2.0. If a copy of the MPL was not distributed with this
// file, You can obtain one at https://mozilla.org/MPL/2.0/.

#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

// A tag the WD14 tagger (SmilingWolf's, trained on Danbooru) sees in a picture.
struct Wd14Tag {
    QString tag;
    float probability = 0;
    bool character = false;   // a character's name rather than what is drawn
};

// The tagger's tags, in the order of its outputs: selected_tags.csv
// (tag_id,name,category,count; category 0 = general, 4 = character,
// 9 = rating).
struct Wd14Labels {
    enum Category { General = 0, Character = 4, Rating = 9 };
    QStringList names;
    QVector<int> categories;

    // Reads the CSV; false (and *error) when it is not the tagger's.
    bool load(const QString &path, QString *error = nullptr);
    int size() const { return int(names.size()); }
};
