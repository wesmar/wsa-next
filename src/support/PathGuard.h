// WSA-Next © 2026 Marek Wesołowski - wesmar
// Narrow C ABI for the Rust path-validation library.
#pragma once
#include <cstddef>
#include <string_view>

static_assert(sizeof(wchar_t) == sizeof(char16_t), "Rust path guard requires Windows UTF-16 wchar_t");

extern "C" {
bool wsa_reserved_name(const char16_t* data, std::size_t length) noexcept;
bool wsa_validate_tar_path(const char16_t* data, std::size_t length) noexcept;
bool wsa_validate_target_path(const char16_t* data, std::size_t length) noexcept;
}

namespace WN::Install::RustPathGuard {
inline bool ReservedName(std::wstring_view value) noexcept {
    return wsa_reserved_name(reinterpret_cast<const char16_t*>(value.data()), value.size());
}
inline bool TarPath(std::wstring_view value) noexcept {
    return wsa_validate_tar_path(reinterpret_cast<const char16_t*>(value.data()), value.size());
}
inline bool TargetPath(std::wstring_view value) noexcept {
    return wsa_validate_target_path(reinterpret_cast<const char16_t*>(value.data()), value.size());
}
}  // namespace WN::Install::RustPathGuard
