#include "keel/csv/matrix.h"

#include "keel/arena.h"
#include "keel/format.h"
#include "keel/math.h"
#include "keel/number.h"
#include "keel/utf8.h"

namespace keel::csv {

namespace {

[[nodiscard]] Allocator *resolve_alloc(Allocator *alloc) noexcept {
    return alloc ? alloc : default_allocator();
}

[[nodiscard]] StringRef trim_hws(StringRef s) noexcept {
    usize a = 0u;
    usize b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) ++a;
    while (b > a && (s[b - 1u] == ' ' || s[b - 1u] == '\t')) --b;
    return s.substr(a, b - a);
}

[[nodiscard]] StringRef trim_all_ws(StringRef s) noexcept {
    usize a = 0u;
    usize b = s.size();
    while (a < b && is_ascii_space(s[a])) ++a;
    while (b > a && is_ascii_space(s[b - 1u])) --b;
    return s.substr(a, b - a);
}

[[nodiscard]] bool is_blank_line(StringRef line) noexcept {
    for (usize i = 0u; i < line.size(); ++i) {
        if (line[i] != ' ' && line[i] != '\t') {
            return false;
        }
    }
    return true;
}

[[nodiscard]] char sniff_delimiter(StringRef content) noexcept {
    usize p = 0u;
    while (p < content.size()) {
        usize nl = content.find('\n', p);
        if (nl == kInvalidIndex) nl = content.size();
        StringRef ln = content.substr(p, nl - p);
        if (!ln.empty() && ln.back() == '\r') {
            ln.remove_suffix(1u);
        }
        ln = trim_hws(ln);
        if (!ln.empty()) {
            if (ln.find(',') != kInvalidIndex) return ',';
            if (ln.find(';') != kInvalidIndex) return ';';
            if (ln.find('\t') != kInvalidIndex) return '\t';
            return '\0';
        }
        p = (nl < content.size()) ? nl + 1u : content.size();
    }
    return '\0';
}

[[nodiscard]] bool line_has_numeric_token(StringRef line, char sep, bool multi_delim) noexcept {
    usize start = 0u;
    if (sep == '\0' && !multi_delim) {
        usize i = 0u;
        while (i < line.size()) {
            while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
            if (i >= line.size()) break;
            usize j = i;
            while (j < line.size() && line[j] != ' ' && line[j] != '\t') ++j;
            if (parse_f64(line.substr(i, j - i)).is_ok()) return true;
            i = j;
        }
        return false;
    }

    for (usize i = 0u; i <= line.size(); ++i) {
        const bool at_sep = (i == line.size())
                         || (multi_delim ? (line[i] == ',' || line[i] == ';' || line[i] == '\t')
                                         : (line[i] == sep));
        if (at_sep) {
            const StringRef tok = trim_all_ws(line.substr(start, i - start));
            if (tok.empty() || parse_f64(tok).is_ok()) {
                return true;
            }
            start = i + 1u;
        }
    }
    return false;
}

[[nodiscard]] bool parse_row_tokens(
    StringRef line,
    usize line_no_1based,
    char sep,
    const MatrixReadOptions &opts,
    Array<f64> &out_row,
    Error &err_out,
    Allocator *mr) {
    auto handle_token = [&](StringRef raw_tok, usize col_idx_0based) -> bool {
        const StringRef trimmed = trim_hws(raw_tok);
        if (trimmed.empty()) {
            out_row.push_back(opts.empty_value);
            return true;
        }
        const auto parsed = parse_f64(trimmed);
        if (parsed.is_ok()) {
            out_row.push_back(parsed.value());
            return true;
        }
        if (opts.strict_tokens) {
            err_out = Error{
                ErrorCode::ParseError,
                line_no_1based,
                col_idx_0based + 1u,
                format_alloc(mr, "parse error near '{}'", trimmed),
            };
            return false;
        }
        out_row.push_back(opts.empty_value);
        return true;
    };

    if (opts.allow_comments) {
        usize q = 0u;
        usize col = 0u;
        while (q < line.size()) {
            while (q < line.size() && (is_ascii_space(line[q]) || line[q] == ',')) ++q;
            if (q >= line.size()) break;
            const usize tstart = q;
            while (q < line.size() && !is_ascii_space(line[q]) && line[q] != ',') ++q;
            if (!handle_token(line.substr(tstart, q - tstart), col++)) return false;
        }
        return true;
    }

    if (sep == '\0' && !opts.multi_delimiter) {
        usize i = 0u;
        usize col = 0u;
        while (i < line.size()) {
            while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
            if (i >= line.size()) break;
            usize j = i;
            while (j < line.size() && line[j] != ' ' && line[j] != '\t') ++j;
            if (!handle_token(line.substr(i, j - i), col++)) return false;
            i = j;
        }
        return true;
    }

    usize start = 0u;
    usize col = 0u;
    for (usize i = 0u; i <= line.size(); ++i) {
        const bool at_sep = (i == line.size())
                         || (opts.multi_delimiter
                                 ? (line[i] == ',' || line[i] == ';' || line[i] == '\t')
                                 : (line[i] == sep));
        if (at_sep) {
            if (!handle_token(line.substr(start, i - start), col++)) return false;
            start = i + 1u;
        }
    }
    return true;
}

} // namespace

