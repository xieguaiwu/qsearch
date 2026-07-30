#include "output.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <unistd.h>

// ---------------------------------------------------------------------------
// Color support
// ---------------------------------------------------------------------------

static const char* COLOR_RESET      = "\033[0m";
static const char* COLOR_BOLD       = "\033[1m";
static const char* COLOR_DIM        = "\033[2m";
static const char* COLOR_RED        = "\033[31m";
static const char* COLOR_GREEN      = "\033[32m";
static const char* COLOR_YELLOW     = "\033[33m";
static const char* COLOR_BLUE       = "\033[34m";
static const char* COLOR_MAGENTA    = "\033[35m";
static const char* COLOR_CYAN       = "\033[36m";
static const char* COLOR_WHITE      = "\033[37m";

// No-color versions (empty strings when color disabled)
static const char* RESET      = "";
static const char* BOLD       = "";
static const char* DIM        = "";
static const char* RED        = "";
static const char* GREEN      = "";
static const char* YELLOW     = "";
static const char* BLUE       = "";
static const char* MAGENTA    = "";
static const char* CYAN       = "";
static const char* WHITE      = "";

static bool colors_initialized = false;
static bool use_colors = false;
static bool stdout_is_tty = false;

static void init_colors(ColorMode mode) {
    if (colors_initialized) return;
    colors_initialized = true;
    stdout_is_tty = isatty(STDOUT_FILENO) != 0;

    switch (mode) {
        case ColorMode::Always:
            use_colors = true;
            break;
        case ColorMode::Never:
            use_colors = false;
            break;
        case ColorMode::Auto:
            use_colors = stdout_is_tty;
            break;
    }

    if (use_colors) {
        RESET   = COLOR_RESET;
        BOLD    = COLOR_BOLD;
        DIM     = COLOR_DIM;
        RED     = COLOR_RED;
        GREEN   = COLOR_GREEN;
        YELLOW  = COLOR_YELLOW;
        BLUE    = COLOR_BLUE;
        MAGENTA = COLOR_MAGENTA;
        CYAN    = COLOR_CYAN;
        WHITE   = COLOR_WHITE;
    }
}

bool is_terminal() {
    if (!colors_initialized) init_colors(ColorMode::Auto);
    return stdout_is_tty;
}

// ---------------------------------------------------------------------------
// JSON escaping
// ---------------------------------------------------------------------------

static std::string json_escape(const std::string& s) {
    std::ostringstream out;
    for (char c : s) {
        switch (c) {
            case '"':  out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\n': out << "\\n";  break;
            case '\r': out << "\\r";  break;
            case '\t': out << "\\t";  break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out << "\\u"
                        << std::hex << std::setw(4) << std::setfill('0')
                        << static_cast<int>(static_cast<unsigned char>(c))
                        << std::dec << std::setw(0);
                } else {
                    out << c;
                }
        }
    }
    return out.str();
}

// ---------------------------------------------------------------------------
// Output implementation
// ---------------------------------------------------------------------------

static void print_context_line(size_t line_num, const std::string& content,
                                const std::string& prefix, bool show_ln, bool is_match)
{
    if (is_match) {
        if (show_ln) {
            std::cout << GREEN << prefix << line_num << RESET << ":"
                      << content << "\n";
        } else {
            std::cout << prefix << ":" << content << "\n";
        }
    } else {
        if (show_ln) {
            std::cout << DIM << prefix << line_num << ":" << RESET
                      << DIM << content << RESET << "\n";
        } else {
            std::cout << DIM << prefix << content << RESET << "\n";
        }
    }
}

