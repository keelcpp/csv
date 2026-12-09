#pragma once

#include "keel/core.h"
#include "keel/ref.h"
#include "keel/string.h"

namespace keel::csv {

/// Error category reported by CSV and delimited-ASCII matrix parsers.
enum class ErrorCode : u8 {
    None = 0u,
    ParseError,
    InconsistentColumns,
    EmptyData,
    InvalidRange,
};

/// Diagnostic payload carried in `keel::Result<T, keel::csv::Error>`.
struct [[nodiscard]] Error {
    ErrorCode code = ErrorCode::None;
    usize line = 0u;
    usize column = 0u;
    String message;

    [[nodiscard]] bool is_ok() const noexcept { return code == ErrorCode::None; }
    [[nodiscard]] bool is_err() const noexcept { return code != ErrorCode::None; }
    [[nodiscard]] explicit operator bool() const noexcept { return is_ok(); }
};

} // namespace keel::csv
