#include "terra/core/error.h"
#include <csignal>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <utility>

#if defined(_MSC_VER)
#include <stdlib.h>
#endif

using namespace terra;

namespace {
volatile std::sig_atomic_t g_abort_expected = 0;

void handle_abort(int) {
    std::_Exit(g_abort_expected == 1 ? 0 : 99);
}

Result<void> check_positive(int n) {
    TERRA_CHECK(n > 0, ErrorCode::InvalidArgument);
    return {};
}

Result<std::unique_ptr<int>> make_value(bool ok) {
    if (!ok)
        return Error{ErrorCode::OutOfRange, "missing value"};
    return std::make_unique<int>(5);
}

Result<std::unique_ptr<int>> propagate_try(bool ok) {
    TERRA_TRY(check_positive(ok ? 1 : 0));
    return std::make_unique<int>(3);
}

Result<std::unique_ptr<int>> propagate_assign(bool ok) {
    std::unique_ptr<int> value;
    TERRA_TRY_ASSIGN(value, make_value(ok));
    return value;
}

int check_codes() {
    if (static_cast<int>(ErrorCode::Ok) != 0)
        return 3;
    for (int raw = 1; raw <= 10; ++raw) {
        const auto code = static_cast<ErrorCode>(raw);
        Result<int> value{Error{code, "code"}};
        if (value.has_value() || static_cast<bool>(value) ||
            value.error().code != code || value.error().message != "code")
            return 4;
        Result<void> empty{Error{code, "code"}};
        if (empty.has_value() || static_cast<bool>(empty) ||
            empty.error().code != code || empty.error().message != "code")
            return 5;
    }
    return 0;
}

int check_success() {
    Result<void> ok;
    if (!ok || !ok.has_value())
        return 6;
    Result<int> value{7};
    if (!value || !value.has_value() || value.value() != 7)
        return 7;
    return 0;
}

int check_propagation() {
    auto ok_try = propagate_try(true);
    if (!ok_try || !ok_try.value() || *ok_try.value() != 3)
        return 8;
    auto bad_try = propagate_try(false);
    if (bad_try || bad_try.error().code != ErrorCode::InvalidArgument)
        return 9;
    auto ok_assign = propagate_assign(true);
    if (!ok_assign || !ok_assign.value() || *ok_assign.value() != 5)
        return 10;
    auto bad_assign = propagate_assign(false);
    if (bad_assign || bad_assign.error().code != ErrorCode::OutOfRange)
        return 11;
    return 0;
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 2)
        return 2;
    const std::string_view mode = argv[1];
    if (mode == "codes")
        return check_codes();
    if (mode == "success")
        return check_success();
    if (mode == "propagate")
        return check_propagation();

    const bool invalid_value =
        mode == "invalid-value-ok" || mode == "invalid-value-ok-message";
    const bool invalid_void =
        mode == "invalid-void-ok" || mode == "invalid-void-ok-message";
    if (!invalid_value && !invalid_void)
        return 2;

#if defined(_MSC_VER) && defined(_DEBUG)
    _set_abort_behavior(0, _WRITE_ABORT_MSG);
#endif
    if (std::signal(SIGABRT, handle_abort) == SIG_ERR)
        return 12;
    g_abort_expected = 1;
    if (invalid_value) {
        if (mode == "invalid-value-ok") {
            Result<int> result{Error{ErrorCode::Ok, {}}};
            (void)result;
        } else {
            Result<int> result{Error{ErrorCode::Ok, "message"}};
            (void)result;
        }
    } else {
        if (mode == "invalid-void-ok") {
            Result<void> result{Error{ErrorCode::Ok, {}}};
            (void)result;
        } else {
            Result<void> result{Error{ErrorCode::Ok, "message"}};
            (void)result;
        }
    }
    return 13;
}
