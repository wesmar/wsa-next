// WSA-Next © 2026 Marek Wesołowski - wesmar
// Windows PC/SC access to a contact smart-card reader.
#pragma once

#include <Windows.h>
#include <winscard.h>
#include <cstdint>
#include <string>
#include <vector>

namespace WN::Nfc {

struct Reader {
    std::wstring name;
    LONG error = SCARD_S_SUCCESS;
    DWORD protocol = 0;
    std::vector<std::uint8_t> atr;
};

struct Scan {
    LONG error = SCARD_S_SUCCESS;
    std::vector<Reader> readers;
};

// Enumerate PC/SC readers and inspect cards that can be connected.
// This is deliberately read-only: it does not transmit APDUs.
Scan Inspect();

}  // namespace WN::Nfc
