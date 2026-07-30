#include "extract.h"
#include "search.h"
#include "output.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// Version info
// ---------------------------------------------------------------------------

static const char* VERSION = "1.0.0";

// ---------------------------------------------------------------------------
// Help text
// ---------------------------------------------------------------------------

static const char* HELP_TEXT = R"(qsearch — fast document field search tool

Usage:
  qsearch [options] <pattern> [path...]

Search for a pattern in files (including PDF, DOCX, LaTeX, BibTeX, JSON, YAML).
If no path is given, searches the current directory recursively.

Options:
  Search modes:
    -F, --fixed-strings       Treat pattern as literal (default)
    -E, --extended-regexp     Extended regex (ECMAScript)
    -i, --ignore-case         Case-insensitive search
    -w, --word-regexp         Match whole words only
    -f, --field <name>        Field-aware search (see below)

  Context control:
    -C, --context <N>         Show N lines of context (default: 2)
    -A, --after-context <N>   Show N lines after each match
    -B, --before-context <N>  Show N lines before each match

  Output control:
    --color <when>            Color output: auto, always, never (default: auto)
    --json                    Output results as JSON
    -c, --count               Print only match count per file
    -l, --files-with-matches  Print only filenames with matches
    -q, --quiet               Suppress normal output; exit with status
    -n, --no-filename         Suppress filename in output

  File filtering:
    -t, --type <type>         Force file type (text, pdf, docx, tex, bib, json,
                              yaml, csv, html, xml, py, cpp, java, auto)
    --include <glob>          Include files matching glob (e.g., "*.md")
    --exclude <glob>          Exclude files matching glob (e.g., "*.log")
    --type-list               List supported file types

  Limits:
    --max-count <N>           Stop after N matches per file (default: no limit)

  Other:
    -h, --help                Show this help message
    --version                 Show version information

Field mode (--field):
  Search for structured fields in documents. Combine with a content pattern
  to filter field values.

  Examples:
    qsearch --field author references.bib
    qsearch --field section --include "*.tex"
    qsearch --field title draft.md
    qsearch --field author Shannon references.bib

  Field patterns are auto-detected from file type.

Examples:
  qsearch "key phrase"                          Search current directory
  qsearch -i "pattern" file.txt                 Case-insensitive search
  qsearch -C 5 "pattern" dir/                   5 lines of context
  qsearch -E "foo.*bar" file.tex                Regex search
  qsearch --field author references.bib         Find all author entries
  qsearch --json "pattern" *.md                 JSON output
  qsearch --type pdf "quantum" doc.pdf          Explicit PDF mode
)";

// ---------------------------------------------------------------------------
// Argument parsing
// ---------------------------------------------------------------------------

struct CliOptions {
    std::string pattern;
    std::vector<std::string> paths;
    SearchOptions search_opts;
    OutputOptions output_opts;
    std::vector<std::string> glob_include;
    std::vector<std::string> glob_exclude;
    std::string force_type;
    bool show_help = false;
    bool show_version = false;
    bool show_type_list = false;
};

static bool parse_int(const char* arg, int& val) {
    char* end = nullptr;
    long v = strtol(arg, &end, 10);
    if (end == arg || *end != '\0') return false;
    val = static_cast<int>(v);
    return true;
}

static bool is_flag(const char* s, const char* long_form, const char* short_form = nullptr) {
    if (long_form && strcmp(s, long_form) == 0) return true;
    if (short_form && strcmp(s, short_form) == 0) return true;
    return false;
}

