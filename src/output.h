#ifndef QSEARCH_OUTPUT_H
#define QSEARCH_OUTPUT_H

#include <string>
#include <vector>

#include "search.h"

enum class ColorMode {
    Auto,
    Always,
    Never
};

struct OutputOptions {
    ColorMode color = ColorMode::Auto;
    bool show_filename = true;
    bool json_output = false;
    bool quiet = false;
    bool count_only = false;
    bool files_with_matches = false;
    bool show_context_line_numbers = true;
    int context_before = 0;
    int context_after = 0;
};

// Check if stdout is a terminal
bool is_terminal();

// Print search results to stdout
void print_results(
    const std::vector<FileResults>& results,
    const OutputOptions& opts
);

// Print a single file's results
void print_file_results(
    const FileResults& results,
    const OutputOptions& opts,
    bool show_header = true,
    bool is_multi_file = false
);

// Print JSON output
void print_json(
    const std::vector<FileResults>& results,
    const OutputOptions& opts
);

// Print summary (counts, files with matches)
void print_summary(
    const std::vector<FileResults>& results,
    const OutputOptions& opts
);

#endif // QSEARCH_OUTPUT_H
