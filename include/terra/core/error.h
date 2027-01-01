#pragma once
#include <concepts>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace terra {
enum class ErrorCode : std::int32_t {
    Ok = 0,
    InvalidArgument = 1,
    OutOfRange = 2,
    OutOfMemory = 3,
    Io = 4,
    Parse = 5,
    Unsupported = 6,
    Cancelled = 7,
    VersionMismatch = 8,
    Corrupt = 9,
    Internal = 10
};

struct Error {
    ErrorCode code;
    std::string message;
};

template <class T> class [[nodiscard]] Result {
    std::variant<T, Error> data_;

  public:
    Result(T value) : data_(std::move(value)) {}
    Result(Error e) : data_(std::move(e)) {
        if (std::get<1>(data_).code == ErrorCode::Ok)
            std::abort();
    }
    bool has_value() const noexcept {
        return data_.index() == 0;
    }
    explicit operator bool() const noexcept {
        return has_value();
    }
    T& value() & noexcept {
        if (!has_value())
            std::abort();
        return std::get<0>(data_);
    }
    const T& value() const & noexcept {
        if (!has_value())
            std::abort();
        return std::get<0>(data_);
    }
    T value() && noexcept(std::is_nothrow_move_constructible_v<T>)
        requires std::move_constructible<T> {
        if (!has_value())
            std::abort();
        return std::move(std::get<0>(data_));
    }
    const T& value() const && = delete;
    const Error& error() const & noexcept {
        if (data_.index() != 1)
            std::abort();
        return std::get<1>(data_);
    }
    const Error& error() && = delete;
    const Error& error() const && = delete;
};

template <> class [[nodiscard]] Result<void> {
    Error error_{ErrorCode::Ok, {}};

  public:
    Result() = default;
    Result(Error e) : error_(std::move(e)) {
        if (error_.code == ErrorCode::Ok)
            std::abort();
    }
    bool has_value() const noexcept {
        return error_.code == ErrorCode::Ok;
    }
    explicit operator bool() const noexcept {
        return has_value();
    }
    const Error& error() const & noexcept {
        if (has_value())
            std::abort();
        return error_;
    }
    const Error& error() && = delete;
    const Error& error() const && = delete;
};
} // namespace terra

#define TERRA_TRY(expr)                                                                            \
    do {                                                                                           \
        auto terra_try_result_ = (expr);                                                           \
        if (!terra_try_result_)                                                                    \
            return terra_try_result_.error();                                                      \
    } while (false)
#define TERRA_TRY_ASSIGN(var, expr)                                                                \
    do {                                                                                           \
        auto terra_try_value_ = (expr);                                                            \
        if (!terra_try_value_)                                                                     \
            return terra_try_value_.error();                                                       \
        (var) = std::move(terra_try_value_.value());                                               \
    } while (false)
#define TERRA_CHECK(cond, code)                                                                    \
    do {                                                                                           \
        if (!(cond))                                                                               \
            return ::terra::Error{(code), #cond};                                                  \
    } while (false)