static CliOptions parse_args(int argc, char* argv[]) {
    CliOptions opts;
    opts.search_opts.mode = SearchMode::Literal;
    opts.search_opts.context_before = 2;
    opts.search_opts.context_after = 2;
    opts.output_opts.context_before = 2;
    opts.output_opts.context_after = 2;
    opts.output_opts.color = ColorMode::Auto;

    int i = 1;
    bool positional_expected = false;

    while (i < argc) {
        const char* arg = argv[i];

        if (positional_expected || arg[0] != '-') {
            // Positional arguments: first is pattern, rest are paths
            if (opts.pattern.empty()) {
                // In field mode, check if this positional arg is a file path or content pattern
                if (opts.search_opts.mode == SearchMode::Field) {
                    // Heuristic: if it exists as a file or has a known extension, treat as path
                    fs::path p(arg);
                    if (fs::exists(p) || detect_type(arg) != FileType::Unknown) {
                        opts.paths.push_back(arg);
                    } else {
                        // Treat as content pattern to filter field values
                        opts.pattern = arg;
                    }
                } else {
                    opts.pattern = arg;
                }
            } else {
                opts.paths.push_back(arg);
            }
            positional_expected = false;
            i++;
            continue;
        }

        // Flag arguments
        if (is_flag(arg, "--help", "-h")) {
            opts.show_help = true;
            i++;
        } else if (is_flag(arg, "--version")) {
            opts.show_version = true;
            i++;
        } else if (is_flag(arg, "--type-list")) {
            opts.show_type_list = true;
            i++;
        } else if (is_flag(arg, "--fixed-strings", "-F")) {
            opts.search_opts.mode = SearchMode::Literal;
            i++;
        } else if (is_flag(arg, "--extended-regexp", "-E")) {
            if (opts.search_opts.mode != SearchMode::Field) {
                opts.search_opts.mode = SearchMode::Regex;
            }
            i++;
        } else if (is_flag(arg, "--ignore-case", "-i")) {
            opts.search_opts.ignore_case = true;
            if (opts.search_opts.mode == SearchMode::Literal) {
                opts.search_opts.mode = SearchMode::CaseInsensitive;
            }
            i++;
        } else if (strcmp(arg, "--") == 0) {
            // POSIX -- option terminator: treat remaining args as positional
            positional_expected = true;
            i++;
        } else if (is_flag(arg, "--word-regexp", "-w")) {
            opts.search_opts.whole_word = true;
            i++;
        } else if (is_flag(arg, "--json")) {
            opts.output_opts.json_output = true;
            i++;
        } else if (is_flag(arg, "--quiet", "-q")) {
            opts.output_opts.quiet = true;
            i++;
        } else if (is_flag(arg, "--count", "-c")) {
            opts.output_opts.count_only = true;
            i++;
        } else if (is_flag(arg, "--files-with-matches", "-l")) {
            opts.output_opts.files_with_matches = true;
            i++;
        } else if (is_flag(arg, "--no-filename", "-n")) {
            opts.output_opts.show_filename = false;
            i++;
        } else if (strcmp(arg, "--field") == 0 || strcmp(arg, "-f") == 0) {
            opts.search_opts.mode = SearchMode::Field;
            if (i + 1 < argc) {
                opts.search_opts.field.field_name = argv[i + 1];
                i += 2;
            } else {
                std::cerr << "Error: --field requires a field name argument\n";
                i++;
            }
        } else if (strcmp(arg, "--context") == 0 || strcmp(arg, "-C") == 0) {
            if (i + 1 < argc && parse_int(argv[i + 1], opts.search_opts.context_before)) {
                opts.search_opts.context_after = opts.search_opts.context_before;
                opts.output_opts.context_before = opts.search_opts.context_before;
                opts.output_opts.context_after = opts.search_opts.context_after;
                i += 2;
            } else {
                std::cerr << "Error: --context requires a number\n";
                i++;
            }
        } else if (strcmp(arg, "--after-context") == 0 || strcmp(arg, "-A") == 0) {
            if (i + 1 < argc && parse_int(argv[i + 1], opts.search_opts.context_after)) {
                opts.output_opts.context_after = opts.search_opts.context_after;
                i += 2;
            } else {
                std::cerr << "Error: --after-context requires a number\n";
                i++;
            }
        } else if (strcmp(arg, "--before-context") == 0 || strcmp(arg, "-B") == 0) {
            if (i + 1 < argc && parse_int(argv[i + 1], opts.search_opts.context_before)) {
                opts.output_opts.context_before = opts.search_opts.context_before;
                i += 2;
            } else {
                std::cerr << "Error: --before-context requires a number\n";
                i++;
            }
        } else if (strcmp(arg, "--color") == 0) {
            if (i + 1 < argc) {
                const char* val = argv[i + 1];
                if (strcmp(val, "auto") == 0) opts.output_opts.color = ColorMode::Auto;
                else if (strcmp(val, "always") == 0) opts.output_opts.color = ColorMode::Always;
                else if (strcmp(val, "never") == 0) opts.output_opts.color = ColorMode::Never;
                else std::cerr << "Warning: unknown color mode '" << val << "', using auto\n";
                i += 2;
            } else {
                std::cerr << "Error: --color requires auto|always|never\n";
                i++;
            }
        } else if (strcmp(arg, "--type") == 0 || strcmp(arg, "-t") == 0) {
            if (i + 1 < argc) {
                opts.force_type = argv[i + 1];
                i += 2;
            } else {
                std::cerr << "Error: --type requires a type name\n";
                i++;
            }
        } else if (strcmp(arg, "--include") == 0) {
            if (i + 1 < argc) {
                opts.glob_include.push_back(argv[i + 1]);
                i += 2;
            } else {
                std::cerr << "Error: --include requires a glob pattern\n";
                i++;
            }
        } else if (strcmp(arg, "--exclude") == 0) {
            if (i + 1 < argc) {
                opts.glob_exclude.push_back(argv[i + 1]);
                i += 2;
            } else {
                std::cerr << "Error: --exclude requires a glob pattern\n";
                i++;
            }
        } else if (strcmp(arg, "--max-count") == 0) {
            int val;
            if (i + 1 < argc && parse_int(argv[i + 1], val) && val >= 0) {
                opts.search_opts.max_count_per_file = static_cast<size_t>(val);
                i += 2;
            } else {
                std::cerr << "Error: --max-count requires a non-negative integer\n";
                i++;
            }
        } else if (arg[0] == '-' && arg[1] == '-' && strncmp(arg, "--", 2) == 0) {
            // Unknown long option
            std::cerr << "Error: unknown option '" << arg << "'\n";
            i++;
        } else {
            // Unknown short option or bare argument starting with '-'
            std::cerr << "Error: unknown option '" << arg << "'\n";
            i++;
        }
    }

    return opts;
}

