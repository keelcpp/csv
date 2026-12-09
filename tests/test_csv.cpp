#include "keel/csv.h"

#include "keel/format.h"
#include "keel/math.h"

namespace {

keel::i32 g_failures = 0;

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            keel::eprintln("FAIL [line {}]: {}", __LINE__, #cond);                                 \
            ++g_failures;                                                                          \
        }                                                                                          \
    } while (0)

void test_matrix_csv_and_range() {
    keel::csv::MatrixReadOptions opts{};
    opts.delimiter = ',';
    opts.skip_blank_lines = false;
    opts.skip_rows = 1u;
    opts.skip_cols = 1u;

    auto res = keel::csv::read_matrix("1,2,3\n4,5,6\n7,,9\n", opts);
    CHECK(res.is_ok());
    const auto &m = res.value();
    CHECK(m.rows == 2u);
    CHECK(m.cols == 2u);
    // ColMajor: [5, 0, 6, 9]
    CHECK(m.data[0] == 5.0);
    CHECK(m.data[1] == 0.0);
    CHECK(m.data[2] == 6.0);
    CHECK(m.data[3] == 9.0);

    opts.has_range = true;
    opts.last_row = 2u;
    opts.last_col = 3u;
    auto rng = keel::csv::read_matrix("1,2,3\n4,5,6\n", opts);
    CHECK(rng.is_ok());
    CHECK(rng.value().rows == 2u);
    CHECK(rng.value().cols == 3u);
    CHECK(rng.value().data[1] == 0.0);
}

void test_matrix_dlm_ascii_and_write() {
    keel::csv::MatrixReadOptions dlm{};
    dlm.auto_detect_delimiter = true;
    dlm.skip_blank_lines = true;
    auto d = keel::csv::read_matrix("\n1; 2; 3\n\n4; 5; 6\n", dlm);
    CHECK(d.is_ok());
    CHECK(d.value().rows == 2u);
    CHECK(d.value().cols == 3u);
    CHECK(d.value().data[1] == 4.0);

    keel::csv::MatrixReadOptions hdr{};
    hdr.multi_delimiter = true;
    hdr.skip_header_rows = true;
    auto h = keel::csv::read_matrix("colA,colB\n10,20\n30,40\n", hdr);
    CHECK(h.is_ok());
    CHECK(h.value().rows == 2u);
    CHECK(h.value().data[0] == 10.0);
    CHECK(h.value().data[1] == 30.0);

    keel::csv::MatrixReadOptions asc{};
    asc.allow_comments = true;
    asc.strict_tokens = true;
    asc.require_non_empty = true;
    asc.require_uniform_cols = true;
    CHECK(keel::csv::read_matrix("% comment\n1 2\n# c2\n3,4\n", asc).is_ok());
    auto bad = keel::csv::read_matrix("1 abc\n", asc);
    CHECK(bad.is_err());
    CHECK(bad.error().code == keel::csv::ErrorCode::ParseError);
    auto ragged = keel::csv::read_matrix("1 2\n3 4 5\n", asc);
    CHECK(ragged.is_err());
    CHECK(ragged.error().code == keel::csv::ErrorCode::InconsistentColumns);

    const keel::f64 raw[] = {1.0, 3.0, 2.5, 4.0};
    keel::csv::MatrixWriteOptions wopts{};
    wopts.delimiter = "\t";
    wopts.clean_integers = true;
    wopts.row_offset = 1u;
    wopts.col_offset = 1u;
    const keel::String txt = keel::csv::write_matrix(keel::ArrayRef<keel::f64>(raw, 4u), 2u, 2u, wopts);
    CHECK(txt == "\n\t1\t2.5\n\t3\t4\n");
}

void test_grid_rfc4180() {
    const auto g = keel::csv::read_grid("Name,Score,Note\n\"Doe, Jane\",95.5,\"said \"\"hi\"\"\"\nBob,80\n");
    CHECK(g.rows == 3u);
    CHECK(g.cols == 3u);
    CHECK(g.cells[1][0].quoted);
    CHECK(g.cells[1][0].text == "Doe, Jane");
    CHECK(g.cells[1][2].text == "said \"hi\"");
    CHECK(!g.cells[2][2].present);

    const keel::StringRef headers[] = {"Col", "Note"};
    keel::Array<keel::Array<keel::String>> rows;
    keel::Array<keel::String> r0;
    r0.push_back(keel::String::from("a,b"));
    r0.push_back(keel::String::from("x\"y"));
    rows.push_back(keel::move(r0));
    const keel::String written = keel::csv::write_grid(
        keel::ArrayRef<keel::StringRef>(headers, 2u), rows.as_ref());
    CHECK(written == "Col,Note\n\"a,b\",\"x\"\"y\"\n");
}

} // namespace

keel::i32 main() {
    test_matrix_csv_and_range();
    test_matrix_dlm_ascii_and_write();
    test_grid_rfc4180();
    if (g_failures == 0) {
        keel::println("keel_csv tests passed.");
        return 0;
    }
    return 1;
}
