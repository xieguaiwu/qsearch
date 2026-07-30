#include "search.h"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>
#include <system_error>

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------
// String utilities
// ---------------------------------------------------------------------------

static std::string to_lower(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        out += static_cast<char>(std::tolower(c));
    }
    return out;
}

static bool is_word_char(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

// ---------------------------------------------------------------------------
// Line-based text splitting
// ---------------------------------------------------------------------------

struct LineInfo {
    size_t number;        // 1-indexed
    size_t offset;        // byte offset of line start in text
    size_t length;        // length of line (excluding newline)
    std::string content;  // the line text (without newline)
};

static std::vector<LineInfo> split_lines(const std::string& text) {
    std::vector<LineInfo> lines;
    size_t offset = 0;
    size_t line_num = 1;

    while (offset < text.size()) {
        auto nl = text.find('\n', offset);
        size_t line_end = (nl == std::string::npos) ? text.size() : nl;
        // Handle \r\n
        size_t content_end = line_end;
        if (content_end > offset && text[content_end - 1] == '\r') {
            content_end--;
        }
        lines.push_back({line_num++, offset, content_end - offset,
                         text.substr(offset, content_end - offset)});
        offset = (nl == std::string::npos) ? text.size() : nl + 1;
    }
    return lines;
}

// ---------------------------------------------------------------------------
// Boyer-Moore-Horspool for fast literal search
// ---------------------------------------------------------------------------

class BoyerMoore {
public:
    explicit BoyerMoore(const std::string& pattern, bool case_insensitive = false)
        : pattern_(pattern), case_insensitive_(case_insensitive) {

        pat_len_ = pattern_.size();
        if (pat_len_ == 0) return;

        std::string pat = case_insensitive_ ? to_lower(pattern_) : pattern_;

        // Build bad-character skip table
        skip_.resize(256, static_cast<int>(pat_len_));
        for (size_t i = 0; i + 1 < pat_len_; ++i) {
            unsigned char c = static_cast<unsigned char>(pat[i]);
            skip_[c] = static_cast<int>(pat_len_ - 1 - i);
        }
    }

    // Find first occurrence starting at or after `pos`
    size_t find_in(const std::string& text, size_t pos = 0) const {
        if (pat_len_ == 0) return 0;
        if (pos >= text.size()) return std::string::npos;

        std::string txt = case_insensitive_ ? to_lower(text.substr(pos)) : text.substr(pos);
        size_t n = txt.size();
        size_t m = pat_len_;

        if (m > n) return std::string::npos;

        size_t i = m - 1; // current position in text (relative)
        while (i < n) {
            size_t j = m - 1;
            while (j < m && txt[i] == pattern_[j]) {
                if (j == 0) return pos + (i - (m - 1));
                i--;
                j--;
            }
            unsigned char c = static_cast<unsigned char>(txt[i]);
            int skip = skip_[c];
            i += std::max(1, skip);
        }
        return std::string::npos;
    }

    // Find all occurrences
    std::vector<size_t> find_all(const std::string& text, size_t pos = 0) const {
        std::vector<size_t> results;
        while (true) {
            pos = find_in(text, pos);
            if (pos == std::string::npos) break;
            results.push_back(pos);
            pos += 1; // Advance by 1 to find overlapping matches
        }
        return results;
    }

private:
    std::string pattern_;
    bool case_insensitive_ = false;
    size_t pat_len_ = 0;
    std::vector<int> skip_;
};

// ---------------------------------------------------------------------------
// Whole-word check
// ---------------------------------------------------------------------------

static bool is_whole_word_match(const std::string& line, size_t col, size_t match_len) {
    // Check character before match
    if (col > 0 && is_word_char(line[col - 1])) return false;
    // Check character after match
    if (col + match_len < line.size() && is_word_char(line[col + match_len])) return false;
    return true;
}

// ---------------------------------------------------------------------------
// Core search implementations
// ---------------------------------------------------------------------------

static std::vector<MatchResult> search_literal(
    const std::vector<LineInfo>& lines,
    const std::string& pattern,
    const SearchOptions& opts)
{
    std::vector<MatchResult> results;
    BoyerMoore bm(pattern, opts.mode == SearchMode::CaseInsensitive);

    for (const auto& line : lines) {
        if (opts.max_count_per_file > 0 && results.size() >= opts.max_count_per_file) {
            break;
        }

        std::string search_in = (opts.mode == SearchMode::CaseInsensitive)
                                ? to_lower(line.content)
                                : line.content;
        std::string search_pat = (opts.mode == SearchMode::CaseInsensitive)
                                 ? to_lower(pattern)
                                 : pattern;

        size_t col = 0;
        while ((col = search_in.find(search_pat, col)) != std::string::npos) {
            if (opts.max_count_per_file > 0 && results.size() >= opts.max_count_per_file) {
                break;
            }

            if (!opts.whole_word || is_whole_word_match(line.content, col, search_pat.size())) {
                results.push_back({line.number, col, line.content,
                                   line.content.substr(col, search_pat.size()),
                                   {}, {}});
            }
            col += 1;
        }
    }
    return results;
}

static std::vector<MatchResult> search_regex(
    const std::vector<LineInfo>& lines,
    const std::string& pattern,
    const SearchOptions& opts)
{
    std::vector<MatchResult> results;
    std::regex::flag_type flags = std::regex::ECMAScript;
    if (opts.mode == SearchMode::CaseInsensitive) {
        flags |= std::regex::icase;
    }

    std::regex re;
    try {
        re = std::regex(pattern, flags);
    } catch (const std::regex_error&) {
        // Invalid regex; return empty results
        return results;
    }

    for (const auto& line : lines) {
        if (opts.max_count_per_file > 0 && results.size() >= opts.max_count_per_file) {
            break;
        }

        auto words_begin = std::sregex_iterator(line.content.begin(), line.content.end(), re);
        auto words_end = std::sregex_iterator();

        for (auto it = words_begin; it != words_end; ++it) {
            if (opts.max_count_per_file > 0 && results.size() >= opts.max_count_per_file) {
                break;
            }

            const auto& match = *it;
            size_t col = static_cast<size_t>(match.position());

            if (!opts.whole_word || is_whole_word_match(line.content, col, match.length())) {
                results.push_back({line.number, col, line.content, match.str(), {}, {}});
            }
        }
    }
    return results;
}

// ---------------------------------------------------------------------------
// Field-aware search
// ---------------------------------------------------------------------------

std::string field_pattern_for(FileType type, const std::string& field_name) {
    // Escape special regex characters in field name
    std::string esc_field;
    for (char c : field_name) {
        if (c == '.' || c == '\\' || c == '*' || c == '+' || c == '?' ||
            c == '(' || c == ')' || c == '[' || c == ']' || c == '{' ||
            c == '}' || c == '^' || c == '$' || c == '|') {
            esc_field += '\\';
        }
        esc_field += c;
    }

    switch (type) {
        case FileType::Bib:
            // BibTeX: @entry{key, field = {value}, ...}
            // Also handles field = "value"
            return "^\\s*" + esc_field + "\\s*[=:]\\s*";

        case FileType::Tex:
            // LaTeX: \field{value} or \field[opt]{value}
            return "\\\\" + esc_field + "(?:\\[[^\\]]*\\])?\\{";

        case FileType::Json:
            // JSON: "field": "value" or "field": value
            return "\"" + esc_field + "\"\\s*:";

        case FileType::Yaml:
            // YAML: field: value
            return "^" + esc_field + "\\s*:";

        case FileType::Text:
            // Markdown heading: # field, ## field, etc.
            // Or markdown metadata: field: value
            return "^(?:#{1,6}\\s+.*" + esc_field + ".*|" + esc_field + "\\s*:.*)$";

        case FileType::Html:
            // HTML: <tag>field</tag> or id="field" or name="field"
            return "(?:<[^>]*\\b(?:id|name|class)\\s*=\\s*[\"']?" + esc_field +
                   "[\"']?[^>]*>|<[^>]+>" + esc_field + "</[^>]+>)";

        case FileType::Csv:
            // CSV: show lines where field_name appears as a column header
            return "(^|,)\\s*" + esc_field + "\\s*(,|$)";

        default:
            // Generic: field = value, field: value, field value
            return "(?:^|\\s)" + esc_field + "\\s*[:=]\\s*";
    }
}

const char* field_help_text() {
    return R"(
Field mode searches for structure-aware fields in documents:

  File Type   | Field Examples                  | What it matches
  ------------+--------------------------------+--------------------------------------
  BibTeX      | author, title, year, doi       | @entry{..., field = {value}}
  LaTeX       | section, subsection, label     | \section{...}, \label{...}
  JSON        | (any key)                      | "key": value
  YAML        | (any key)                      | key: value
  Markdown    | (any heading or key)           | # Heading, key: value metadata
  HTML        | id, class, name, tag names     | <tag id="field">, <tag>field</tag>
  CSV         | (column name)                  | column header position

Usage: qsearch --field <name> [other options] [path...]
)";
}

