# qsearch — Fast Document Field Search Tool

**qsearch** is a high-performance CLI tool for searching text content and structured
fields across multiple document formats. It combines **ripgrep-style** plain-text speed
with field-aware document parsing — all in a single portable C++17 binary.

## Features

- 🔍 **Multi-format** — Plain text, LaTeX, BibTeX, JSON, YAML, CSV, HTML, XML,
  Python/C++/Java source code — plus **PDF** and **DOCX** via external converters
- 🧠 **Field-aware search** (`--field`) — Find `author` in BibTeX, `\section{}` in
  LaTeX, keys in JSON, headings in Markdown
- ⚡ **Boyer-Moore-Horspool engine** — Fast fixed-string search
- 🔬 **Regex mode** (`-E`) — ECMAScript regex with `-i` case-insensitive support
- 🎨 **Color output** — Automatic terminal coloring with dimmed context lines
- 📋 **JSON output** (`--json`) — Structured results for `jq` piping
- 📁 **Recursive directory search** — Glob include/exclude filtering
- 🔧 **Context control** (`-C`, `-A`, `-B`) — Lines before/after each match
- 📊 **Count** (`-c`) and **files-with-matches** (`-l`) modes
- 🔇 **Quiet mode** (`-q`) — Exit code only, suppress all output
- 🧩 **Auto-detect** — Extension-based type detection; `--type` override
- 🔒 **Shell-safe** — File paths sanitized with POSIX single-quote escaping
- 🚦 **Precise exit codes** — 0 = match found, 1 = no match, 2 = error

## Installation

### From COPR (Fedora / RHEL)

```bash
sudo dnf copr enable xieguaiwu/qsearch
sudo dnf install qsearch
```

### Build from source

**Prerequisites**: C++17 compiler (GCC 9+ / Clang 10+), CMake 3.16+

Optional for PDF/DOCX support:
- **PDF**: `pdftotext` (poppler-utils) or `pdfplumber` (Python)
- **DOCX**: `pandoc` or `python-docx` (Python)

```bash
git clone https://github.com/xieguaiwu/qsearch.git
cd qsearch
cmake -S . -B build
cmake --build build
cmake --install build --prefix ~/.local   # user-local install
```

## Usage

```text
qsearch [options] <pattern> [path...]

If no path is given, searches the current directory recursively.
```

### Basic search

```bash
# Search current directory
qsearch "key phrase"

# Search specific files
qsearch "pattern" file.txt file2.txt

# Case-insensitive
qsearch -i "pattern" file.txt

# Recursive directory search
qsearch "pattern" ~/documents/
```

### Output control

```bash
# Context: 5 lines before and after
qsearch -C 5 "pattern" file.txt

# Only filenames with matches
qsearch -l "pattern" ~/project/

# Match count per file
qsearch -c "pattern" ~/docs/

# JSON output (pipe to jq)
qsearch --json "pattern" *.bib | jq '.[].file'

# Quiet — exit code only
qsearch -q "pattern" file.txt && echo "found"
```

### Search modes

```bash
# Literal (default) — fastest
qsearch -F "exact phrase" file.txt

# Regex
qsearch -E "foo.*bar" file.tex

# Case-insensitive regex
qsearch -E -i "PATTERN" file.txt

# Whole-word matching
qsearch -w "word" file.txt
```

### Field-aware search (`--field`)

Search structured fields in documents:

```bash
# BibTeX: find all author entries
qsearch --field author references.bib

# BibTeX: filter author by content
qsearch --field author Shannon references.bib

# LaTeX: find section headings
qsearch --field section --include "*.tex"

# Markdown: find headings
qsearch --field title draft.md

# JSON: find specific key
qsearch --field "cognitive" data.json
```

Supported field patterns:

| File Type  | Field Examples                 | Pattern Matched          |
|------------|--------------------------------|--------------------------|
| BibTeX     | author, title, year, doi       | `field = {value}`        |
| LaTeX      | section, subsection, label     | `\field{value}`          |
| JSON       | (any key)                      | `"key": value`           |
| YAML       | (any key)                      | `key: value`             |
| Markdown   | heading or metadata            | `# Heading`, `key:`      |
| HTML       | id, class, name                | `<tag id="field">`       |
| CSV        | (column name)                  | header position          |
| Generic    | (any)                          | `field = value`          |

### File filtering

```bash
# Include only specific extensions
qsearch --include "*.md" --include "*.tex" "pattern" ~/docs/

# Exclude files
qsearch --exclude "*.log" "error" ~/project/

# Force file type (override auto-detection)
qsearch --type pdf "quantum" paper.pdf

# List all supported types
qsearch --type-list
```

### Special characters

Use `--` to search patterns starting with `-`:

```bash
qsearch -- "-some-option" file.txt
```

### Exit codes

| Code | Meaning        |
|:----:|----------------|
| 0    | Match found    |
| 1    | No match found |
| 2    | Error          |

## Examples

### BibTeX field search

```bash
$ qsearch --field author references.bib
  2:    author     = {Brillouin, L\'{e}on},
 10:    author    = {Cover, Thomas M. and Thomas, Joy A.},
 19:    author  = {Kraskov, Alexander and St\"{o}gbauer, Harald ...},
  ...

$ qsearch --field author Wittgenstein references.bib
234:    author     = {Wittgenstein, Ludwig},
```

### Cross-format project search

```bash
# Search all markdown and LaTeX sources
qsearch -i "epistemology" ~/research/ \
  --include "*.md" --include "*.tex"

# With extended context
qsearch -C 3 "intermedia" ~/research/paper.pdf
```

### Scripting with JSON

```bash
# Extract all unique BibTeX authors
qsearch --json --field author references.bib | \
  jq -r '.[].matches[].text' | \
  sed 's/.*{//;s/},*//' | sort -u
```

## Project Structure

```
quick-search/
├── CMakeLists.txt      # Build config (C++17, CMake 3.16+)
├── README.md
├── .gitignore
├── packaging/
│   └── fedora/
│       └── qsearch.spec   # RPM spec for COPR
└── src/
    ├── main.cpp        # Entry point & CLI argument parsing
    ├── extract.h/cpp   # Document type detection & text extraction
    ├── search.h/cpp    # Search algorithms (Boyer-Moore, regex, field)
    └── output.h/cpp    # Output formatting (color, JSON, context)
```

## Dependencies

- **C++17 standard library** — No external deps for text-based formats
- **pdftotext** (optional) — PDF text extraction
- **pandoc** (optional) — DOCX text extraction
- Fallbacks: **pdfplumber** (Python), **python-docx** (Python)

## License

MIT
