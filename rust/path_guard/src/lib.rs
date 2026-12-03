// WSA-Next © 2026 Marek Wesołowski - wesmar
#![no_std]

// Windows path policy shared by the manifest reader and tar extractor.
// This crate deliberately has no dependencies and uses UTF-16 slices directly so the
// static library can be linked into the existing MSVC executable without a C runtime bridge.

#[inline]
fn ascii_eq(units: &[u16], expected: &[u8]) -> bool {
    units.len() == expected.len()
        && units.iter().zip(expected).all(|(&unit, &byte)| {
            let upper = if (b'a' as u16..=b'z' as u16).contains(&unit) {
                unit - 32
            } else {
                unit
            };
            upper == byte as u16
        })
}

fn reserved_name(element: &[u16]) -> bool {
    if element.is_empty() || element == [b'.' as u16] || element == [b'.' as u16, b'.' as u16] {
        return false;
    }
    if element.last().is_some_and(|&unit| unit == 46 || unit == 32) {
        return true;
    }

    // Windows device names are reserved even when followed by an extension.
    let mut end = element.iter().position(|&unit| unit == b'.' as u16).unwrap_or(element.len());
    while end > 0 && element[end - 1] == b' ' as u16 {
        end -= 1;
    }
    let base = &element[..end];
    if ascii_eq(base, b"CON")
        || ascii_eq(base, b"PRN")
        || ascii_eq(base, b"AUX")
        || ascii_eq(base, b"NUL")
        || ascii_eq(base, b"CONIN$")
        || ascii_eq(base, b"CONOUT$")
    {
        return true;
    }

    base.len() == 4
        && (ascii_eq(&base[..3], b"COM") || ascii_eq(&base[..3], b"LPT"))
        && (matches!(base[3], 48..=57 | 0x00B9 | 0x00B2 | 0x00B3))
}

#[inline]
fn is_tar_forbidden(unit: u16) -> bool {
    unit < 0x20 || matches!(unit, 58 | 42 | 63 | 34 | 60 | 62 | 124)
}

fn validate_tar_path(path: &[u16]) -> bool {
    // Tar entry names must be relative; reject rooted and UNC-style paths before
    // splitting so leading separators cannot disappear as empty components.
    if path.first().is_some_and(|&unit| unit == b'/' as u16 || unit == b'\\' as u16) {
        return false;
    }

    let mut start = 0;
    while start <= path.len() {
        let mut end = start;
        while end < path.len() && path[end] != b'/' as u16 && path[end] != b'\\' as u16 {
            end += 1;
        }
        let part = &path[start..end];
        start = end + 1;

        if part.is_empty() || part == [b'.' as u16] {
            continue;
        }
        if part == [b'.' as u16, b'.' as u16]
            || part.iter().copied().any(is_tar_forbidden)
            || reserved_name(part)
        {
            return false;
        }
    }
    true
}

fn validate_target_path(path: &[u16]) -> bool {
    if path.is_empty()
        || path[0] == b'/' as u16
        || path[0] == b'\\' as u16
        || path.contains(&(b':' as u16))
    {
        return false;
    }

    let mut start = 0;
    while start <= path.len() {
        let mut end = start;
        while end < path.len() && path[end] != b'/' as u16 && path[end] != b'\\' as u16 {
            end += 1;
        }
        let part = &path[start..end];
        start = end + 1;

        if part.is_empty()
            || part == [b'.' as u16]
            || part == [b'.' as u16, b'.' as u16]
            || part.iter().copied().any(is_tar_forbidden)
            || reserved_name(part)
        {
            return false;
        }
    }
    true
}

unsafe fn input_slice<'a>(data: *const u16, length: usize) -> Option<&'a [u16]> {
    if length == 0 {
        return Some(&[]);
    }
    if data.is_null() || length > isize::MAX as usize / core::mem::size_of::<u16>() {
        return None;
    }
    // The caller guarantees that the pointer addresses readable UTF-16 code units.
    Some(unsafe { core::slice::from_raw_parts(data, length) })
}

