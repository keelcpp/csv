#pragma once

#include "keel/array.h"
#include "keel/core.h"
#include "keel/memory.h"
#include "keel/ref.h"
#include "keel/string.h"

namespace keel::csv {

/// Single cell parsed from an RFC-4180 or whitespace-delimited table grid.
struct Cell {
    bool present = false;
    bool quoted = false;
    String text;
};

/// Rectangular cell grid (`cells[row][col]`) with uniform row widths.
struct Grid {
    usize rows = 0u;
    usize cols = 0u;
    Array<Array<Cell>> cells;

    Grid() noexcept = default;
    explicit Grid(Allocator *alloc) noexcept : cells(alloc) {}
};

/// Configuration for parsing tabular CSV/TSV/delimited text into a `Grid`.
struct GridReadOptions {
    char delimiter = '\0';        ///< Explicit delimiter (`'\0'` samples first 5 non-blank lines).
    bool skip_blank_lines = true; ///< Skip blank/whitespace-only lines.
};

/// Configuration for writing a tabular `Grid` as delimited text.
struct GridWriteOptions {
    char delimiter = ',';
    StringRef newline = "\n";
};

/// Parse CSV/TSV/delimited text into a padded rectangular `Grid`.
[[nodiscard]] Grid read_grid(
    StringRef text,
    const GridReadOptions &opts = {},
    Allocator *alloc = nullptr);

/// Format headers and string rows into delimited RFC-4180 text.
[[nodiscard]] String write_grid(
    ArrayRef<StringRef> headers,
    ArrayRef<Array<String>> rows,
    const GridWriteOptions &opts = {},
    Allocator *alloc = nullptr);

} // namespace keel::csv