static std::vector<MatchResult> search_field_mode(
    const std::vector<LineInfo>& lines,
    const std::string& pattern,
    const SearchOptions& opts)
{
    if (opts.field.field_name.empty()) {
        // No field specified; fall back to literal search
        return search_literal(lines, pattern, opts);
    }

    // Use regex to match field patterns
    // We search line-by-line using the appropriate field pattern
    FileType type_for_pattern = FileType::Text;
    // Try to infer from pattern or use generic

    auto field_pat = field_pattern_for(type_for_pattern, opts.field.field_name);

    SearchOptions regex_opts = opts;
    regex_opts.mode = SearchMode::Regex;
    regex_opts.field.field_name.clear(); // prevent recursion

    auto all_matches = search_regex(lines, field_pat, regex_opts);

    // If no matches with generic pattern, try each file type
    if (all_matches.empty()) {
        FileType types_to_try[] = {
            FileType::Bib, FileType::Tex, FileType::Json,
            FileType::Yaml, FileType::Html, FileType::Text
        };
        for (auto ft : types_to_try) {
            field_pat = field_pattern_for(ft, opts.field.field_name);
            all_matches = search_regex(lines, field_pat, regex_opts);
            if (!all_matches.empty()) break;
        }
    }

    // If user also specified a content pattern, filter matches by that pattern
    if (!pattern.empty() && !all_matches.empty()) {
        std::vector<MatchResult> filtered;
        BoyerMoore bm(pattern, opts.mode == SearchMode::CaseInsensitive);
        for (auto& m : all_matches) {
            if (bm.find_in(m.line) != std::string::npos) {
                filtered.push_back(std::move(m));
            }
        }
        return filtered;
    }

    return all_matches;
}

