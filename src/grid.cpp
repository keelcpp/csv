#include "keel/csv/grid.h"

#include "keel/utf8.h"

namespace keel::csv {

namespace {

[[nodiscard]] Allocator *resolve_alloc(Allocator *alloc) noexcept {
    return alloc ? alloc : default_allocator();
}

enum class GridDelimMode : u8 {
    CommaTab = 0u,
    Semicolon = 1u,
    Whitespace = 2u,
    Explicit = 3u,
};

[[nodiscard]] GridDelimMode sniff_grid_mode(StringRef content) noexcept {
    usize n_comma_tab = 0u;
    usize n_semi = 0u;
    usize n_space = 0u;
    usize sampled = 0u;
    usize p = 0u;
    while (p < content.size() && sampled < 5u) {
        const usize nl = content.find('\n', p);
        const usize e = (nl == kInvalidIndex) ? content.size() : nl;
        StringRef ln = content.substr(p, e - p);
        if (!ln.empty() && ln.back() == '\r') {
            ln.remove_suffix(1u);
        }
        p = (nl == kInvalidIndex) ? content.size() : (nl + 1u);

        bool all_ws = true;
        for (usize k = 0u; k < ln.size(); ++k) {
            if (!is_ascii_space(ln[k])) {
                all_ws = false;
                break;
            }
        }
        if (all_ws) continue;

        ++sampled;
        bool in_q = false;
        bool prev_sp = true;
        for (usize k = 0u; k < ln.size(); ++k) {
            const char ch = ln[k];
            if (ch == '"') {
                in_q = !in_q;
                prev_sp = false;
                continue;
            }
            if (in_q) continue;
            if (ch == ',' || ch == '\t') {
                ++n_comma_tab;
                prev_sp = true;
            } else if (ch == ';') {
                ++n_semi;
                prev_sp = true;
            } else if (ch == ' ') {
                if (!prev_sp) {
                    ++n_space;
                    prev_sp = true;
                }
            } else {
                prev_sp = false;
            }
        }
    }
    if (n_comma_tab > 0u) return GridDelimMode::CommaTab;
    if (n_semi > 0u) return GridDelimMode::Semicolon;
    if (n_space > 0u) return GridDelimMode::Whitespace;
    return GridDelimMode::CommaTab;
}

void append_csv_field(String &dst, StringRef field, char delim) {
    bool needs_quote = false;
    for (usize i = 0u; i < field.size(); ++i) {
        const char ch = field[i];
        if (ch == delim || ch == '"' || ch == '\n' || ch == '\r') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        dst.append(field);
        return;
    }
    dst.push_back('"');
    for (usize i = 0u; i < field.size(); ++i) {
        const char ch = field[i];
        if (ch == '"') {
            dst.push_back('"');
        }
        dst.push_back(ch);
    }
    dst.push_back('"');
}

} // namespace

Grid read_grid(
    StringRef text,
    const GridReadOptions &opts,
    Allocator *alloc) {
    Allocator *mr = resolve_alloc(alloc);
    Grid out(mr);

    GridDelimMode mode = GridDelimMode::CommaTab;
    if (opts.delimiter != '\0') {
        mode = (opts.delimiter == ' ') ? GridDelimMode::Whitespace : GridDelimMode::Explicit;
    } else {
        mode = sniff_grid_mode(text);
    }

    auto is_sep = [&](char ch) noexcept -> bool {
        if (mode == GridDelimMode::Explicit) return ch == opts.delimiter;
        if (mode == GridDelimMode::Semicolon) return ch == ';';
        return ch == ',' || ch == '\t';
    };

    usize max_cols = 0u;
    usize pos = 0u;
    while (pos < text.size()) {
        const usize nl = text.find('\n', pos);
        const usize end = (nl == kInvalidIndex) ? text.size() : nl;
        StringRef line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1u);
        }
        pos = (nl == kInvalidIndex) ? text.size() : (nl + 1u);

