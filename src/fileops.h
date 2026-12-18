#ifndef FILEOPS_H
#define FILEOPS_H

// Copy, move and delete for the file browser (files and folders). Nothing is
// ever overwritten: a taken name becomes "name (2)".
// Shared by several apps, see "File actions" in harbour-flimmer/CLAUDE.md.

#include <QString>
#include <functional>

namespace FileOps {

// bytes done of total, -1 when only asking; return false to cancel
using Progress = std::function<bool(qint64 done, qint64 total)>;

// Why path must not be moved or deleted ("" = allowed): top-level system
// folders, home folders, and folders with something mounted in them
QString blocked(const QString& path);

// Copies or moves src into destDir, as asName if given. target gets the final path.
bool transfer(const QString& src, const QString& destDir, bool move,
              const Progress& progress, QString* target, QString* err,
              const QString& asName = QString());

// Deletes a file or a folder with its contents; links are not followed
bool remove(const QString& path, const Progress& progress, QString* err);

} // namespace FileOps

#endif