Result<DenseMatrix, Error> read_matrix(
    StringRef text,
    const MatrixReadOptions &opts,
    Allocator *alloc) {
    Allocator *mr = resolve_alloc(alloc);
    if (opts.has_range && (opts.last_row < opts.skip_rows || opts.last_col < opts.skip_cols)) {
        return Error{ErrorCode::InvalidRange, 0u, 0u, String::from("invalid range", mr)};
    }

    const char sep = opts.auto_detect_delimiter ? sniff_delimiter(text) : opts.delimiter;
    ArenaTemp scratch = get_scratch(mr);
    Array<Array<f64>> rows(scratch.allocator());

    bool skipping_header = opts.skip_header_rows;
    usize line_no = 0u;
    usize pos = 0u;
    while (pos <= text.size()) {
        const usize nl = text.find('\n', pos);
        const usize end = (nl == kInvalidIndex) ? text.size() : nl;
        if (end == pos && nl == kInvalidIndex) {
            break;
        }
        StringRef line = text.substr(pos, end - pos);
        pos = (nl == kInvalidIndex) ? (text.size() + 1u) : (nl + 1u);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1u);
        }

        if (opts.allow_comments) {
            const StringRef trimmed = trim_hws(line);
            if (trimmed.empty() || trimmed[0] == '%' || trimmed[0] == '#') {
                ++line_no;
                continue;
            }
        } else if (opts.skip_blank_lines && is_blank_line(line)) {
            ++line_no;
            continue;
        }

        if (skipping_header) {
            if (!line_has_numeric_token(line, sep, opts.multi_delimiter)) {
                ++line_no;
                continue;
            }
            skipping_header = false;
        }

        if (line_no < opts.skip_rows) {
            ++line_no;
            continue;
        }
        if (opts.has_range && line_no > opts.last_row) {
            break;
        }

        Array<f64> cells(scratch.allocator());
        Error err{};
        if (!parse_row_tokens(line, line_no + 1u, sep, opts, cells, err, mr)) {
            return err;
        }

        Array<f64> sliced(scratch.allocator());
        const usize end_col = opts.has_range ? keel::min(opts.last_col + 1u, cells.size()) : cells.size();
        if (opts.skip_cols < end_col) {
            sliced.assign(cells.slice(opts.skip_cols, end_col - opts.skip_cols));
        }
        rows.push_back(keel::move(sliced));
        ++line_no;
    }

    if (opts.require_non_empty && rows.empty()) {
        return Error{ErrorCode::EmptyData, 0u, 0u, String::from("no numeric data found", mr)};
    }

    usize out_rows = 0u;
    usize out_cols = 0u;
    if (opts.has_range) {
        out_rows = opts.last_row - opts.skip_rows + 1u;
        out_cols = opts.last_col - opts.skip_cols + 1u;
    } else {
        out_rows = rows.size();
        if (opts.require_uniform_cols && out_rows > 0u) {
            out_cols = rows[0].size();
            for (usize r = 1u; r < out_rows; ++r) {
                if (rows[r].size() != out_cols) {
                    return Error{
                        ErrorCode::InconsistentColumns,
                        r + 1u,
                        0u,
                        String::from("inconsistent column count across rows", mr),
                    };
                }
            }
        } else {
            for (usize r = 0u; r < out_rows; ++r) {
                if (rows[r].size() > out_cols) {
                    out_cols = rows[r].size();
                }
            }
        }
    }

    DenseMatrix mat(mr);
    mat.rows = out_rows;
    mat.cols = out_cols;
    if (out_rows == 0u || out_cols == 0u) {
        return mat;
    }

    mat.data.resize(out_rows * out_cols, opts.empty_value);
    for (usize r = 0u; r < keel::min(out_rows, rows.size()); ++r) {
        const auto &src_row = rows[r];
        const usize copy_cols = keel::min(out_cols, src_row.size());
        for (usize c = 0u; c < copy_cols; ++c) {
            const usize idx = (opts.layout == Layout::ColMajor)
                                  ? (c * out_rows + r)
                                  : (r * out_cols + c);
            mat.data[idx] = src_row[c];
        }
    }
    return mat;
}

String write_matrix(
    ArrayRef<f64> data,
    usize rows,
    usize cols,
    const MatrixWriteOptions &opts,
    Allocator *alloc) {
    Allocator *mr = resolve_alloc(alloc);
    String out(mr);

    for (usize r = 0u; r < opts.row_offset; ++r) {
        out.append(opts.newline);
    }

    const i32 prec = (opts.precision > 0) ? opts.precision : 15;
    for (usize r = 0u; r < rows; ++r) {
        for (usize c = 0u; c < opts.col_offset; ++c) {
            out.append(opts.delimiter);
        }
        for (usize c = 0u; c < cols; ++c) {
            if (c > 0u) {
                out.append(opts.delimiter);
            }
            const usize idx = (opts.layout == Layout::ColMajor)
                                  ? (c * rows + r)
                                  : (r * cols + c);
            const f64 v = (idx < data.size()) ? data[idx] : 0.0;
            if (opts.clean_integers && is_finite(v) && floor(v) == v && abs(v) < 1e16) {
                format_into(out, "{}", as<i64>(v));
            } else {
                char buf[64];
                out.append(format_f64_general_to(v, prec, buf));
            }
        }
        out.append(opts.newline);
    }
    return out;
}

} // namespace keel::csv
