Name:           qsearch
Version:        1.0.0
Release:        1%{?dist}
Summary:        Fast document field search tool for text, PDF, DOCX, LaTeX, BibTeX, and more

License:        MIT
URL:            https://github.com/xieguaiwu/qsearch
Source0:        %{url}/archive/v%{version}.tar.gz#/%{name}-%{version}.tar.gz

BuildRequires:  gcc-c++
BuildRequires:  cmake >= 3.16
BuildRequires:  make

# Optional run-time deps for PDF/DOCX support
# Recommends:   poppler-utils
# Recommends:   pandoc

%description
qsearch is a command-line tool for searching text and structured fields across
multiple document formats: plain text, LaTeX, BibTeX, JSON, YAML, CSV, HTML,
XML, Python/C++/Java source code, PDF (via pdftotext), and DOCX (via pandoc).

Features:
- Field-aware search (--field) for BibTeX, LaTeX, JSON, YAML, Markdown, HTML
- Boyer-Moore-Horspool fast literal search engine
- ECMAScript regex mode with case-insensitive option
- Color output, JSON output, context control
- Recursive directory search with glob include/exclude
- Shell-safe file path handling (POSIX single-quote escaping)

%prep
%setup -q -n qsearch-%{version}

%build
%cmake
%cmake_build

%install
%cmake_install
# Install LICENSE and README
install -Dm644 %{_builddir}/%{name}-%{version}/LICENSE %{buildroot}%{_defaultlicensedir}/%{name}/LICENSE
install -Dm644 %{_builddir}/%{name}-%{version}/README.md %{buildroot}%{_defaultdocdir}/%{name}/README.md

%files
%license LICENSE
%doc README.md
%{_bindir}/qsearch

%changelog
* Thu Jul 30 2026 xieguaiwu <xieguaiwu@163.com> - 1.0.0-1
- Initial package
