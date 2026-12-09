# keel::csv

Zero-STL C++20 RFC-4180 CSV, TSV, and ASCII-delimited tabular grid and dense numeric matrix parser/writer built exclusively on [`keel`](https://github.com/keelcpp/keel).

## SAST Tools

[![PVS-Studio](https://img.shields.io/badge/PVS--Studio-SAST%20Verified-01a8e5?style=for-the-badge)](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source)

[PVS-Studio](https://pvs-studio.com/pvs-studio/?utm_source=website&utm_medium=github&utm_campaign=open_source) - static code analyzer for Enterprise (C, C++, C#, Go, and Java) and Web (JS and TS) development.

## Features

- **Zero STL / `-fno-exceptions -fno-rtti` compatible**: Uses `keel::Array`, `keel::String`, `keel::Allocator*`, and `keel::Result<DenseMatrix, Error>` (`keel/csv.h`, `keel/csv/error.h`).
- **Tabular Grid (`keel/csv/grid.h`)**: `read_grid` and `write_grid` with RFC-4180 quoting, automatic delimiter sampling across the first 5 non-blank lines (`delimiter == '\0'`), optional blank-line skipping, and rectangular `Grid` padding (`cells[row][col]`).
- **Dense Numeric Matrix (`keel/csv/matrix.h`)**: `read_matrix` and `write_matrix` supporting `Layout::ColMajor` and `Layout::RowMajor`, delimiter auto-detection (`auto_detect_delimiter`) or multi-delimiter mode (`,`, `;`, `\t`), header/comment (`%` or `#`) skipping, inclusive range slicing (`has_range`, `skip_rows`, `skip_cols`, `last_row`, `last_col`), `strict_tokens` validation, configurable `precision`, and `clean_integers`.

## Quick Example

```cpp
#include <keel/csv.h>

using namespace keel::csv;

auto mat = read_matrix("1,2,3\n4,5,6\n");
if (mat.is_ok()) {
    keel::String csv = write_matrix(mat->data, mat->rows, mat->cols);
}
```

## Build & Test

Target: `keel_csv` (alias `keel::csv`), tests: `test_csv` and `test_header_purity`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DKEEL_CSV_BUILD_TESTS=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

## License

Zero-Clause BSD ([0BSD](LICENSE)).
