#ifndef SEED_H
#define SEED_H

#include "database.h"

/// Counts of what seedDemoData() created.
struct SeedSummary {
    int users = 0;
    int posts = 0;
    int likes = 0;
    int comments = 0;
};

/// Wipes the database and loads a demo dataset: a handful of users and posts
/// with staggered ages (minutes to days old) and varied engagement, so the
/// ranked feed has a visible spread and a single like can reorder it.
/// Dev only: callers must gate this behind FEEDRANK_DEV.
SeedSummary seedDemoData(Database& db);

#endif
