/***************************************************************************
                                 file.cpp  -  file related library functions 
                             -------------------
    begin                : July 22 2004
    copyright            : (C) 2004 by Marc Schellens
    email                : m_schellens@users.sourceforge.net
    modifications        : 2014, 2015 by Greg Jung
                         : 2026 by dasergatskov
                           based on std::filesystem, see also gdlpath.hpp
***************************************************************************/

/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "includefirst.hpp"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring> // strerror
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#ifdef _WIN32
#  include <io.h>
#  include <windows.h>
#else
#  include <strings.h> // strcasecmp
#  include <unistd.h>
#endif

#include <zlib.h>

#include "str.hpp"
#include "file.hpp"
#include "gdlpath.hpp"

namespace fs = std::filesystem;

namespace lib {

  using std::string;
  using gdlpath::Matching;
  using gdlpath::Pattern;

  namespace {

    // The strings of a parameter.
    const DStringGDL& StringPar(EnvT* e, SizeT ix)
    {
      BaseGDL* p = e->GetParDefined(ix);
      if (p->Type() != GDL_STRING)
        e->Throw("String expression required in this context: " + e->GetParString(ix));
      return *static_cast<DStringGDL*>(p);
    }

    // The value of a keyword whose default depends on the system.
    bool KeywordOr(EnvT* e, int ix, bool byDefault)
    {
      return e->KeywordPresentAndDefined(ix) ? e->KeywordSet(ix) : byDefault;
    }

    // An array, or the scalar "" if there are no strings.
    BaseGDL* StringArray(const FileListT& strings)
    {
      if (strings.empty()) return new DStringGDL("");
      auto result = std::make_unique<DStringGDL>(dimension(strings.size()), BaseGDL::NOZERO);
      std::copy(strings.begin(), strings.end(), &(*result)[0]);
      return result.release();
    }

    // ----------------------------------------------------------------------
    // The attributes of a file, for FILE_TEST, FILE_INFO and FILE_SEARCH

#if defined(_WIN32)
    using StatBuffer = struct _stat64;
    int Stat(const char* name, StatBuffer* buffer) { return _stat64(name, buffer); }
    int LinkStat(const char* name, StatBuffer* buffer) { return _stat64(name, buffer); }
#elif defined(__GLIBC__)
    using StatBuffer = struct stat64;
    int Stat(const char* name, StatBuffer* buffer) { return stat64(name, buffer); }
    int LinkStat(const char* name, StatBuffer* buffer) { return lstat64(name, buffer); }
#else
    using StatBuffer = struct stat;
    int Stat(const char* name, StatBuffer* buffer) { return stat(name, buffer); }
    int LinkStat(const char* name, StatBuffer* buffer) { return lstat(name, buffer); }
#endif

    class FileStatus {
      string name;
      fs::file_status status; // of the file a link points to; of the link itself if it is dangling
      bool isLink = false;
      bool isDangling = false;

      FileStatus() = default;

    public:
      static std::optional<FileStatus> Get(const string& name)
      {
        const fs::path path = gdlpath::ToPath(name);
        std::error_code ignored;
        FileStatus file;
        file.name = name;
        file.status = fs::symlink_status(path, ignored);
        if (!fs::exists(file.status)) return std::nullopt;
        file.isLink = gdlpath::IsLink(path);
        if (file.isLink) {
          const fs::file_status target = fs::status(path, ignored);
          file.isDangling = !fs::exists(target);
          if (!file.isDangling) file.status = target;
        }
        return file;
      }

      bool Is(fs::file_type type) const { return status.type() == type; }
      bool Has(fs::perms permission) const
      {
#ifdef _WIN32
        // Match FILE_INFO's mapping of the Windows system and hidden attributes.
        if (permission == fs::perms::set_uid || permission == fs::perms::set_gid) {
          const DWORD attributes = GetFileAttributesW(gdlpath::ToPath(name).c_str());
          const DWORD mask = permission == fs::perms::set_uid ? FILE_ATTRIBUTE_SYSTEM : FILE_ATTRIBUTE_HIDDEN;
          return attributes != INVALID_FILE_ATTRIBUTES && (attributes & mask) != 0;
        }
#endif
        return (status.permissions() & permission) != fs::perms::none;
      }
      int Mode() const { return static_cast<int>(status.permissions() & fs::perms::mask); }
      bool IsLink() const { return isLink; }
      bool IsDangling() const { return isDangling; }
      bool IsReadable() const { return access(name.c_str(), R_OK) == 0; }
      bool IsWritable() const { return access(name.c_str(), W_OK) == 0; }
      bool IsExecutable() const
      {
#ifdef _WIN32
        const string extension = StrLowCase(gdlpath::ToPath(name).extension().string());
        return extension == ".exe" || extension == ".com" || extension == ".bat" || extension == ".cmd";
#else
        return access(name.c_str(), X_OK) == 0;
#endif
      }
      StatBuffer Info() const
      {
        StatBuffer info{};
        Stat(name.c_str(), &info);
        return info;
      }
      bool IsEmpty() const { return Info().st_size == 0; }
#ifdef _WIN32
      bool IsOfUser() const { return true; }
      bool IsOfGroup() const { return true; }
#else
      bool IsOfUser() const { return Info().st_uid == geteuid(); }
      bool IsOfGroup() const { return Info().st_gid == getegid(); }
#endif
    };

    // The keywords of FILE_TEST; FILE_SEARCH has the same ones with the prefix TEST_.
    struct FileTest {
      const char* keyword;
      bool (*passes)(const FileStatus&);
    };
    constexpr FileTest fileTests[] = {
      {"DIRECTORY", [](const FileStatus& f) { return f.Is(fs::file_type::directory); }},
      {"REGULAR", [](const FileStatus& f) { return f.Is(fs::file_type::regular); }},
      {"BLOCK_SPECIAL", [](const FileStatus& f) { return f.Is(fs::file_type::block); }},
      {"CHARACTER_SPECIAL", [](const FileStatus& f) { return f.Is(fs::file_type::character); }},
      {"NAMED_PIPE", [](const FileStatus& f) { return f.Is(fs::file_type::fifo); }},
      {"SOCKET", [](const FileStatus& f) { return f.Is(fs::file_type::socket); }},
      {"SYMLINK", [](const FileStatus& f) { return f.IsLink(); }},
      {"DANGLING_SYMLINK", [](const FileStatus& f) { return f.IsDangling(); }},
      {"SETUID", [](const FileStatus& f) { return f.Has(fs::perms::set_uid); }},
      {"SETGID", [](const FileStatus& f) { return f.Has(fs::perms::set_gid); }},
      {"STICKY_BIT", [](const FileStatus& f) { return f.Has(fs::perms::sticky_bit); }},
      {"USER", [](const FileStatus& f) { return f.IsOfUser(); }},
      {"GROUP", [](const FileStatus& f) { return f.IsOfGroup(); }},
      {"ZERO_LENGTH", [](const FileStatus& f) { return f.IsEmpty(); }},
      {"READ", [](const FileStatus& f) { return f.IsReadable(); }},
      {"WRITE", [](const FileStatus& f) { return f.IsWritable(); }},
      {"EXECUTABLE", [](const FileStatus& f) { return f.IsExecutable(); }},
    };

    using FileTestKeywords = std::vector<std::pair<int, FileTest>>;

    // To be called once for each routine: the result does not change.
    FileTestKeywords FindFileTests(EnvT* e, const string& prefix)
    {
      FileTestKeywords keywords;
      for (const FileTest& test : fileTests) keywords.emplace_back(e->KeywordIx(prefix + test.keyword), test);
      return keywords;
    }