// Use the process CRT's abort routine: a panic must terminate the process rather
// than spin forever inside a native caller.
extern "C" {
    fn abort() -> !;
}

#[cfg(not(test))]
#[panic_handler]
fn panic(_info: &core::panic::PanicInfo<'_>) -> ! {
    unsafe { abort() }
}

#[no_mangle]
pub unsafe extern "C" fn wsa_reserved_name(data: *const u16, length: usize) -> bool {
    let Some(units) = (unsafe { input_slice(data, length) }) else {
        return true;
    };
    reserved_name(units)
}

#[no_mangle]
pub unsafe extern "C" fn wsa_validate_tar_path(data: *const u16, length: usize) -> bool {
    let Some(units) = (unsafe { input_slice(data, length) }) else {
        return false;
    };
    validate_tar_path(units)
}

#[no_mangle]
pub unsafe extern "C" fn wsa_validate_target_path(data: *const u16, length: usize) -> bool {
    let Some(units) = (unsafe { input_slice(data, length) }) else {
        return false;
    };
    validate_target_path(units)
}

#[cfg(test)]
extern crate std;

#[cfg(test)]
mod tests {
    use super::*;
    use std::prelude::v1::*;

    fn units(value: &str) -> std::vec::Vec<u16> {
        value.encode_utf16().collect()
    }

    #[test]
    fn windows_device_names_are_rejected() {
        for name in ["CON", "con.txt", "NUL", "AUX.log", "COM1", "lpt9", "COM¹", "LPT²", "CONIN$", "CONOUT$"] {
            assert!(reserved_name(&units(name)), "{name}");
        }
        assert!(!reserved_name(&units("console.txt")));
        assert!(!reserved_name(&units("normal-name")));
    }

    #[test]
    fn windows_trailing_dot_and_space_are_rejected() {
        assert!(reserved_name(&units("file.")));
        assert!(reserved_name(&units("file ")));
        assert!(!reserved_name(&units(".")));
        assert!(!reserved_name(&units("..")));
    }

    #[test]
    fn tar_paths_reject_traversal_and_windows_special_names() {
        for path in ["../escape", "a/../../escape", "C:/escape", "CON.txt", "a/COM1/file", "a/bad:name", "/server/share", "//server/share", "\\server\\share", "\\\\server\\share"] {
            assert!(!validate_tar_path(&units(path)), "{path}");
        }
        for path in ["", "system/bin/app", "a//./b", "folder\\file"] {
            assert!(validate_tar_path(&units(path)), "{path}");
        }
    }

    #[test]
    fn manifest_targets_must_be_relative_and_unambiguous() {
        for path in ["", "../escape", "./file", "a//b", "/absolute", "\\server\\share", "C:file", "CON.txt", "a|b", "bad\u{0001}name", "bad\u{001f}name"] {
            assert!(!validate_target_path(&units(path)), "{path}");
        }
        for path in ["system.vhdx", "windows/system.img", "archive.tar"] {
            assert!(validate_target_path(&units(path)), "{path}");
        }
    }
    #[test]
    fn exported_ffi_functions_validate_paths_and_null_pointers() {
        let safe_target = units("system\\system.vhdx");
        let unsafe_target = units("..\\escape");
        let safe_tar = units("system/bin/app");
        let unsafe_tar = units("../escape");
        let reserved = units("CON.txt");
        unsafe {
            assert!(wsa_validate_target_path(safe_target.as_ptr(), safe_target.len()));
            assert!(!wsa_validate_target_path(unsafe_target.as_ptr(), unsafe_target.len()));
            assert!(wsa_validate_tar_path(safe_tar.as_ptr(), safe_tar.len()));
            assert!(!wsa_validate_tar_path(unsafe_tar.as_ptr(), unsafe_tar.len()));
            assert!(wsa_reserved_name(reserved.as_ptr(), reserved.len()));
            assert!(!wsa_validate_target_path(core::ptr::null(), 1));
            assert!(!wsa_validate_tar_path(core::ptr::null(), 1));
            assert!(wsa_reserved_name(core::ptr::null(), 1));
            assert!(!wsa_validate_target_path(core::ptr::null(), 0));
        }
    }

}
