#include "extract.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

// ---------------------------------------------------------------------------
// File type detection helpers
// ---------------------------------------------------------------------------

struct ExtMap {
    const char* ext;
    FileType type;
};

static const ExtMap ext_table[] = {
    // Text-based formats
    {".txt",      FileType::Text},
    {".text",     FileType::Text},
    {".md",       FileType::Text},
    {".markdown", FileType::Text},
    {".rst",      FileType::Text},
    {".log",      FileType::Text},
    {".out",      FileType::Text},
    // LaTeX
    {".tex",      FileType::Tex},
    {".sty",      FileType::Tex},
    {".cls",      FileType::Tex},
    {".ltx",      FileType::Tex},
    // BibTeX
    {".bib",      FileType::Bib},
    // JSON / YAML / CSV
    {".json",     FileType::Json},
    {".yaml",     FileType::Yaml},
    {".yml",      FileType::Yaml},
    {".csv",      FileType::Csv},
    // HTML / XML
    {".html",     FileType::Html},
    {".htm",      FileType::Html},
    {".xhtml",    FileType::Html},
    {".xml",      FileType::Xml},
    // Binary formats (need external tools)
    {".pdf",      FileType::Pdf},
    {".docx",     FileType::Docx},
    // Source code
    {".py",       FileType::Python},
    {".pyw",      FileType::Python},
    {".cpp",      FileType::Cpp},
    {".cc",       FileType::Cpp},
    {".cxx",      FileType::Cpp},
    {".h",        FileType::Cpp},
    {".hpp",      FileType::Cpp},
    {".hh",       FileType::Cpp},
    {".hxx",      FileType::Cpp},
    {".c",        FileType::Cpp},
    {".java",     FileType::Java},
};

FileType detect_type(const std::string& path) {
    auto pos = path.rfind('.');
    if (pos == std::string::npos || pos == path.size() - 1) {
        return FileType::Unknown;
    }
    std::string ext = path.substr(pos);
    // Normalize to lowercase
    for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    for (const auto& entry : ext_table) {
        if (ext == entry.ext) return entry.type;
    }
    return FileType::Unknown;
}

FileType detect_type_by_ext(const std::string& ext) {
    // ext already includes the dot
    for (const auto& entry : ext_table) {
        if (ext == entry.ext) return entry.type;
    }
    return FileType::Unknown;
}

const char* file_type_name(FileType t) {
    switch (t) {
        case FileType::Text:   return "text";
        case FileType::Tex:    return "LaTeX";
        case FileType::Bib:    return "BibTeX";
        case FileType::Json:   return "JSON";
        case FileType::Yaml:   return "YAML";
        case FileType::Csv:    return "CSV";
        case FileType::Pdf:    return "PDF";
        case FileType::Docx:   return "Word (DOCX)";
        case FileType::Html:   return "HTML";
        case FileType::Xml:    return "XML";
        case FileType::Python: return "Python";
        case FileType::Cpp:    return "C/C++";
        case FileType::Java:   return "Java";
        default:               return "unknown";
    }
}

bool is_binary_type(FileType t) {
    return t == FileType::Pdf || t == FileType::Docx;
}

bool is_text_extension(const std::string& ext_upper) {
    // Consider everything that's not explicitly binary as text-based
    FileType t = detect_type_by_ext(ext_upper);
    return !is_binary_type(t) && t != FileType::Unknown;
}

const std::vector<const char*>& extensions_for_type(FileType t) {
    static std::vector<const char*> empty;
    for (const auto& entry : ext_table) {
        if (entry.type == t) {
            static std::vector<const char*> result;
            result.clear();
            for (const auto& e : ext_table) {
                if (e.type == t) result.push_back(e.ext);
            }
            return result;
        }
    }
    return empty;
}

// ---------------------------------------------------------------------------
// Content-based detection (magic bytes)
// ---------------------------------------------------------------------------

FileType detect_by_content(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return FileType::Unknown;

    std::array<char, 8> magic{};
    f.read(magic.data(), magic.size());
    auto n = f.gcount();
    if (n < 4) return FileType::Unknown;

    // PDF: %PDF
    if (magic[0] == '%' && magic[1] == 'P' && magic[2] == 'D' && magic[3] == 'F')
        return FileType::Pdf;

    // Check for XML declaration or HTML
    std::string head(magic.data(), static_cast<size_t>(n));
    if (head.find("<?xml") != std::string::npos) return FileType::Xml;

    // DOCX: PK\x03\x04 (ZIP) — but many things are ZIP, so check extension too
    if (static_cast<unsigned char>(magic[0]) == 0x50 &&
        static_cast<unsigned char>(magic[1]) == 0x4B &&
        static_cast<unsigned char>(magic[2]) == 0x03 &&
        static_cast<unsigned char>(magic[3]) == 0x04) {
        auto ext_pos = path.rfind('.');
        if (ext_pos != std::string::npos) {
            std::string ext = path.substr(ext_pos);
            for (auto& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext == ".docx") return FileType::Docx;
        }
        return FileType::Unknown; // Other ZIP-based format
    }

    return FileType::Unknown;
}