// ---------------------------------------------------------------------------
// Public API
// ---------------------------------------------------------------------------

std::vector<MatchResult> search_text(
    const std::string& text,
    const std::string& pattern,
    const SearchOptions& opts)
{
    if (text.empty() || pattern.empty()) return {};

    auto lines = split_lines(text);

    std::vector<MatchResult> results;

    switch (opts.mode) {
        case SearchMode::Literal:
        case SearchMode::CaseInsensitive:
            results = search_literal(lines, pattern, opts);
            break;
        case SearchMode::Regex:
            results = search_regex(lines, pattern, opts);
            break;
        case SearchMode::Field:
            results = search_field_mode(lines, pattern, opts);
            break;
    }

    // Attach context
    if (opts.context_before > 0 || opts.context_after > 0) {
        for (auto& match : results) {
            size_t idx = match.line_number; // 1-indexed
            for (int i = 1; i <= opts.context_before; ++i) {
                if (idx > i) {
                    match.context_before.push_back(lines[idx - i - 1].content);
                }
            }
            std::reverse(match.context_before.begin(), match.context_before.end());

            for (int i = 1; i <= opts.context_after; ++i) {
                if (idx + i <= lines.size()) {
                    match.context_after.push_back(lines[idx + i - 1].content);
                }
            }
        }
    }

    return results;
}

