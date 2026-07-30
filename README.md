# qsearch — Fast Document Field Search Tool

**qsearch** is a high-performance CLI tool for searching text content and structured fields across multiple document formats. It combines the speed of **ripgrep-style** plain-text search with field-aware document structure parsing, all in a single portable C++17 binary.

## Features

- 🔍 **Multi-format search** — Plain text (.txt, .md), LaTeX (.tex), BibTeX (.bib), JSON, YAML, CSV, HTML, XML, source code — plus **PDF** and **DOCX** via external converters
- 🧠 **Field-aware search** (`--field`) — Search for structured fields like `author` in BibTeX, `\section{}` in LaTeX, keys in JSON, headings in Markdown
- ⚡ **Fast literal search** — Boyer-Moore-Horspool algorithm for fixed-string search
- 🔬 **Regex mode** (`-E`) — Full ECMAScript regex support
- 🎨 **Color output** — Automatic colorized terminal output with dim context lines
- 📋 **JSON output** (`--json`) — Structured results for piping to `jq` or other tools
- 📁 **Recursive directory search** — Crawl directories, filter by glob patterns
- 🔧 **Context control** (`-C`, `-A`, `-B`) — Show lines before/after each match
- 📊 **Count mode** (`-c`) and **files-with-matches** (`-l`)
- 🧩 **Auto-detect** — Recognizes file types by extension; supports explicit `--type` override

## Installation

### Prerequisites

- C++17 compiler (GCC 9+, Clang 10+, or MSVC 2019+)
- CMake 3.16+
- Optional dependencies for binary format support:
  - **PDF**: `pdftotext` (poppler-utils) or `pdfplumber` (Python)
  - **DOCX**: `pandoc` or `python-docx` (Python)

### Build from source

```bash
git clone https://github.com/xieguaiwu/qsearch.git
cd qsearch
cmake -S . -B build
cmake --build build
cmake --install build --prefix ~/.local   # optional
```

Or simply:

```bash
make -C build   # after cmake configure
sudo make -C build install   # system-wide
```

## Usage

```text
qsearch [options] <pattern> [path...]

If no path is given, searches the current directory recursively.
```

### Basic search

```bash
# Search current directory for a phrase
qsearch "key phrase"

# Search specific files
qsearch "pattern" file.txt file2.txt

# Case-insensitive search
qsearch -i "pattern" file.txt

# Recursive directory search
qsearch "pattern" ~/documents/
```

### Output control

```bash
# Show 5 lines of context
qsearch -C 5 "pattern" file.txt

# Show only filenames with matches
qsearch -l "pattern" ~/project/

# Show match count per file
qsearch -c "pattern" ~/docs/

# JSON output (pipe to jq)
qsearch --json "pattern" *.bib | jq '.[].file'

# Quiet mode (exit code only)
qsearch -q "pattern" file.txt && echo "found"
```

### Search modes

```bash
# Literal search (default) — fastest
qsearch -F "exact phrase" file.txt

# Regex search
qsearch -E "foo.*bar" file.tex

# Whole-word matching
qsearch -w "word" file.txt
```

### Field-aware search (`--field`)

The killer feature — search for structured fields in documents:

```bash
# BibTeX: find all author entries
qsearch --field author references.bib

# BibTeX: filter author field by content
qsearch --field author Shannon references.bib

# LaTeX: find section headings
qsearch --field section --include "*.tex"

# Markdown: find headings containing a keyword
qsearch --field title draft.md

# JSON: find specific key
qsearch --field "cognitive" data.json
```

Supported field patterns by document type:

| File Type  | Field Examples                    | Pattern Matched         |
|------------|-----------------------------------|-------------------------|
| BibTeX     | author, title, year, doi          | `field = {value}`       |
| LaTeX      | section, subsection, label        | `\field{value}`         |
| JSON       | (any key)                         | `"key": value`          |
| YAML       | (any key)                         | `key: value`            |
| Markdown   | (any heading or metadata key)     | `# Heading`, `key:`     |
| HTML       | id, class, name                   | `<tag id="field">`      |
| CSV        | (column name)                     | header position         |

### File filtering

```bash
# Include only specific extensions
qsearch --include "*.md" --include "*.tex" "pattern" ~/docs/

# Exclude files
qsearch --exclude "*.log" "error" ~/project/

# Force file type (skip auto-detection)
qsearch --type pdf "quantum" paper.pdf

# List supported types
qsearch --type-list
```

## Examples

### BibTeX field search
```bash
$ qsearch --field author references.bib
references.bib
  2:    author     = {Brillouin, L\'{e}on},
 10:    author    = {Cover, Thomas M. and Thomas, Joy A.},
 19:    author  = {Kraskov, Alexander and St\"{o}gbauer, Harald ...},
  ...

# Filter by content within field:
$ qsearch --field author Wittgenstein references.bib
references.bib
234:    author     = {Wittgenstein, Ludwig},
```

### Cross-format search
```bash
# Search all text sources in a project directory
qsearch -i "epistemology" ~/research/ --include "*.md" --include "*.tex"

# With context
qsearch -C 3 "intermedia" ~/research/On_Intermedia_and_Surplus.pdf
```

### Scripting with JSON output
```bash
# Get all unique authors from BibTeX
qsearch --json --field author references.bib | \
  jq -r '.[].matches[].text' | \
  sed 's/.*{//;s/},*//' | sort -u
```

## Project Structure

```
quick-search/
├── CMakeLists.txt      # Build configuration
├── README.md           # This file
├── .gitignore
└── src/
    ├── main.cpp        # Entry point & CLI argument parsing
    ├── extract.h/cpp   # Document type detection & text extraction
    ├── search.h/cpp    # Search algorithms (Boyer-Moore, regex, field)
    └── output.h/cpp    # Output formatting (color, JSON, context)
```

## Dependencies

- **C++17 standard library** — No external dependencies for text-based formats
- **pdftotext** (optional) — PDF text extraction
- **pandoc** (optional) — DOCX text extraction
- Fallbacks to **pdfplumber** (Python) and **python-docx** (Python) if the CLI tools are unavailable

## License

MIT