// ---------------------------------------------------------------------------
// Text extraction
// ---------------------------------------------------------------------------

static std::string read_file(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};

    std::ostringstream buf;
    buf << f.rdbuf();
    return buf.str();
}

// Escape a string for safe use in a shell single-quoted string.
// POSIX sh: '...' cannot contain '; embedded ' becomes '\'' (end-quote, \', re-quote).
static std::string shell_escape(const std::string& s) {
    std::string out;
    out += '\'';
    for (char c : s) {
        if (c == '\'') {
            out += "'\\''";  // end quote, escaped quote, restart
        } else {
            out += c;
        }
    }
    out += '\'';
    return out;
}

static std::string exec_cmd(const std::string& cmd) {
    std::array<char, 4096> buffer{};
    std::string result;

    FILE* pipe = popen(cmd.c_str(), "r");
    if (!pipe) {
        return {};
    }

    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe) != nullptr) {
        result += buffer.data();
    }

    int rc = pclose(pipe);
    if (rc != 0 && result.empty()) {
        // Command failed and produced no output
    }
    return result;
}

ExtractResult extract_text(const std::string& path, FileType type) {
    ExtractResult result;

    if (type == FileType::Text || type == FileType::Tex ||
        type == FileType::Bib || type == FileType::Json ||
        type == FileType::Yaml || type == FileType::Csv ||
        type == FileType::Html || type == FileType::Xml ||
        type == FileType::Python || type == FileType::Cpp ||
        type == FileType::Java) {
        result.content = read_file(path);
        result.success = !result.content.empty();
        if (!result.success) {
            result.error_msg = "Failed to read file: " + path;
        }
        return result;
    }

    if (type == FileType::Pdf) {
        // Try pdftotext first (path escaped for shell safety)
        std::string escaped = shell_escape(path);
        std::string cmd = "pdftotext " + escaped + " - 2>/dev/null";
        result.content = exec_cmd(cmd);
        if (result.content.empty()) {
            // Fallback: try python pdfplumber (path via sys.argv, shell-safe)
            std::string py_cmd =
                "python3 -c \""
                "import sys; import pdfplumber; "
                "with pdfplumber.open(sys.argv[1]) as pdf: "
                "  print('\\n'.join(page.extract_text() or '' for page in pdf.pages))"
                "\" " + escaped + " 2>/dev/null";
            result.content = exec_cmd(py_cmd);
        }
        result.success = !result.content.empty();
        if (!result.success) {
            result.error_msg = "Failed to extract PDF text from: " + path +
                               " (need pdftotext or pdfplumber)";
        }
        return result;
    }

    if (type == FileType::Docx) {
        // Try pandoc first (path escaped for shell safety)
        std::string escaped = shell_escape(path);
        std::string cmd = "pandoc " + escaped + " -t plain 2>/dev/null";
        result.content = exec_cmd(cmd);
        if (result.content.empty()) {
            // Fallback: try python-docx
            std::string py_cmd =
                "python3 -c \""
                "import sys; import docx; "
                "doc = docx.Document(sys.argv[1]); "
                "print('\\n'.join(p.text for p in doc.paragraphs))"
                "\" " + escaped + " 2>/dev/null";
            result.content = exec_cmd(py_cmd);
        }
        result.success = !result.content.empty();
        if (!result.success) {
            result.error_msg = "Failed to extract DOCX text from: " + path +
                               " (need pandoc or python-docx)";
        }
        return result;
    }

    result.error_msg = "Unsupported file type for: " + path;
    return result;
}

ExtractResult extract_text_auto(const std::string& path) {
    // First try extension-based detection
    FileType type = detect_type(path);
    if (type == FileType::Unknown) {
        // Fallback to content-based
        type = detect_by_content(path);
    }
    if (type == FileType::Unknown) {
        // Assume plain text
        type = FileType::Text;
    }
    return extract_text(path, type);
}
