#pragma once

#include "keel/array.h"
#include "keel/core.h"
#include "keel/csv/error.h"
#include "keel/memory.h"
#include "keel/ref.h"
#include "keel/result.h"
#include "keel/string.h"

namespace keel::csv {

/// Memory ordering of linearized numeric matrix buffers.
enum class Layout : u8 {
    RowMajor = 0u,
    ColMajor = 1u,
};

/// Configuration for parsing dense numeric matrices from CSV/DLM/ASCII text.
struct MatrixReadOptions {
    char delimiter = '\0';            ///< Explicit field separator (`'\0'` = whitespace).
    bool auto_detect_delimiter = false; ///< Sniff `,`, `;`, `\t`, or whitespace from the first non-blank line.
    bool multi_delimiter = false;     ///< Treat any of `,`, `;`, or `\t` as separators on every row.
    bool skip_header_rows = false;    ///< Skip leading lines containing no parseable numeric token.
    bool skip_blank_lines = true;     ///< Omit empty/whitespace-only lines from output rows.
    bool allow_comments = false;      ///< Skip lines starting with `%` or `#` and allow both commas and spaces.
    bool strict_tokens = false;       ///< Fail with `ParseError` on non-numeric tokens instead of using `empty_value`.
    bool require_non_empty = false;   ///< Fail with `EmptyData` if no numeric rows remain.
    bool require_uniform_cols = false;///< Fail with `InconsistentColumns` when rows have differing column counts.
    f64 empty_value = 0.0;            ///< Value assigned to empty or non-strict unparseable cells.
    usize skip_rows = 0u;             ///< Zero-based count of leading rows/lines to skip.
    usize skip_cols = 0u;             ///< Zero-based count of leading columns to skip.
    bool has_range = false;           ///< Enforce inclusive `[skip_rows..last_row, skip_cols..last_col]` bounds.
    usize last_row = 0u;              ///< Inclusive last row index when `has_range == true`.
    usize last_col = 0u;              ///< Inclusive last column index when `has_range == true`.
    Layout layout = Layout::ColMajor; ///< Output buffer element ordering.
};

/// Parsed dense `f64` matrix with dimensions.
struct DenseMatrix {
    usize rows = 0u;
    usize cols = 0u;
    Array<f64> data;

    DenseMatrix() noexcept = default;
    explicit DenseMatrix(Allocator *alloc) noexcept : data(alloc) {}
};

/// Configuration for serializing dense numeric matrices to CSV/DLM/ASCII text.
struct MatrixWriteOptions {
    StringRef delimiter = ",";        ///< Column separator string.
    StringRef newline = "\n";         ///< Row terminator string (`"\n"` or `"\r\n"`).
    usize row_offset = 0u;            ///< Number of leading blank lines before the first matrix row.
    usize col_offset = 0u;            ///< Number of empty delimiter-separated columns prepended to each row.
    i32 precision = 15;               ///< Significant digits passed to `format_f64_general_to`.
    bool clean_integers = false;      ///< Format finite exact integers `< 1e16` without scientific notation.
    Layout layout = Layout::ColMajor; ///< Input buffer element ordering.
};

/// Parse delimited or whitespace-separated text into a dense numeric matrix.
[[nodiscard]] Result<DenseMatrix, Error> read_matrix(
    StringRef text,
    const MatrixReadOptions &opts = {},
    Allocator *alloc = nullptr);

/// Serialize a dense `f64` matrix buffer into delimited text.
[[nodiscard]] String write_matrix(
    ArrayRef<f64> data,
    usize rows,
    usize cols,
    const MatrixWriteOptions &opts = {},
    Allocator *alloc = nullptr);

} // namespace keel::csv