void print_file_results(const FileResults& results, const OutputOptions& opts,
                         bool show_header, bool is_multi_file)
{
    if (results.matches.empty()) return;

    // File header
    if (show_header && opts.show_filename) {
        if (is_multi_file) {
            std::cout << BOLD << BLUE << results.path << RESET << "\n";
        } else {
            std::cout << BOLD << results.path << RESET << "\n";
        }
    }

    bool first_match = true;
    for (const auto& match : results.matches) {
        if (!first_match && show_header) {
            // Separator between matches from context blocks
            // (not needed if no context)
            if (opts.context_before > 0 || opts.context_after > 0) {
                std::cout << "--\n";
            }
        }
        first_match = false;

        // Context before
        size_t line_num = match.line_number - static_cast<size_t>(opts.context_before);
        for (const auto& ctx : match.context_before) {
            print_context_line(line_num, ctx, "-", opts.show_context_line_numbers, false);
            line_num++;
        }

        // Main match line
        if (opts.show_filename && !show_header) {
            std::cout << GREEN << results.path << RESET << ":";
        }
        if (opts.show_context_line_numbers) {
            std::cout << GREEN << match.line_number << RESET << ":";
        }
        std::cout << match.line << "\n";

        // Context after
        line_num = match.line_number + 1;
        for (const auto& ctx : match.context_after) {
            print_context_line(line_num, ctx, "+", opts.show_context_line_numbers, false);
            line_num++;
        }
    }
}

void print_results(const std::vector<FileResults>& results, const OutputOptions& opts) {
    if (opts.quiet) return;

    if (results.empty()) {
        return;
    }

    if (opts.json_output) {
        print_json(results, opts);
        return;
    }

    if (opts.files_with_matches) {
        for (const auto& fr : results) {
            std::cout << fr.path << "\n";
        }
        return;
    }

    if (opts.count_only) {
        print_summary(results, opts);
        return;
    }

    bool is_multi = results.size() > 1;
    for (const auto& fr : results) {
        print_file_results(fr, opts, true, is_multi);
    }
}

void print_json(const std::vector<FileResults>& results, const OutputOptions& opts) {
    std::cout << "[\n";
    bool first_file = true;
    for (const auto& fr : results) {
        if (!first_file) std::cout << ",\n";
        first_file = false;

        std::cout << "  {\n";
        std::cout << "    \"file\": \"" << json_escape(fr.path) << "\",\n";
        std::cout << "    \"type\": \"" << file_type_name(fr.type) << "\",\n";
        std::cout << "    \"matches\": [\n";

        bool first_match = true;
        for (const auto& m : fr.matches) {
            if (!first_match) std::cout << ",\n";
            first_match = false;

            std::cout << "      {\n";
            std::cout << "        \"line_number\": " << m.line_number << ",\n";
            std::cout << "        \"column\": " << m.column << ",\n";
            std::cout << "        \"text\": \"" << json_escape(m.line) << "\",\n";
            std::cout << "        \"match\": \"" << json_escape(m.match_text) << "\"";
            if (!m.context_before.empty()) {
                std::cout << ",\n";
                std::cout << "        \"context_before\": [";
                for (size_t i = 0; i < m.context_before.size(); ++i) {
                    if (i > 0) std::cout << ", ";
                    std::cout << "\"" << json_escape(m.context_before[i]) << "\"";
                }
                std::cout << "]";
            }
            if (!m.context_after.empty()) {
                std::cout << ",\n";
                std::cout << "        \"context_after\": [";
                for (size_t i = 0; i < m.context_after.size(); ++i) {
                    if (i > 0) std::cout << ", ";
                    std::cout << "\"" << json_escape(m.context_after[i]) << "\"";
                }
                std::cout << "]";
            }
            std::cout << "\n      }";
        }

        std::cout << "\n    ]\n";
        std::cout << "  }";
    }
    std::cout << "\n]\n";
}

void print_summary(const std::vector<FileResults>& results, const OutputOptions& opts) {
    size_t total_matches = 0;
    size_t total_files = results.size();

    for (const auto& fr : results) {
        total_matches += fr.matches.size();
    }

    if (opts.files_with_matches) {
        for (const auto& fr : results) {
            std::cout << fr.path << "\n";
        }
    } else if (opts.count_only) {
        for (const auto& fr : results) {
            if (opts.show_filename) {
                std::cout << fr.path << ":";
            }
            std::cout << fr.matches.size() << "\n";
        }
    } else if (!opts.quiet) {
        std::cout << total_files << " file(s) matched, "
                  << total_matches << " total match(es)\n";
    }
}
