#ifndef QSEARCH_EXTRACT_H
#define QSEARCH_EXTRACT_H

#include <string>
#include <vector>

enum class FileType {
    Text,   // plain text (.txt, .md, .rst, .log, etc.)
    Tex,    // LaTeX (.tex)
    Bib,    // BibTeX (.bib)
    Json,   // JSON (.json)
    Yaml,   // YAML (.yml, .yaml)
    Csv,    // CSV (.csv)
    Pdf,    // PDF (.pdf)
    Docx,   // Word (.docx)
    Html,   // HTML (.html, .htm)
    Xml,    // XML (.xml)
    Python, // Python (.py)
    Cpp,    // C++ (.cpp, .h, .hpp, .cc, .cxx)
    Java,   // Java (.java)
    Unknown
};

// Detect file type by extension
FileType detect_type(const std::string& path);

// Detect file type by extension string (no path)
FileType detect_type_by_ext(const std::string& ext);

// Human-readable name for a file type
const char* file_type_name(FileType t);

// Check if a file type is a binary format requiring external extraction
bool is_binary_type(FileType t);

// Extract text content from a file
// For plain text: read directly
// For binary formats (PDF, DOCX): call external tools (pdftotext, pandoc)
// Returns empty string on error
struct ExtractResult {
    std::string content;
    std::string error_msg;
    bool success = false;
};

ExtractResult extract_text(const std::string& path, FileType type);

// Auto-detect and extract
ExtractResult extract_text_auto(const std::string& path);

// List of file extensions by type
const std::vector<const char*>& extensions_for_type(FileType t);

// Check if a file extension is text-based (can be read directly)
bool is_text_extension(const std::string& ext);

// Try to detect format by content (magic bytes)
FileType detect_by_content(const std::string& path);

#endif // QSEARCH_EXTRACT_H