    std::vector<FileTest> SelectedFileTests(EnvT* e, const FileTestKeywords& keywords)
    {
      std::vector<FileTest> selected;
      for (const auto& [keywordIx, test] : keywords)
        if (e->KeywordSet(keywordIx)) selected.push_back(test);
      return selected;
    }

    // All tests but one are about the file that a link points to. See also FILE_INFO.
    bool PassesAll(const FileStatus& file, const std::vector<FileTest>& tests)
    {
      return std::all_of(tests.begin(), tests.end(), [&](const FileTest& test) {
        return file.IsDangling() ? test.keyword == std::string_view("DANGLING_SYMLINK") : test.passes(file);
      });
    }

    // The name to use for a file given to one of the FILE_ routines.
    string FileName(const string& given, bool expand, gdlpath::Access access = gdlpath::Access::read)
    {
      return expand ? gdlpath::Clean(gdlpath::Expand(given, access)) : given;
    }

    // A directory, not a link to one.
    bool IsRealDirectory(const string& name)
    {
      return gdlpath::IsDirectory(name) && !gdlpath::IsLink(gdlpath::ToPath(name));
    }

    // The complete name of a file, without links. The last parts do not have to exist.
    fs::path Resolve(const fs::path& path, std::error_code& error)
    {
      // weakly_canonical() of MinGW does not resolve links, and fails for "\\host\share"
      if (gdlpath::onWindows) return gdlpath::ToPath(gdlpath::Absolute(gdlpath::ToString(path)));
      // its result can be relative if path is
      const fs::path absolute = fs::absolute(path, error);
      return error ? absolute : fs::weakly_canonical(absolute, error);
    }

    // True if a file is directory, or below it. To be called with the result of Resolve().
    bool IsInside(fs::path resolved, const fs::path& directory)
    {
      for (std::error_code ignored; !fs::equivalent(resolved, directory, ignored); resolved = resolved.parent_path())
        if (resolved == resolved.parent_path()) return false;
      return true;
    }

    // The directories that a recursive function is working on. Links are followed, but not to a
    // directory that is on this list already, or contains one that is: that would never end.
    class ActiveDirectories {
      std::vector<fs::path> active;

    public:
      bool Enter(const fs::path& directory)
      {
        std::error_code error;
        const fs::path resolved = Resolve(directory, error);
        if (error) return false;
        if (gdlpath::IsLink(directory))
          for (const fs::path& path : active)
            if (IsInside(path, resolved)) return false;
        active.push_back(resolved);
        return true;
      }
      void Leave() { active.pop_back(); }
      bool Contains(const fs::path& directory) const
      {
        std::error_code ignored;
        return std::any_of(active.begin(), active.end(),
                           [&](const fs::path& path) { return fs::equivalent(path, directory, ignored); });
      }
    };

  } // namespace

  BaseGDL* path_sep( EnvT* e)
  {
    static int PARENT_DIRECTORY=e->KeywordIx("PARENT_DIRECTORY");
    static int SEARCH_PATH=e->KeywordIx("SEARCH_PATH");
    if (e->KeywordSet(PARENT_DIRECTORY) && e->KeywordSet(SEARCH_PATH) )
      e->Throw("Conflicting keywords.");
    if (e->KeywordSet(PARENT_DIRECTORY)) return new DStringGDL(ParentDirectoryIndicator());
    else if (e->KeywordSet(SEARCH_PATH)) return new DStringGDL(SearchPathSeparator());
    return new DStringGDL(PathSeparator());
  }

  void cd_pro( EnvT* e)
  {
#ifdef _WIN32 // backdoor setting of posixpaths
    if( !lib::posixpaths && lib::gdlarg_present("posix") ) {
      lib::posixpaths = true;
      std::cout << "posixpaths turned on. !gdl.gdl_posiz was not set. (restart with --posix to set)" << std::endl;
    }
#endif
    // Read the parameter first: CD, dir, CURRENT=dir is allowed.
    std::optional<DString> dir;
    if (e->NParam() > 0) e->AssureScalarPar<DStringGDL>(0, dir.emplace());

    static int currentIx = e->KeywordIx("CURRENT");
    if (e->KeywordPresent(currentIx)) e->SetKW(currentIx, new DStringGDL(gdlpath::CurrentDirectory()));

    if (!dir) return;
    *dir = gdlpath::Expand(dir->empty() ? "~" : *dir, gdlpath::Access::test);
    std::error_code error;
    fs::current_path(gdlpath::ToPath(*dir), error);
    if (error) e->Throw("Unable to change the current directory to " + *dir + ": " + error.message());
  }

  // ------------------------------------------------------------------------
  // EXPAND_PATH, !PATH and !DLM_PATH