        if (opts.skip_blank_lines) {
            bool all_ws = true;
            for (usize ci = 0u; ci < line.size(); ++ci) {
                if (!is_ascii_space(line[ci])) {
                    all_ws = false;
                    break;
                }
            }
            if (all_ws) continue;
        }

        Array<Cell> row(mr);
        if (mode == GridDelimMode::Whitespace) {
            usize i = 0u;
            while (i < line.size()) {
                while (i < line.size() && is_ascii_space(line[i])) ++i;
                if (i >= line.size()) break;
                if (line[i] == '"') {
                    String tok(mr);
                    ++i;
                    while (i < line.size()) {
                        if (line[i] == '"') {
                            if (i + 1u < line.size() && line[i + 1u] == '"') {
                                tok.push_back('"');
                                i += 2u;
                            } else {
                                ++i;
                                break;
                            }
                        } else {
                            tok.push_back(line[i++]);
                        }
                    }
                    const bool present = !tok.empty();
                    row.push_back(Cell{present, true, keel::move(tok)});
                } else {
                    const usize start = i;
                    while (i < line.size() && !is_ascii_space(line[i])) ++i;
                    String tok = String::from(line.substr(start, i - start), mr);
                    row.push_back(Cell{true, false, keel::move(tok)});
                }
            }
        } else {
            usize i = 0u;
            while (i <= line.size()) {
                if (i == line.size()) {
                    if (!line.empty() && is_sep(line.back())) {
                        row.push_back(Cell{false, false, String(mr)});
                    }
                    break;
                }
                if (line[i] == '"') {
                    String tok(mr);
                    ++i;
                    while (i < line.size()) {
                        if (line[i] == '"') {
                            if (i + 1u < line.size() && line[i + 1u] == '"') {
                                tok.push_back('"');
                                i += 2u;
                            } else {
                                ++i;
                                break;
                            }
                        } else {
                            tok.push_back(line[i++]);
                        }
                    }
                    while (i < line.size() && !is_sep(line[i])) ++i;
                    if (i < line.size()) ++i;
                    const bool present = !tok.empty();
                    row.push_back(Cell{present, true, keel::move(tok)});
                } else {
                    usize next_sep = i;
                    while (next_sep < line.size() && !is_sep(line[next_sep])) ++next_sep;
                    const StringRef raw_tok = line.substr(i, next_sep - i);
                    usize a = 0u;
                    usize b = raw_tok.size();
                    while (a < b && is_ascii_space(raw_tok[a])) ++a;
                    while (b > a && is_ascii_space(raw_tok[b - 1u])) --b;
                    String tok = String::from(raw_tok.substr(a, b - a), mr);
                    const bool present = !tok.empty();
                    row.push_back(Cell{present, false, keel::move(tok)});
                    if (next_sep == line.size()) break;
                    i = next_sep + 1u;
                }
            }
        }

        if (row.size() > max_cols) {
            max_cols = row.size();
        }
        out.cells.push_back(keel::move(row));
    }

    for (usize r = 0u; r < out.cells.size(); ++r) {
        out.cells[r].resize(max_cols);
    }
    out.rows = out.cells.size();
    out.cols = max_cols;
    return out;
}

String write_grid(
    ArrayRef<StringRef> headers,
    ArrayRef<Array<String>> rows,
    const GridWriteOptions &opts,
    Allocator *alloc) {
    Allocator *mr = resolve_alloc(alloc);
    String out(mr);

    if (!headers.empty()) {
        for (usize c = 0u; c < headers.size(); ++c) {
            if (c > 0u) out.push_back(opts.delimiter);
            append_csv_field(out, headers[c], opts.delimiter);
        }
        out.append(opts.newline);
    }

    for (usize r = 0u; r < rows.size(); ++r) {
        const auto &row = rows[r];
        for (usize c = 0u; c < row.size(); ++c) {
            if (c > 0u) out.push_back(opts.delimiter);
            append_csv_field(out, row[c].as_ref(), opts.delimiter);
        }
        out.append(opts.newline);
    }
    return out;
}

} // namespace keel::csv