// Convert a type name string to FileType
static FileType parse_force_type(const std::string& name) {
    if (name == "text" || name == "txt") return FileType::Text;
    if (name == "tex" || name == "latex") return FileType::Tex;
    if (name == "bib" || name == "bibtex") return FileType::Bib;
    if (name == "json") return FileType::Json;
    if (name == "yaml" || name == "yml") return FileType::Yaml;
    if (name == "csv") return FileType::Csv;
    if (name == "pdf") return FileType::Pdf;
    if (name == "docx" || name == "word") return FileType::Docx;
    if (name == "html" || name == "htm") return FileType::Html;
    if (name == "xml") return FileType::Xml;
    if (name == "py" || name == "python") return FileType::Python;
    if (name == "cpp" || name == "c" || name == "cxx") return FileType::Cpp;
    if (name == "java") return FileType::Java;
    return FileType::Unknown;
}

// ---------------------------------------------------------------------------
// Main search dispatch
// ---------------------------------------------------------------------------

int run_search(const CliOptions& opts) {
    FileType force_type = FileType::Unknown;
    if (!opts.force_type.empty()) {
        force_type = parse_force_type(opts.force_type);
        if (force_type == FileType::Unknown) {
            std::cerr << "qsearch: unknown type '" << opts.force_type
                      << "'; use --type-list to see available types\n";
            return 2;
        }
    }
    OutputOptions out_opts = opts.output_opts;

    // Ensure context parity between search and output
    out_opts.context_before = opts.search_opts.context_before;
    out_opts.context_after = opts.search_opts.context_after;

    // Determine search paths
    std::vector<std::string> paths = opts.paths;

    if (paths.empty()) {
        paths.push_back(".");
    }

    std::vector<FileResults> all_results;
    bool had_error = false;

    for (const auto& path : paths) {
        fs::path p(path);

        if (!fs::exists(p)) {
            std::cerr << "qsearch: '" << path << "': No such file or directory\n";
            had_error = true;
            continue;
        }

        if (fs::is_directory(p)) {
            // Recursive directory search
            auto dir_results = search_directory(p.string(), opts.pattern,
                                                 opts.search_opts,
                                                 opts.glob_include,
                                                 opts.glob_exclude,
                                                 force_type);
            all_results.insert(all_results.end(),
                               std::make_move_iterator(dir_results.begin()),
                               std::make_move_iterator(dir_results.end()));
        } else if (fs::is_regular_file(p)) {
            auto file_result = search_file(p.string(), opts.pattern, opts.search_opts, force_type);
            if (!file_result.matches.empty()) {
                all_results.push_back(std::move(file_result));
            }
        }
    }

    print_results(all_results, out_opts);

    if (!all_results.empty()) return 0;
    return had_error ? 2 : 1;
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------

int main(int argc, char* argv[]) {
    auto opts = parse_args(argc, argv);

    // Handle help / version / type-list
    if (opts.show_help) {
        std::cout << HELP_TEXT;
        return 0;
    }

    if (opts.show_version) {
        std::cout << "qsearch version " << VERSION << "\n";
        return 0;
    }

    if (opts.show_type_list) {
        std::cout << "Supported file types:\n";
        std::cout << "  auto  - auto-detect by extension (default)\n";
        std::cout << "  text  - plain text (.txt, .md, .log, .rst, ...)\n";
        std::cout << "  tex   - LaTeX (.tex, .sty, .cls, .ltx)\n";
        std::cout << "  bib   - BibTeX (.bib)\n";
        std::cout << "  json  - JSON (.json)\n";
        std::cout << "  yaml  - YAML (.yml, .yaml)\n";
        std::cout << "  csv   - CSV (.csv)\n";
        std::cout << "  pdf   - PDF (.pdf) - requires pdftotext\n";
        std::cout << "  docx  - Word (.docx) - requires pandoc\n";
        std::cout << "  html  - HTML (.html, .htm, .xhtml)\n";
        std::cout << "  xml   - XML (.xml)\n";
        std::cout << "  py    - Python (.py)\n";
        std::cout << "  cpp   - C/C++ (.cpp, .h, .hpp, .c, .cc)\n";
        std::cout << "  java  - Java (.java)\n";
        return 0;
    }

    // Pattern can come from --field <name> when field mode is active
    bool has_pattern = !opts.pattern.empty() ||
                      (opts.search_opts.mode == SearchMode::Field &&
                       !opts.search_opts.field.field_name.empty());
    if (!has_pattern) {
        std::cerr << "qsearch: missing search pattern\n";
        std::cerr << "Usage: qsearch [options] <pattern> [path...]\n";
        std::cerr << "Try 'qsearch --help' for more information.\n";
        return 1;
    }

    return run_search(opts);
}
