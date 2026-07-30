#ifndef QSEARCH_SEARCH_H
#define QSEARCH_SEARCH_H

#include <string>
#include <vector>

#include "extract.h"

// A single match result
struct MatchResult {
    size_t line_number;       // 1-indexed line number
    size_t column;            // 0-indexed column (start of match)
    std::string line;         // Full line content
    std::string match_text;   // The matched text
    std::vector<std::string> context_before;
    std::vector<std::string> context_after;
};

// Per-file search results
struct FileResults {
    std::string path;
    FileType type;
    std::vector<MatchResult> matches;
};

// Search mode
enum class SearchMode {
    Literal,        // Plain string search (fixed strings)
    CaseInsensitive,// Case-insensitive literal
    Regex,          // Extended regex (ECMAScript)
    Field,          // Field-aware search (for bib, tex, json, yaml, etc.)
};

// Field search configuration
struct FieldConfig {
    std::string field_name;       // The field to search for
    bool show_value_only = false; // Show only the field value, not the whole line
};

// Search options
struct SearchOptions {
    SearchMode mode = SearchMode::Literal;
    bool ignore_case = false;      // case-insensitive (independent of mode)
    int context_before = 0;
    int context_after = 0;
    bool whole_word = false;

    // Field mode options
    FieldConfig field;

    // Limits
    size_t max_count_per_file = 0; // 0 = unlimited
};

// Search a text string for a pattern
// Returns a vector of MatchResult, one per match found
std::vector<MatchResult> search_text(
    const std::string& text,
    const std::string& pattern,
    const SearchOptions& opts
);

// Search a file and return structured results
// If force_type is not FileType::Unknown, overrides auto-detection
FileResults search_file(
    const std::string& path,
    const std::string& pattern,
    const SearchOptions& opts,
    FileType force_type = FileType::Unknown
);

// Recursively search a directory
std::vector<FileResults> search_directory(
    const std::string& dir_path,
    const std::string& pattern,
    const SearchOptions& opts,
    const std::vector<std::string>& glob_include = {},
    const std::vector<std::string>& glob_exclude = {},
    FileType force_type = FileType::Unknown
);

// Generate field-aware regex pattern for a given file type and field name
// Returns empty string if no predefined pattern exists
std::string field_pattern_for(FileType type, const std::string& field_name);

// List supported field patterns for a file type (for --help)
const char* field_help_text();

#endif // QSEARCH_SEARCH_H