FileResults search_file(
    const std::string& path,
    const std::string& pattern,
    const SearchOptions& opts)
{
    FileResults result;
    result.path = path;
    result.type = detect_type(path);

    auto extracted = extract_text(path, result.type);
    if (!extracted.success) {
        return result;
    }

    // Copy field config into search options
    SearchOptions search_opts = opts;

    // For field mode, detect best pattern based on file type
    if (search_opts.mode == SearchMode::Field && !search_opts.field.field_name.empty()) {
        // Use file-type-specific pattern
        search_opts.mode = SearchMode::Regex;
        auto field_pat = field_pattern_for(result.type, search_opts.field.field_name);

        auto field_matches = search_text(extracted.content, field_pat, search_opts);

        // If user also specified a content filter pattern
        if (!pattern.empty()) {
            SearchOptions filter_opts;
            filter_opts.mode = SearchMode::CaseInsensitive;
            auto content_matches = search_text(extracted.content, pattern, filter_opts);

            // Intersect: keep field matches whose line number matches a content match
            // or whose line number is within context of a content match
            if (!content_matches.empty()) {
                std::vector<MatchResult> intersected;
                for (auto& fm : field_matches) {
                    for (auto& cm : content_matches) {
                        if (fm.line_number == cm.line_number ||
                            (fm.line_number >= cm.line_number - 1 &&
                             fm.line_number <= cm.line_number + 1)) {
                            intersected.push_back(fm);
                            break;
                        }
                    }
                }
                result.matches = std::move(intersected);
            } else {
                result.matches = std::move(field_matches);
            }
        } else {
            result.matches = std::move(field_matches);
        }

        // Restore mode for consistency
        search_opts.mode = SearchMode::Field;
    } else {
        result.matches = search_text(extracted.content, pattern, search_opts);
    }

    return result;
}

std::vector<FileResults> search_directory(
    const std::string& dir_path,
    const std::string& pattern,
    const SearchOptions& opts,
    const std::vector<std::string>& glob_include,
    const std::vector<std::string>& glob_exclude)
{
    std::vector<FileResults> all_results;
    fs::path root(dir_path);

    if (!fs::exists(root) || !fs::is_directory(root)) {
        return all_results;
    }

    // Build simple glob patterns
    auto matches_glob = [](const std::string& name,
                           const std::vector<std::string>& globs) -> bool {
        if (globs.empty()) return true;
        for (const auto& g : globs) {
            // Very simple glob: check extension match via *
            if (g == "*") return true;
            if (g.size() > 1 && g[0] == '*' && g[1] == '.') {
                std::string ext = g.substr(1);
                if (name.size() >= ext.size() &&
                    name.substr(name.size() - ext.size()) == ext) {
                    return true;
                }
            }
            // Exact match
            if (name == g) return true;
        }
        return false;
    };

    std::error_code ec;
    for (const auto& entry : fs::recursive_directory_iterator(root, ec)) {
        if (!fs::is_regular_file(entry.path())) continue;

        auto path_str = entry.path().string();
        auto filename = entry.path().filename().string();

        // Skip hidden files/dirs by default
        if (filename[0] == '.') continue;

        // Apply glob filters
        if (!glob_include.empty() && !matches_glob(filename, glob_include)) {
            continue;
        }
        if (!glob_exclude.empty() && matches_glob(filename, glob_exclude)) {
            continue;
        }

        // Skip binary files that we can't handle
        auto ft = detect_type(path_str);
        if (ft == FileType::Unknown) continue;

        auto file_results = search_file(path_str, pattern, opts);
        if (!file_results.matches.empty()) {
            all_results.push_back(std::move(file_results));
        }
    }

    return all_results;
}