  // Adds directory and those below it, deepest first. With a pattern, only those holding a matching file.
  static void AddTree(FileListT& result, const string& directory, const Pattern* pattern, ActiveDirectories& active)
  {
    std::error_code error;
    FileListT subdirectories;
    bool matches = pattern == nullptr;
    fs::directory_iterator entry(gdlpath::ToPath(directory), error);
    if (error || !active.Enter(gdlpath::ToPath(directory))) return;
    for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
      const auto converted = gdlpath::EntryName(*entry);
      if (!converted) continue;
      const string& name = *converted;
      std::error_code ignored;
      if (entry->is_directory(ignored)) subdirectories.push_back(gdlpath::Join(directory, name));
      else if (!matches) matches = pattern->MatchesName(name);
    }
    std::sort(subdirectories.begin(), subdirectories.end());
    for (const string& subdirectory : subdirectories) AddTree(result, subdirectory, pattern, active);
    active.Leave();
    if (matches) result.push_back(directory);
  }

  FileListT ExpandSearchPath(const string& definition, PathOf kind, bool allDirectories, bool keepMalformed)
  {
    static const Pattern routines("*.{pro,sav}"), modules("*.dlm"),
      help(gdlpath::onWindows ? "*.{chm,hlp,pdf,html,htm}" : "*.{pdf,html,htm,help}");
    const Pattern* pattern = allDirectories ? nullptr :
      kind == PathOf::routines ? &routines : kind == PathOf::modules ? &modules : &help;

    // Note that there are no "<GDL_...>" equivalents, they are NOT NEEDED.
    struct Token {
      std::string_view name;
      const string& value;
      PathOf kind;
      bool allDirectories;
    };
    const Token tokens[] = {
      {"<IDL_DEFAULT>", kind == PathOf::routines ? gdl_default_path :
       kind == PathOf::modules ? gdl_default_dlm : gdl_default_help, kind, allDirectories},
      {"<IDL_DEFAULT_PATH>", gdl_default_path, PathOf::routines, allDirectories},
      {"<IDL_DEFAULT_DLM>", gdl_default_dlm, PathOf::modules, true}, // DLM search uses all directories
      {"<IDL_DEFAULT_HELP>", gdl_default_help, PathOf::help, allDirectories},
    };

    FileListT found;
    for (string part : gdlpath::SplitList(definition)) {
      // A token brings its own rules for the directories to use.
      const auto token = std::find_if(std::begin(tokens), std::end(tokens),
                                      [&](const Token& t) { return part.find(t.name) != string::npos; });
      if (token != std::end(tokens)) {
        part.replace(part.find(token->name), token->name.size(), token->value);
        for (string& directory : ExpandSearchPath(part, token->kind, token->allDirectories, keepMalformed))
          found.push_back(std::move(directory));
        continue;
      }

      const bool withSubdirectories = part.substr(0, 1) == "+";
      if (withSubdirectories) part.erase(0, 1);
      // blanks in front of '~' are ignored, see #2024
      if (const size_t first = part.find_first_not_of(" \t"); first != string::npos && part[first] == '~')
        part.erase(0, first);
      if (part.empty()) continue;

      try {
        part = gdlpath::Expand(part, gdlpath::Access::test);
      } catch (const GDLException&) {
        if (!keepMalformed) throw;
      }
      const string directory = gdlpath::Clean(part);
      ActiveDirectories active;
      if (withSubdirectories) AddTree(found, directory, pattern, active);
      else found.push_back(directory);
    }

    // Keep the first of several identical directories, see #832.
    FileListT result;
    for (string& directory : found)
      if (std::find(result.begin(), result.end(), directory) == result.end()) result.push_back(std::move(directory));
    return result;
  }

  BaseGDL* expand_path( EnvT* e)
  {
    e->NParam( 1);
    DString definition;
    e->AssureStringScalarPar(0, definition);

    static int all_dirsIx = e->KeywordIx("ALL_DIRS");
    static int arrayIx = e->KeywordIx("ARRAY");
    static int countIx = e->KeywordIx("COUNT");
    static int dlmtypeIx = e->KeywordIx("DLM");
    static int hlptypeIx = e->KeywordIx("HELP");
    const PathOf kind = e->KeywordSet(hlptypeIx) ? PathOf::help :
      e->KeywordSet(dlmtypeIx) ? PathOf::modules : PathOf::routines;

    const FileListT directories = ExpandSearchPath(definition, kind, e->KeywordSet(all_dirsIx));

    if (e->KeywordPresent(countIx)) e->SetKW(countIx, new DLongGDL(directories.size()));
    if (directories.empty()) return new DStringGDL("");
    if (!e->KeywordSet(arrayIx)) return new DStringGDL(JoinSearchPath(directories));
    return StringArray(directories);
  }

  string JoinSearchPath(const FileListT& directories)
  {
    string path;
    for (const string& directory : directories) {
      if (!path.empty()) path += SearchPathSeparator();
      path += directory;
    }
    return path;
  }

  // ------------------------------------------------------------------------
  // FILE_SEARCH, FINDFILE and the routines that work on names only

  //  Result = FILE_SEARCH(Path_Specification)                   files matching a pattern, as in a shell
  //  Result = FILE_SEARCH(Path_Specification, Recur_Pattern)    files in all directories below, as find(1)
  BaseGDL* file_search(EnvT* e)
  {
    static int countIx = e->KeywordIx("COUNT");
    static int tildeIx = e->KeywordIx("EXPAND_TILDE");
    static int environmentIx = e->KeywordIx("EXPAND_ENVIRONMENT");
    static int quoteIx = e->KeywordIx("QUOTE");
    static int foldCaseIx = e->KeywordIx("FOLD_CASE");
    static int initialDotIx = e->KeywordIx("MATCH_INITIAL_DOT");
    static int allInitialDotIx = e->KeywordIx("MATCH_ALL_INITIAL_DOT");
    static int accessErrorIx = e->KeywordIx("ISSUE_ACCESS_ERROR");
    static int markIx = e->KeywordIx("MARK_DIRECTORY");
    static int fullyQualifyIx = e->KeywordIx("FULLY_QUALIFY_PATH");
    static int nullIx = e->KeywordIx("NULL");
    static int nosortIx = e->KeywordIx("NOSORT");
    static const FileTestKeywords testKeywords = [e] {
      FileTestKeywords keywords = FindFileTests(e, "TEST_");
      for (const FileTest& test : fileTests) // GDL accepts some of them without TEST_ too
        for (const std::string_view name : {"DIRECTORY", "REGULAR", "SYMLINK", "ZERO_LENGTH"})
          if (name == test.keyword) keywords.emplace_back(e->KeywordIx(test.keyword), test);
      return keywords;
    }();

    gdlpath::Syntax syntax;
    syntax.tilde = KeywordOr(e, tildeIx, !gdlpath::onWindows);
    syntax.knownUser = true;
    syntax.environment = KeywordOr(e, environmentIx, !gdlpath::onWindows);
    syntax.escapes = e->KeywordSet(quoteIx);
    Matching how;
    how.foldCase = KeywordOr(e, foldCaseIx, gdlpath::foldCaseByDefault);
    how.initialDot = e->KeywordSet(initialDotIx);
    how.allInitialDots = e->KeywordSet(allInitialDotIx);
    how.dotDirectories = true;
    how.reportErrors = e->KeywordSet(accessErrorIx);
    how.sort = !e->KeywordSet(nosortIx);
    const bool mark = e->KeywordSet(markIx);
    syntax.fullyQualify = e->KeywordSet(fullyQualifyIx);
    const std::vector<FileTest> tests = SelectedFileTests(e, testKeywords);

    const SizeT nParam = e->NParam();
    FileListT specifications(1);
    if (nParam > 0) {
      const DStringGDL& p0S = StringPar(e, 0);
      specifications.assign(&p0S[0], &p0S[0] + p0S.N_Elements());
    }
    std::optional<Pattern> recursive;
    if (nParam > 1) { // here a pattern such as "*/" finds directories only
      DString pattern;
      e->AssureScalarPar<DStringGDL>(1, pattern);
      recursive.emplace(pattern.empty() ? "*" : pattern, gdlpath::Syntax{false, syntax.environment, syntax.escapes});
    }

    syntax.keepEnds = false;

    // The files found by each string are sorted, the strings are not.
    FileListT result;
    for (const string& specification : specifications) {
      const Pattern pattern(specification.empty() && !recursive ? "*" : specification, syntax);
      FileListT files;
      if (specification.empty() && recursive) files.push_back("");
      else files = pattern.Files(how);
      for (string& file : files) // leave "d/.", a match of "d/.*"
        if (gdlpath::Basename(file) != ".") file = gdlpath::Clean(file);
      if (recursive) {
        FileListT below;
        for (const string& directory : files) {
          FileListT found = recursive->FilesBelow(directory, how);
          below.insert(below.end(), std::make_move_iterator(found.begin()), std::make_move_iterator(found.end()));
        }
        files = std::move(below);
      }
      for (string& file : files) {
        if (!tests.empty()) {
          const auto status = FileStatus::Get(file);
          if (!status || !PassesAll(*status, tests)) continue;
        }
        if (syntax.fullyQualify) file = gdlpath::Absolute(file);
        if (mark && gdlpath::IsDirectory(file)) file = gdlpath::Join(file, "");
        result.push_back(std::move(file));
      }
    }

    if (e->KeywordPresent(countIx)) e->SetKW(countIx, new DLongGDL(result.size()));
    if (result.empty() && e->KeywordSet(nullIx)) return NullGDL::GetSingleInstance();
    return StringArray(result);
  }

  // Obsolete, replaced by FILE_SEARCH in IDL 5.5, but very much used.
  // With a name, directories are marked, and a single directory gives its content.
  BaseGDL* findfile(EnvT* e)
  {
    DString specification;
    if (e->NParam() > 0) e->AssureScalarPar<DStringGDL>(0, specification);
    FileListT files = Pattern(specification.empty() ? "*" : specification).Files();
    if (specification.empty()) {
      // the names in the current directory
    } else if (files.size() == 1 && gdlpath::IsDirectory(files[0])) {
      FileListT content;
      std::error_code error;
      fs::directory_iterator entry(gdlpath::ToPath(files[0]), error);
      for (const fs::directory_iterator end; !error && entry != end; entry.increment(error))
        if (const auto name = gdlpath::EntryName(*entry); name && (gdlpath::onWindows || name->front() != '.'))
          content.push_back(*name);
      std::sort(content.begin(), content.end());
      files = std::move(content);
    } else if (!gdlpath::onWindows) {
      for (string& file : files)
        if (gdlpath::IsDirectory(file)) file = gdlpath::Join(file, "");
    }
    static int countIx = e->KeywordIx("COUNT");
    if (e->KeywordPresent(countIx)) e->SetKW(countIx, new DLongGDL(files.size()));
    return StringArray(files);
  }

  // Applies a function of one name to all elements of the first parameter.
  template <class Function>
  static BaseGDL* ForEachName(EnvT* e, Function function)
  {
    const DStringGDL& names = StringPar(e, 0);
    auto result = std::make_unique<DStringGDL>(names.Dim(), BaseGDL::NOZERO);
    for (SizeT i = 0; i < names.N_Elements(); ++i) (*result)[i] = function(names[i]);
    return result.release();
  }

  BaseGDL* file_expand_path(EnvT* e)
  {
    e->NParam(1);
    // As in IDL, '~' is an ordinary name here: "~/a" is "<current directory>/~/a".
    gdlpath::Syntax syntax;
    syntax.tilde = false;
    return ForEachName(e, [&](const string& name) { return gdlpath::Absolute(Pattern(name, syntax).First()); });
  }

  BaseGDL* file_basename( EnvT* e)
  {
    string suffix;
    if (e->NParam(1) == 2) {
      const DStringGDL& p1S = StringPar(e, 1);
      if (p1S.N_Elements() != 1)
        e->Throw(" Expression must be a scalar or 1 element array in this context: " + e->GetParString(1));
      suffix = p1S[0];
    }
    static int fold_caseIx = e->KeywordIx( "FOLD_CASE");
    const bool foldCase = KeywordOr(e, fold_caseIx, gdlpath::foldCaseByDefault);
    if (foldCase) StrUpCaseInplace(suffix);

    return ForEachName(e, [&](const string& name) {
      string base = gdlpath::Basename(name);
      if (base.size() > suffix.size()) { // a suffix equal to the whole name stays
        string end = base.substr(base.size() - suffix.size());
        if (foldCase) StrUpCaseInplace(end);
        if (end == suffix) base.resize(base.size() - suffix.size());
      }
      return base;
    });
  }

  BaseGDL* file_dirname( EnvT* e)
  {
    e->NParam(1);
    static int mark_dirIx = e->KeywordIx("MARK_DIRECTORY");
    const bool mark = e->KeywordSet(mark_dirIx);
    return ForEachName(e, [&](const string& name) {
      const string directory = gdlpath::Dirname(name);
      return mark ? gdlpath::Join(directory, "") : directory;
    });
  }

  BaseGDL* routine_dir_fun( EnvT* e)
  {
    const string file = e->Interpreter()->CallStack().back()->GetFilename();
    return new DStringGDL(gdlpath::Join(gdlpath::Dirname(file), ""));
  }

  // ------------------------------------------------------------------------
  // Information about files

  BaseGDL* file_same( EnvT* e)
  {
    e->NParam(2);
    const DStringGDL& p0S = StringPar(e, 0);
    const DStringGDL& p1S = StringPar(e, 1);
    for (const DStringGDL* names : {&p0S, &p1S})
      for (SizeT i = 0; i < names->N_Elements(); ++i)
        if ((*names)[i].empty()) e->Throw("The file name is empty");

    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    const bool expand = !e->KeywordSet(noexpand_pathIx);
    const auto file = [&](const DStringGDL& names, SizeT i) {
      return FileName(names[names.Rank() == 0 ? 0 : i], expand);
    };

    const bool useFirst = p0S.Rank() == 0 || p1S.Rank() == 0 ? p0S.N_Elements() > p1S.N_Elements() :
      p0S.N_Elements() < p1S.N_Elements();
    auto res = std::make_unique<DByteGDL>((useFirst ? p0S : p1S).Dim());
    for (SizeT i = 0; i < res->N_Elements(); ++i) {
      const string file0 = file(p0S, i), file1 = file(p1S, i);
      std::error_code ignored;
      // Identical names are the same file even if it does not exist.
      (*res)[i] = file0 == file1 || fs::equivalent(gdlpath::ToPath(file0), gdlpath::ToPath(file1), ignored);
    }
    return res.release();
  }

  BaseGDL* file_test( EnvT* e)
  {
    e->NParam(1);
    const DStringGDL& p0S = StringPar(e, 0);
    static int get_modeIx = e->KeywordIx("GET_MODE");
    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    static const FileTestKeywords testKeywords = FindFileTests(e, "");
    const bool expand = !e->KeywordSet(noexpand_pathIx);
    const std::vector<FileTest> tests = SelectedFileTests(e, testKeywords);

    auto modes = std::make_unique<DLongGDL>(p0S.Dim());
    auto res = std::make_unique<DLongGDL>(p0S.Dim());
    for (SizeT i = 0; i < p0S.N_Elements(); ++i) {
      const auto file = FileStatus::Get(FileName(p0S[i], expand, gdlpath::Access::test));
      // A dangling link does not exist, except for /DANGLING_SYMLINK.
      if (!file || (tests.empty() && file->IsDangling())) continue;
      if (!file->IsDangling()) (*modes)[i] = file->Mode();
      (*res)[i] = PassesAll(*file, tests);
    }
    // At the end: the variable for GET_MODE may be the one with the names.
    if (e->KeywordPresent(get_modeIx)) e->SetKW(get_modeIx, modes.release());
    return res.release();
  }

  BaseGDL* file_info( EnvT* e)
  {
    e->NParam(1);
    const DStringGDL& p0S = StringPar(e, 0);
    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    const bool expand = !e->KeywordSet(noexpand_pathIx);

    auto res = std::make_unique<DStructGDL>(FindInStructList(structList, "FILE_INFO"),
                                            p0S.Rank() == 0 ? dimension(1) : p0S.Dim());
    for (SizeT i = 0; i < p0S.N_Elements(); ++i) {
      const string name = FileName(p0S[i], expand, gdlpath::Access::test);
      const auto set = [&](const char* tag, const auto& value) {
        *res->GetTag(res->Desc()->TagIndex(tag), i) = value;
      };
      set("NAME", DStringGDL(name));
      const auto file = FileStatus::Get(name);
      if (!file) continue;

      set("EXISTS", DByteGDL(1));
      set("DANGLING_SYMLINK", DByteGDL(file->IsDangling()));
      if (file->IsDangling()) continue; // the other tags are about the file that a link points to
      set("READ", DByteGDL(file->IsReadable()));
      set("WRITE", DByteGDL(file->IsWritable()));
      set("EXECUTE", DByteGDL(file->IsExecutable()));
      set("REGULAR", DByteGDL(file->Is(fs::file_type::regular)));
      set("DIRECTORY", DByteGDL(file->Is(fs::file_type::directory)));
      set("BLOCK_SPECIAL", DByteGDL(file->Is(fs::file_type::block)));
      set("CHARACTER_SPECIAL", DByteGDL(file->Is(fs::file_type::character)));
      set("NAMED_PIPE", DByteGDL(file->Is(fs::file_type::fifo)));
      set("SOCKET", DByteGDL(file->Is(fs::file_type::socket)));
      set("SYMLINK", DByteGDL(file->IsLink()));
#ifdef _WIN32
      const DWORD attributes = GetFileAttributesW(gdlpath::ToPath(name).c_str());
      set("SETUID", DByteGDL((attributes & FILE_ATTRIBUTE_SYSTEM) != 0));
      set("SETGID", DByteGDL((attributes & FILE_ATTRIBUTE_HIDDEN) != 0));
      set("MODE", DLongGDL(attributes));
#else
      set("SETUID", DByteGDL(file->Has(fs::perms::set_uid)));
      set("SETGID", DByteGDL(file->Has(fs::perms::set_gid)));
      set("STICKY_BIT", DByteGDL(file->Has(fs::perms::sticky_bit)));
      set("MODE", DLongGDL(file->Mode()));
#endif
      const StatBuffer info = file->Info();
      set("ATIME", DLong64GDL(info.st_atime));
      set("CTIME", DLong64GDL(info.st_ctime));
      set("MTIME", DLong64GDL(info.st_mtime));
      set("SIZE", DLong64GDL(info.st_size));
    }
    return res.release();
  }

  BaseGDL* file_readlink( EnvT* e)
  {
    e->NParam(1);
    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    static int allow_nonexistIx = e->KeywordIx("ALLOW_NONEXISTENT");
    static int allow_nonsymlinkIx = e->KeywordIx("ALLOW_NONSYMLINK");
    const bool expand = !e->KeywordSet(noexpand_pathIx);
    const bool allowNonexistent = e->KeywordSet(allow_nonexistIx);
    const bool allowNonsymlink = e->KeywordSet(allow_nonsymlinkIx);

    return ForEachName(e, [&](const string& given) -> string {
      if (given.empty()) return "";
      const string name = FileName(given, expand);
      std::error_code error;
      const fs::path target = fs::read_symlink(gdlpath::ToPath(name), error);
      if (!error) return gdlpath::ToString(target);
      const bool allowed = gdlpath::Exists(name) ? allowNonsymlink : allowNonexistent;
      if (!allowed) e->Throw("Unable to read the link " + name + ": " + error.message());
      return "";
    });
  }

  namespace {
    // Counts lines across the buffers of one file: LF, CR and CR LF each end a line,
    // and a last line without an end counts too. An empty file has no lines.
    class LineCounter {
      DLong64 lines = 0;
      char last = '\n';
    public:
      void Add(const char* buf, int n) {
        for (int i = 0; i < n; ++i) {
          if (buf[i] == '\r' || (buf[i] == '\n' && last != '\r')) ++lines;
          last = buf[i];
        }
      }
      DLong64 Lines() const { return (last == '\n' || last == '\r') ? lines : lines + 1; }
    };
  }

  BaseGDL* file_lines( EnvT* e) {
    e->NParam(1);
    DStringGDL* p0S = e->GetParAs<DStringGDL>(0);

    SizeT nEl = p0S->N_Elements();
    if (nEl == 0)
      e->Throw("invalid argument");

    static int compressIx = e->KeywordIx("COMPRESS");
    bool compressed = e->KeywordSet(compressIx); 
    static int noExpIx = e->KeywordIx("NOEXPAND_PATH");
    bool noExp = e->KeywordSet(noExpIx);
    
    auto res = std::make_unique<DLong64GDL>(p0S->Dim(), BaseGDL::NOZERO);
    std::vector<char> buffer(64 * 1024);
    int openFlags = O_RDONLY;
#ifdef O_BINARY
    openFlags |= O_BINARY;
#endif

    for (SizeT i = 0; i < nEl; ++i) {
      const std::string fname = noExp ? (*p0S)[i] : gdlpath::Expand((*p0S)[i]);

      auto readError = [&](const char* reason) {
        e->Throw("Error reading file: " + fname + ", " + reason);
      };
      int fd = open(fname.c_str(), openFlags);
      if (fd == -1) {
        int err = errno;
        e->Throw("Could not open file for reading: " + fname + ", " + std::strerror(err));
      }
      struct stat st;
      if (fstat(fd, &st) < 0) {
        int err = errno;
        close(fd);
        readError(std::strerror(err));
      }
      if (S_ISDIR(st.st_mode)) {
        close(fd);
        readError(std::strerror(EISDIR));
      }

      LineCounter counter;
      if (compressed) {
        std::unique_ptr<gzFile_s, decltype(&gzclose)> stream(gzdopen(fd, "rb"), &gzclose);
        if (!stream) {
          close(fd);
          readError("could not initialize gzip reader");
        }
        int count;
        while ((count = gzread(stream.get(), buffer.data(), buffer.size())) > 0)
          counter.Add(buffer.data(), count);

        // A truncated stream can return zero from gzread with Z_BUF_ERROR.
        int status;
        const char* msg = gzerror(stream.get(), &status);
        if (status != Z_OK) {
          // gzdopen prefixes its messages, including strerror() text, with "<fd:N>: ".
          const char* end = std::strncmp(msg, "<fd:", 4) == 0 ? std::strstr(msg, ">: ") : nullptr;
          readError(end ? end + 3 : msg);
        }
      } else {
        int count;
        do {
          count = read(fd, buffer.data(), buffer.size());
          if (count > 0) counter.Add(buffer.data(), count);
        } while (count > 0 || (count < 0 && errno == EINTR));
        int err = errno;
        close(fd);
        if (count < 0) readError(std::strerror(err));
      }

      (*res)[i] = counter.Lines();
    }
    return res.release();
  }

  // ------------------------------------------------------------------------
  // Changing files

  void file_mkdir( EnvT* e)
  {
    const SizeT nParam = e->NParam(1);
    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    const bool expand = !e->KeywordSet(noexpand_pathIx);
    for (SizeT p = 0; p < nParam; ++p) {
      const DStringGDL& names = StringPar(e, p);
      for (SizeT i = 0; i < names.N_Elements(); ++i) {
        const string name = gdlpath::TrimSeparators(FileName(names[i], expand, gdlpath::Access::write));
        std::error_code error;
        fs::create_directories(gdlpath::ToPath(name), error);
        if (!error && !gdlpath::IsDirectory(name)) error = std::make_error_code(std::errc::file_exists);
        if (error) e->Throw("Unable to create the directory " + name + ": " + error.message());
      }
    }
  }

  namespace {

    // Calls a function for directory and then for those below it. Links are not followed.
    template <typename Function>
    void ForEachDirectory(const string& directory, const Function& function)
    {
      if (!IsRealDirectory(directory)) return;
      function(gdlpath::ToPath(directory));
      std::error_code error;
      fs::directory_iterator entry(gdlpath::ToPath(directory), error);
      for (const fs::directory_iterator end; !error && entry != end; entry.increment(error))
        if (!gdlpath::onWindows || gdlpath::EntryName(*entry))
          ForEachDirectory(gdlpath::ToString(entry->path()), function);
    }

    // Removes a file, or a directory with the files in it, but nothing that a link points to.
    void RemoveTree(const string& name, std::error_code& error)
    {
      const fs::path path = gdlpath::ToPath(name);
#ifdef _WIN32
      // fs::remove_all() of MinGW follows links, see also gdlpath::IsLink()
      if (IsRealDirectory(name)) {
        fs::directory_iterator entry(path, error);
        for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
          if (gdlpath::onWindows && !gdlpath::EntryName(*entry)) {
            error = std::make_error_code(std::errc::illegal_byte_sequence);
            return;
          }
          RemoveTree(gdlpath::ToString(entry->path()), error);
          if (error) return;
        }
        if (error) return;
      }
      fs::remove(path, error);
#else
      fs::remove_all(path, error);
#endif
    }

    enum class Operation { copy, move, hardLink, symbolicLink, remove };

    FileListT SourceFiles(EnvT* e, const string& given, bool expand, Operation operation)
    {
      const bool removes = operation == Operation::move || operation == Operation::remove;
      if (expand) {
        // FILE_COPY searches its sources like FILE_SEARCH without /QUOTE.
        // A directory called ".." is not removed, see CheckRemovable.
        FileListT files = gdlpath::ExpandAll(given, operation != Operation::copy, removes);
        if (files.empty()) e->Throw("No file matches " + given);
        for (string& file : files) file = gdlpath::Clean(file);
        return files;
      }
      if (operation == Operation::symbolicLink) return {given};
      // With /NOEXPAND_PATH, "name/" requires a directory. To remove it, a link to one is not enough.
      const string name = gdlpath::TrimSeparators(given);
      if (operation == Operation::copy && name != given && gdlpath::IsDirectory(name) && !IsRealDirectory(name))
        return {given}; // the directory that the link points to, also with /COPY_SYMLINK
      const bool isDirectory = removes ? IsRealDirectory(name) : gdlpath::IsDirectory(name);
      if (name != given && gdlpath::Exists(name) && !isDirectory)
        e->Throw(given + " is not a directory, remove the separator at the end");
      return {name};
    }

    // Removing "link/." would remove the files in the directory that the link points to, and
    // "$DIR/" is the root directory if DIR is not set.
    void CheckRemovable(EnvT* e, const string& name)
    {
      const string last = gdlpath::Basename(name);
      if (last == "." || last == "..")
        e->Throw("Unable to remove " + name + ", use the real name of the directory");
      if (!IsRealDirectory(name)) return; // a link to the root directory can be removed
      const fs::path path = gdlpath::ToPath(name);
      std::error_code ignored;
      // "/" or "C:\", and also "\\host\share": it is its own parent
      if (!path.has_relative_path() || fs::equivalent(path, path / "..", ignored))
        e->Throw("Unable to remove " + name + ", this is a root directory");
    }

  } // namespace

  void file_delete( EnvT* e)
  {
    const SizeT nParam = e->NParam(1);
    static int noexpand_pathIx = e->KeywordIx("NOEXPAND_PATH");
    static int noexistokIx = e->KeywordIx("ALLOW_NONEXISTENT");
    static int recursiveIx = e->KeywordIx("RECURSIVE");
    static int quietIx = e->KeywordIx("QUIET");
    static int verboseIx = e->KeywordIx("VERBOSE");
    const bool expand = !e->KeywordSet(noexpand_pathIx);
    const bool allowNonexistent = e->KeywordSet(noexistokIx);
    const bool recursive = e->KeywordSet(recursiveIx);
    const bool quiet = e->KeywordSet(quietIx);
    const bool verbose = e->KeywordSet(verboseIx);

    for (SizeT p = 0; p < nParam; ++p) {
      const DStringGDL& names = StringPar(e, p);
      for (SizeT i = 0; i < names.N_Elements(); ++i) try {
        // A name with wildcards stands for the first match, never for more than one file.
        const string name = SourceFiles(e, names[i], expand, Operation::remove).front();
        CheckRemovable(e, name);
        const fs::path path = gdlpath::ToPath(name);
        const bool isDirectory = IsRealDirectory(name);

        std::error_code error;
        if (!gdlpath::Exists(name)) {
          if (allowNonexistent) continue;
          error = std::make_error_code(std::errc::no_such_file_or_directory);
        } else if (recursive) {
          RemoveTree(name, error);
        } else {
          fs::remove(path, error);
        }
        if (error) e->Throw("Unable to delete " + name + ": " + error.message());
        if (verbose && !quiet)
          Message(string("FILE_DELETE: Removed ") + (isDirectory ? "directory: " : "file: ") + name);
      } catch (const GDLException&) {
        if (!quiet) throw;
      }
    }
  }

  namespace {

    // The directory that contains this file.
    fs::path DirectoryOf(const fs::path& file)
    {
      return file.has_parent_path() ? file.parent_path() : fs::path(".");
    }

    // A case-only rename changes one directory entry. Two hard links are distinct
    // entries, and two symbolic links may point to the same file.
    bool IsOtherSpelling(const string& a, const string& b)
    {
      const fs::path from = gdlpath::ToPath(a), to = gdlpath::ToPath(b);
      std::error_code error;
      if (from.filename() == to.filename() || !to.has_filename() || to.filename() == "." || to.filename() == ".." ||
          !fs::equivalent(DirectoryOf(from), DirectoryOf(to), error)) return false;
#ifdef _WIN32
      // Compare the entries in this directory. Following a junction here could
      // turn a rename into a move into the directory that the junction points to.
      const auto name = gdlpath::StoredName(from);
      return name && gdlpath::StoredName(to) == name;
#else
      StatBuffer source{}, destination{};
      if (LinkStat(a.c_str(), &source) || LinkStat(b.c_str(), &destination) ||
          source.st_dev != destination.st_dev || source.st_ino != destination.st_ino) return false;
      if (S_ISDIR(source.st_mode) || source.st_nlink == 1) return true;
      if (S_ISLNK(source.st_mode)) {
        // canonical() follows the link. When the link itself has several names,
        // check that only one entry in this directory has this spelling ignoring case.
        const string name = from.filename().native();
        if (strcasecmp(name.c_str(), to.filename().c_str()) != 0) return false;
        const fs::path directory = DirectoryOf(from);
        fs::directory_iterator entry(directory, error);
        bool found = false;
        for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
          if (strcasecmp(name.c_str(), entry->path().filename().c_str()) != 0) continue;
          if (found) return false;
          found = true;
        }
        if (error) throw GDLException("Unable to read directory: " + directory.native() + ", " + error.message());
        return found;
      }
      // For a file with several names, require the same spelling on disk.
      const fs::path name = fs::canonical(from, error);
      return !error && fs::canonical(to, error) == name;
#endif
    }

    // The files given to FILE_COPY, FILE_MOVE and FILE_LINK, one source and one destination each.
    // Their arguments follow the same rules:
    // - each source goes to the destination with the same index, or all go to a single destination;
    // - a source with wildcards stands for all matching files;
    // - in a destination that is a directory a file keeps its name;
    // - several files need such a destination.
    struct Transfer {
      string source;
      string destination;
      bool inDirectory = false; // the destination is not the name given, but a file in this directory
    };

    std::vector<Transfer> FindTransfers(EnvT* e, Operation operation, bool expand, bool requireDirectory = false)
    {
      e->NParam(2);
      const DStringGDL& sources = StringPar(e, 0);
      const DStringGDL& destinations = StringPar(e, 1);
      const bool toOne = destinations.N_Elements() == 1;
      if (!toOne && sources.N_Elements() != destinations.N_Elements())
        e->Throw("The number of destinations must be one, or the number of sources");

      std::vector<Transfer> transfers;
      for (SizeT i = 0; i < sources.N_Elements(); ++i) {
        const FileListT files = SourceFiles(e, sources[i], expand, operation);
        const string& given = destinations[toOne ? 0 : i];
        const string destination = FileName(given, expand, gdlpath::Access::write);
        const bool mustBeDirectory = requireDirectory || files.size() > 1 || (toOne && sources.N_Elements() > 1);
        bool toDirectory = gdlpath::IsDirectory(destination);
        if (!toDirectory && mustBeDirectory)
          e->Throw("The destination must be an existing directory: " + destination);
        // In a one-to-one move, "dir" to "DIR" can rename the directory itself.
        if (operation == Operation::move && toDirectory && !mustBeDirectory && IsOtherSpelling(files.front(), destination))
          toDirectory = false;
        for (const string& file : files) {
          string name = gdlpath::Basename(file);
          if (name == "..") name = "."; // or else it leads out of the destination
          transfers.push_back({file, toDirectory ? gdlpath::Join(destination, name) : destination, toDirectory});
        }
      }
      return transfers;
    }

    bool IsWritable(const fs::path& file)
    {
      return access(gdlpath::ToString(file).c_str(), W_OK) == 0;
    }

    void CheckExists(EnvT* e, const string& file)
    {
      if (!gdlpath::Exists(file))
        e->Throw("File does not exist: " + file);
    }

    // IDL compares the targets even for FILE_MOVE and FILE_COPY, /COPY_SYMLINK.
    // Check the directory entry too, in case the link is dangling.
    bool IsSameFile(const fs::path& a, const fs::path& b)
    {
      std::error_code ignored;
      if (a.filename() == b.filename() && fs::equivalent(DirectoryOf(a), DirectoryOf(b), ignored)) return true;
      return fs::equivalent(a, b, ignored);
    }

    // Returns false if source and destination are the same file, and that is allowed.
    bool CheckTransfer(EnvT* e, const Transfer& transfer, bool allowSame, bool overwrite)
    {
      const auto& [source, destination, inDirectory] = transfer;
      if (IsSameFile(gdlpath::ToPath(source), gdlpath::ToPath(destination))) {
        if (allowSame) return false;
        e->Throw("Source and destination are the same file: " + source + ", " + destination);
      }
      if (gdlpath::Exists(destination) && !overwrite)
        e->Throw("The destination exists: " + destination);
      return true;
    }

    // A copy into the directory itself would never end.
    void CheckNotInside(EnvT* e, const Transfer& transfer)
    {
      const auto& [source, destination, inDirectory] = transfer;
      std::error_code error;
      const fs::path to = Resolve(gdlpath::ToPath(destination), error);
      if (error) e->Throw("Unable to use the destination " + destination + ": " + error.message());
      if (IsInside(to, gdlpath::ToPath(source)))
        e->Throw("Unable to copy or move a directory into itself: " + source + " to " + destination);
    }

    // A new file or directory that gets its final name when it is complete. Until then the old file
    // with this name is left alone, and an incomplete new one is removed.
    class Replacement {
      const fs::path target;
      fs::path temporary;

    public:
      explicit Replacement(const fs::path& name): target(name)
      {
        std::random_device random;
        do temporary = DirectoryOf(target) / (".gdl" + std::to_string(random()));
        while (gdlpath::Exists(gdlpath::ToString(temporary)));
      }
      ~Replacement()
      {
        if (temporary.empty()) return;
        // The copies of protected directories are protected too.
        const string name = gdlpath::ToString(temporary);
        std::error_code ignored;
        ForEachDirectory(name, [&](const fs::path& directory) {
          fs::permissions(directory, fs::perms::owner_all, fs::perm_options::add, ignored);
        });
        RemoveTree(name, ignored);
      }
      Replacement(const Replacement&) = delete;
      Replacement& operator=(const Replacement&) = delete;

      const fs::path& Name() const { return temporary; }
      // This replaces a link, not the file that it points to.
      void Finish(std::error_code& error)
      {
        fs::rename(temporary, target, error);
        if (!error) temporary.clear();
      }
    };

    // fs::copy_file() is not used here: if a file cannot be read, some versions of it end the program
    // and others report success, and it fails if the permissions cannot be changed. That is so for the
    // file of another user, and on file systems without permissions (FAT).
    void CopyFile(const fs::path& from, const fs::path& to, bool keepTime, std::error_code& error)
    {
      // Read before copying: afterwards this may be the name of another file, or of none.
      const fs::file_status status = fs::status(from, error);
      if (error) return;
      std::error_code unknown, ignored;
      const fs::file_time_type modified = fs::last_write_time(from, unknown);
      if (!fs::is_regular_file(status) || fs::is_other(fs::status(to, ignored))) {
        error = std::make_error_code(std::errc::not_supported);
        return;
      }

      const auto failed = [&error] { error.assign(errno != 0 ? errno : EIO, std::generic_category()); };
      using File = std::unique_ptr<FILE, int (*)(FILE*)>;
      const File in(fopen(gdlpath::ToString(from).c_str(), "rb"), &fclose);
      if (!in) return failed();
      File out(fopen(gdlpath::ToString(to).c_str(), "wb"), &fclose);
      if (!out) return failed();
      // At once: others must not be able to read the copy of a private file.
      fs::permissions(to, (status.permissions() & fs::perms::all) | fs::perms::owner_write, ignored);
      std::vector<char> buffer(64 * 1024);
      size_t count;
      do {
        count = fread(buffer.data(), 1, buffer.size(), in.get());
        if (ferror(in.get()) || fwrite(buffer.data(), 1, count, out.get()) != count) return failed();
      } while (count > 0);
      if (fclose(out.release()) != 0) return failed();
      if (keepTime && !unknown) fs::last_write_time(to, modified, ignored);
      fs::permissions(to, status.permissions(), ignored);
    }

    class Copier {
      EnvT* e;
      ActiveDirectories active;

      void CopyDirectory(const Transfer& transfer)
      {
        const auto& [source, destination, inDirectory] = transfer;
        const fs::path from = gdlpath::ToPath(source), to = gdlpath::ToPath(destination);
        if (!recursive) e->Throw("Use /RECURSIVE to copy the directory " + source);
        // This link may lead anywhere, even to a directory in the source.
        if (gdlpath::IsLink(to))
          e->Throw("Unable to copy the directory " + source + " to " + destination + ", which is a link");
        CheckNotInside(e, transfer);
        if (active.Contains(to))
          e->Throw("Unable to copy " + source + " to " + destination + ", a directory that is being copied");
        if (!active.Enter(from))
          e->Throw("Unable to copy " + source + ", it leads back to a directory that contains it");
        std::error_code error;
        const fs::perms permissions = fs::status(from, error).permissions();
        const bool isNew = !gdlpath::IsDirectory(destination);
        if (!error && isNew) fs::create_directory(to, error);
        FileListT names;
        fs::directory_iterator entry;
        if (!error) entry = fs::directory_iterator(from, error);
        for (const fs::directory_iterator end; !error && entry != end; entry.increment(error)) {
          const auto converted = gdlpath::EntryName(*entry);
          if (!converted) e->Throw("Unable to represent a file name in " + source);
          names.push_back(*converted);
        }
        // On FAT and exFAT, macOS keeps the extended attributes of "a" in "._a" and may create
        // that file together with "a". Copy it first, or else it is already there.
        std::stable_partition(names.begin(), names.end(), [](const string& name) { return name.compare(0, 2, "._") == 0; });
        if (!error)
          for (const string& name : names)
            Copy({gdlpath::Join(source, name), gdlpath::Join(destination, name), true});
        if (error) e->Throw("Unable to copy the directory " + source + " to " + destination + ": " + error.message());
        // At the end: the source may be write-protected.
        std::error_code ignored;
        if (isNew) fs::permissions(to, permissions, ignored);
        active.Leave();
      }

    public:
      bool allowSame = false;
      bool overwrite = false;
      bool force = false;
      bool recursive = false;
      bool copyLinks = false;
      bool keepTime = false; // the copy gets the time of the source, as if it were moved
      bool verbose = false;

      explicit Copier(EnvT* e_): e(e_) {}

      void Copy(const Transfer& transfer)
      {
        const auto& [source, destination, inDirectory] = transfer;
        const fs::path from = gdlpath::ToPath(source), to = gdlpath::ToPath(destination);
        const bool asLink = copyLinks && gdlpath::IsLink(from);
        const bool isDirectory = gdlpath::IsDirectory(source) && !asLink;
        // A directory can be copied over an existing one: this checks the files in it.
        if (!CheckTransfer(e, transfer, allowSame, overwrite || isDirectory)) return;
        if (isDirectory) return CopyDirectory(transfer);

        std::error_code error, ignored;
        const auto copyTo = [&](const fs::path& name) {
          if (asLink) fs::copy_symlink(from, name, error);
          else CopyFile(from, name, keepTime, error);
        };
        // A name given as the destination stands for its file, also if this is a link or has other
        // names (hard links). In a directory such a name is replaced: the file may be anywhere,
        // and even be another one of those to copy.
        const bool isShared = inDirectory && (gdlpath::IsLink(to) || fs::hard_link_count(to, ignored) > 1);
        // A link cannot be written to an existing file, and nothing to a protected one: with /FORCE
        // the name is replaced, also if it is that of a link to a protected file.
        if (gdlpath::Exists(destination) && (asLink || isShared || (force && !IsWritable(to)))) {
          Replacement replacement(to);
          copyTo(replacement.Name());
          // Windows does not replace a protected file.
          if (gdlpath::onWindows && force && !error && !gdlpath::IsLink(to))
            fs::permissions(to, fs::perms::owner_write, fs::perm_options::add, ignored);
          if (!error) replacement.Finish(error);
        } else {
          copyTo(to);
        }
        if (error) e->Throw("Unable to copy " + source + " to " + destination + ": " + error.message());
        if (verbose) Message("FILE_COPY: Copied " + source + " to " + destination);
      }
    };

    // A directory whose permissions do not allow to remove this file, or the files in it.
    std::optional<fs::path> FindProtectedDirectory(const string& file)
    {
      std::optional<fs::path> found;
      const auto check = [&](const fs::path& directory) {
        std::error_code ignored;
        if (!found && !IsWritable(directory) && !fs::is_empty(directory, ignored)) found = directory;
      };
      check(DirectoryOf(gdlpath::ToPath(file)));
      ForEachDirectory(file, check);
      return found;
    }

    // Two results differ if the name stands for another file now, or if the file has been changed.
    // For a link this is about the link itself: it may point to the directory that GDL writes to.
    auto Fingerprint(const string& file, std::error_code& error)
    {
      StatBuffer info{};
      if (LinkStat(file.c_str(), &info) != 0) error.assign(errno, std::generic_category());
#if defined(_WIN32)
      const long nanoseconds = 0; // not known
#elif defined(__APPLE__)
      const long nanoseconds = info.st_mtimespec.tv_nsec;
#else
      const long nanoseconds = info.st_mtim.tv_nsec;
#endif
      return std::make_tuple(info.st_dev, info.st_ino, info.st_size, info.st_mtime, nanoseconds);
    }

    // Like fs::rename(), but between file systems. Windows does this itself for files, and refuses to
    // move directories.
    void MoveByCopy(EnvT* e, const Transfer& transfer, std::error_code& error)
    {
      const auto& [source, destination, inDirectory] = transfer;
      const fs::path to = gdlpath::ToPath(destination);
      // Find out what can go wrong before changing anything.
      if (gdlpath::Exists(destination)) {
        const bool isDirectory = IsRealDirectory(destination);
        if (isDirectory != IsRealDirectory(source))
          error = std::make_error_code(isDirectory ? std::errc::is_a_directory : std::errc::not_a_directory);
        else if (isDirectory && !fs::is_empty(to, error) && !error)
          error = std::make_error_code(std::errc::directory_not_empty);
        if (error) return;
      }
      if (const auto directory = FindProtectedDirectory(source))
        e->Throw("Unable to move " + source + " to another file system, " + gdlpath::ToString(*directory) +
                 " is write-protected");

      const auto original = Fingerprint(source, error);
      if (error) return;
      Copier copier(e);
      copier.recursive = copier.copyLinks = copier.keepTime = true;
      Replacement replacement(to);
      copier.Copy({source, gdlpath::ToString(replacement.Name())});
      // Do not remove what another process has written meanwhile.
      if (Fingerprint(source, error) != original && !error)
        e->Throw("Unable to move " + source + " to another file system, it has been changed meanwhile");
      if (!error) replacement.Finish(error);
      if (error) return;
      RemoveTree(source, error);
      if (error)
        e->Throw(destination + " is complete, but " + source + " could not be removed completely: " + error.message());
    }

  } // namespace

  void file_copy( EnvT* e)
  {
    static int NOEXPAND_PATH = e->KeywordIx("NOEXPAND_PATH");
    static int REQUIRE_DIRECTORY = e->KeywordIx("REQUIRE_DIRECTORY");
    static int ALLOW_SAME = e->KeywordIx("ALLOW_SAME");
    static int OVERWRITE = e->KeywordIx("OVERWRITE");
    static int FORCE = e->KeywordIx("FORCE");
    static int RECURSIVE = e->KeywordIx("RECURSIVE");
    static int COPY_SYMLINK = e->KeywordIx("COPY_SYMLINK");
    static int VERBOSE = e->KeywordIx("VERBOSE");
    Copier copier(e);
    copier.allowSame = e->KeywordSet(ALLOW_SAME);
    copier.overwrite = e->KeywordSet(OVERWRITE);
    copier.force = e->KeywordSet(FORCE);
    copier.recursive = e->KeywordSet(RECURSIVE);
    copier.copyLinks = e->KeywordSet(COPY_SYMLINK);
    copier.verbose = e->KeywordSet(VERBOSE);

    for (const Transfer& transfer : FindTransfers(e, Operation::copy, !e->KeywordSet(NOEXPAND_PATH),
                                                   e->KeywordSet(REQUIRE_DIRECTORY))) {
      CheckExists(e, transfer.source);
      copier.Copy(transfer);
    }
  }

  void file_link( EnvT* e)
  {
    static int NOEXPAND_PATH = e->KeywordIx("NOEXPAND_PATH");
    static int ALLOW_SAME = e->KeywordIx("ALLOW_SAME");
    static int HARDLINK = e->KeywordIx("HARDLINK");
    static int VERBOSE = e->KeywordIx("VERBOSE");
    // A symbolic link contains the name, not the file: a relative name starts at the directory of
    // the link, and the file does not have to exist (yet).
    const bool isHard = e->KeywordSet(HARDLINK);
    const Operation operation = isHard ? Operation::hardLink : Operation::symbolicLink;
    for (const Transfer& transfer : FindTransfers(e, operation, !e->KeywordSet(NOEXPAND_PATH))) {
      if (!CheckTransfer(e, transfer, e->KeywordSet(ALLOW_SAME), false)) continue;
      const auto& [source, destination, inDirectory] = transfer;
      const fs::path from = gdlpath::ToPath(source), to = gdlpath::ToPath(destination);
      std::error_code error;
      if (isHard) fs::create_hard_link(from, to, error);
      else if (fs::is_directory(DirectoryOf(to) / from, error)) fs::create_directory_symlink(from, to, error);
      else fs::create_symlink(from, to, error);
      if (error) e->Throw("Unable to link " + source + " to " + destination + ": " + error.message());
      if (e->KeywordSet(VERBOSE)) Message("FILE_LINK: Linked " + source + " to " + destination);
    }
  }

  void file_move( EnvT* e)
  {
    static int NOEXPAND_PATH = e->KeywordIx("NOEXPAND_PATH");
    static int REQUIRE_DIRECTORY = e->KeywordIx("REQUIRE_DIRECTORY");
    static int ALLOW_SAME = e->KeywordIx("ALLOW_SAME");
    static int OVERWRITE = e->KeywordIx("OVERWRITE");
    static int VERBOSE = e->KeywordIx("VERBOSE");
    for (const Transfer& transfer : FindTransfers(e, Operation::move, !e->KeywordSet(NOEXPAND_PATH),
                                                   e->KeywordSet(REQUIRE_DIRECTORY))) {
      CheckExists(e, transfer.source);
      CheckRemovable(e, transfer.source);
      const auto& [source, destination, inDirectory] = transfer;
      if (inDirectory || !IsOtherSpelling(source, destination)) {
        if (!CheckTransfer(e, transfer, e->KeywordSet(ALLOW_SAME), e->KeywordSet(OVERWRITE))) continue;
        if (IsRealDirectory(source)) CheckNotInside(e, transfer);
      }
      std::error_code error;
      fs::rename(gdlpath::ToPath(source), gdlpath::ToPath(destination), error);
      if (error == std::errc::cross_device_link) {
        error.clear();
        MoveByCopy(e, transfer, error);
      }
      if (error) e->Throw("Unable to move " + source + " to " + destination + ": " + error.message());
      if (e->KeywordSet(VERBOSE)) Message("FILE_MOVE: Moved " + source + " to " + destination);
    }
  }

} // namespace lib
