// WSA-Next © 2026 Marek Wesołowski - wesmar
#include "nfc/Pcsc.h"

#include <winscard.h>
#include <cwchar>
#include <vector>

#pragma comment(lib, "Winscard.lib")

namespace WN::Nfc {
namespace {

class Context {
public:
    Context() { m_error = SCardEstablishContext(SCARD_SCOPE_USER, nullptr, nullptr, &m_handle); }
    ~Context() { if (m_handle) SCardReleaseContext(m_handle); }
    Context(const Context&) = delete;
    Context& operator=(const Context&) = delete;

    LONG error() const noexcept { return m_error; }
    SCARDCONTEXT get() const noexcept { return m_handle; }

private:
    SCARDCONTEXT m_handle = 0;
    LONG m_error = SCARD_E_NO_SERVICE;
};

}  // namespace

Scan Inspect() {
    Scan result;
    Context context;
    if (context.error() != SCARD_S_SUCCESS) {
        result.error = context.error();
        return result;
    }

    DWORD chars = SCARD_AUTOALLOCATE;
    LPWSTR names = nullptr;
    const LONG listed = SCardListReadersW(context.get(), nullptr, reinterpret_cast<LPWSTR>(&names), &chars);
    if (listed == SCARD_E_NO_READERS_AVAILABLE) return result;
    if (listed != SCARD_S_SUCCESS) {
        result.error = listed;
        return result;
    }

    for (const wchar_t* name = names; *name; name += wcslen(name) + 1) {
        Reader reader;
        reader.name = name;

        SCARDHANDLE card = 0;
        DWORD activeProtocol = 0;
        reader.error = SCardConnectW(context.get(), name, SCARD_SHARE_SHARED,
                                     SCARD_PROTOCOL_T0 | SCARD_PROTOCOL_T1, &card, &activeProtocol);
        if (reader.error == SCARD_S_SUCCESS) {
            reader.protocol = activeProtocol;
            DWORD state = 0;
            DWORD protocol = 0;
            wchar_t readerName[256]{};
            DWORD readerNameChars = static_cast<DWORD>(sizeof(readerName) / sizeof(readerName[0]));
            DWORD atrBytes = SCARD_ATR_LENGTH;
            reader.atr.resize(SCARD_ATR_LENGTH);
            reader.error = SCardStatusW(card, readerName, &readerNameChars, &state, &protocol,
                                        reader.atr.data(), &atrBytes);
            if (reader.error == SCARD_S_SUCCESS) {
                reader.protocol = protocol;
                reader.atr.resize(atrBytes);
            } else {
                reader.atr.clear();
            }
            SCardDisconnect(card, SCARD_LEAVE_CARD);
        }
        result.readers.push_back(std::move(reader));
    }

    SCardFreeMemory(context.get(), names);
    return result;
}

}  // namespace WN::Nfc
