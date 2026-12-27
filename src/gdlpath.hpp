/***************************************************************************
                       gdlpath.hpp  -  file names and wildcards
                             -------------------
    begin                : 2026
    copyright            : (C) 2026 by Dmitri A. Sergatskov (GitHub: dasergatskov)
 ***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#ifndef GDLPATH_HPP_
#define GDLPATH_HPP_

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The special characters of a file name, handled in one place and without a shell:
//
//   ~  ~user                      a home directory, at the start only (~user on Unix)
//   $VAR  ${VAR}                  an environment variable, empty if it is not set; wildcards,
//                                 braces and a '~' at the start of its value are special too
//   ${VAR-text}  ${VAR:-text}     the same, with a text to use if it is not set (or empty)
//   *  ?  [a-z]  [!a-z]          wildcards
//   {x,y}                         x or y; {x} is the same as x
//   \x                            the character x itself (not on Windows: \ separates directories)
//
// All other characters, including blanks and quotes, are ordinary characters.
// A routine expands a name once, then uses only the result.
namespace gdlpath {

#ifdef _WIN32
inline constexpr bool onWindows = true;
#else
inline constexpr bool onWindows = false;
#endif
// Keep GDL's Unix default for wildcards and suffixes on macOS, even on
// volumes where a literal name can be opened with either spelling.
inline constexpr bool foldCaseByDefault = onWindows;

struct Syntax {
  bool tilde = true;
  bool environment = true;
  bool escapes = !onWindows;
  bool keepEnds = true;     // "a/" is a directory only; if false, "./a/" is the same as "a"
  bool knownUser = false;   // "~user" is an error if there is no such user; if false, it is an ordinary name
  bool fullyQualify = false;   // FILE_SEARCH can cancel the first relative component before matching
  bool keepParentLeaf = false; // leave a name that ends in ".." as it is, to refuse its removal
};

struct Matching {
  bool foldCase = foldCaseByDefault;
  bool initialDot = false;     // wildcards match a dot at the start of a name
  bool allInitialDots = false; // ... also in "." and ".."
  bool dotDirectories = false; // include "." and ".." if the pattern matches them
  bool reportErrors = false;   // throw if a directory cannot be read
  bool sort = true;            // or else keep the order of the file system
};

class Pattern {
public:
  explicit Pattern(std::string_view name, const Syntax& syntax = {});

  bool HasWildcards() const { return hasWildcards; }

  // The name with '~' and variables replaced, its wildcards taken as ordinary characters.
  // The first of the alternatives if there are several.
  const std::string& Literal() const { return literal; }

  // First match, or the literal name when there is no match.
  std::string First(const Matching& how = {}) const;

  // The existing files.
  std::vector<std::string> Files(const Matching& how = {}) const;

  // The files that match in directory and in all directories below it, except in links to
  // directories and in hidden ones. The pattern itself can lead there: "*/x", "link/x", ".hidden/x".
  // An empty directory name is the current one.
  std::vector<std::string> FilesBelow(const std::string& directory, const Matching& how = {}) const;

  // Compares with a name that has no directory part.
  bool MatchesName(std::string_view name, const Matching& how = {}) const;

private:
  std::vector<std::string> alternatives; // one for each choice in {x,y}; '\' quotes a character
  std::string literal;
  bool hasWildcards;
  bool usesBackslash; // on Windows: the given name has no '/', so the names found have none either
};

// On Unix a plain name in a test or CD can contain an unknown ~user. Expanding
// variables or patterns requires a known user. For a write on Windows, skipping
// an unrepresentable name could change which file gets overwritten.
enum class Access { test, read, write };

// The file that a name stands for: the first match of its wildcards, or else its Literal().
std::string Expand(std::string_view name, Access access = Access::read);

// All files that a name stands for. Empty if it has wildcards and nothing matches.
std::vector<std::string> ExpandAll(std::string_view name, bool quote, bool keepParentLeaf);

// The names in a list such as $GDL_PATH. The ':' in ${VAR:-text} does not separate names.
std::vector<std::string> SplitList(std::string_view list);

// The home directory of a user, by default the current one.
std::optional<std::string> HomeDirectory(const std::string& user = {});
// Replaces only "~" or "~user" at the start of a name, as for a directory in !PATH. All other
// characters are ordinary ones, and so is the '~' if there is no such user.
std::string ExpandHome(std::string_view name);
std::optional<std::filesystem::path> HistoryFile(); // of the commands typed by the current user

// Work on the text of a name, not on the files.
std::string Basename(std::string_view name);
std::string Dirname(std::string_view name);
std::string Join(std::string_view directory, std::string_view name);
std::string TrimSeparators(std::string_view name); // without those at the end, except in "/"
std::string CleanDirectory(std::string name); // clean parent steps in a literal directory, as in !DLM_PATH
std::string Clean(std::string_view name); // "./a//b/" is "a/b". Parent steps are handled before lookup.

// Between GDL strings and paths. They differ on Windows only: wide characters, and '\' or '/'.
std::filesystem::path ToPath(std::string_view name);
std::string ToString(const std::filesystem::path& path);
// Empty if the directory entry cannot be represented in a GDL file name.
std::optional<std::string> EntryName(const std::filesystem::directory_entry& entry);
#ifdef _WIN32
// The spelling on disk, without following the last link or junction.
std::optional<std::wstring> StoredName(const std::filesystem::path& path);
#endif

std::string CurrentDirectory();
std::string Absolute(std::string_view name); // from the root directory on, without "." and ".."
bool Exists(const std::string& name); // true for a dangling link too
bool IsDirectory(const std::string& name);
bool IsLink(const std::filesystem::path& path);

} // namespace gdlpath

#endif
