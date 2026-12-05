// WSA-Next © 2026 Marek Wesołowski
// Portable NCI 1.0 packet helpers for the virtual NFC controller.
// This header deliberately has no Android dependencies so the packet contract can be tested
// on the Windows CI runner before it is wired into the AIDL HAL.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace WN::Nfc::Nci {

inline constexpr std::uint8_t kMessageData = 0x00;
inline constexpr std::uint8_t kMessageCommand = 0x20;
inline constexpr std::uint8_t kMessageResponse = 0x40;
inline constexpr std::uint8_t kMessageNotification = 0x60;
inline constexpr std::uint8_t kCoreGroup = 0x00;
inline constexpr std::uint8_t kRfGroup = 0x01;
inline constexpr std::uint8_t kCoreReset = 0x00;
inline constexpr std::uint8_t kCoreInit = 0x01;
inline constexpr std::uint8_t kRfDiscoverMap = 0x00;
inline constexpr std::uint8_t kRfDiscover = 0x03;
inline constexpr std::uint8_t kRfDiscoverSelect = 0x04;
inline constexpr std::uint8_t kRfIntfActivated = 0x05;
inline constexpr std::uint8_t kRfDeactivate = 0x06;
inline constexpr std::uint8_t kProtocolIsoDep = 0x04;
inline constexpr std::uint8_t kRfInterfaceIsoDep = 0x02;
inline constexpr std::uint8_t kRfTechModePollA = 0x00;
inline constexpr std::uint8_t kMaxControlPayload = 0xFF;
inline constexpr std::uint8_t kMaxDataPacketPayload = 0xF0;

struct PacketView {
    std::uint8_t messageType{};
    bool moreFragments{};
    std::uint8_t groupOrConnection{};
    std::uint8_t opcode{};
    std::span<const std::uint8_t> payload;
};

inline bool Parse(std::span<const std::uint8_t> bytes, PacketView& packet) noexcept {
    if (bytes.size() < 3 || bytes.size() != 3u + bytes[2]) return false;
    const auto mt = static_cast<std::uint8_t>(bytes[0] & 0xE0);
    if (mt != kMessageData && mt != kMessageCommand) return false;
    packet.messageType = mt;
    packet.moreFragments = (bytes[0] & 0x10) != 0;
    packet.groupOrConnection = static_cast<std::uint8_t>(bytes[0] & 0x0F);
    packet.opcode = mt == kMessageCommand ? static_cast<std::uint8_t>(bytes[1] & 0x3F) : 0;
    packet.payload = bytes.subspan(3);
    return true;
}

inline std::vector<std::uint8_t> Control(std::uint8_t messageType, std::uint8_t group,
                                         std::uint8_t opcode,
                                         std::span<const std::uint8_t> payload = {}) {
    if ((messageType != kMessageResponse && messageType != kMessageNotification) ||
        group > 0x0F || opcode > 0x3F || payload.size() > 255) return {};
    std::vector<std::uint8_t> packet;
    packet.reserve(3 + payload.size());
    packet.push_back(static_cast<std::uint8_t>(messageType | group));
    packet.push_back(opcode);
    packet.push_back(static_cast<std::uint8_t>(payload.size()));
    packet.insert(packet.end(), payload.begin(), payload.end());
    return packet;
}

inline std::vector<std::uint8_t> CoreResetResponse() {
    // NCI 1.0: status, NCI version, configuration status.
    constexpr std::array<std::uint8_t, 3> payload{0x00, 0x10, 0x00};
    return Control(kMessageResponse, kCoreGroup, kCoreReset, payload);
}

inline std::vector<std::uint8_t> CoreInitResponse() {
    // NCI 1.0: status, NFCC features, RF interfaces, connection/routing limits,
    // control/large-parameter limits, manufacturer ID, and zero-length manufacturer data.
    constexpr std::array<std::uint8_t, 15> payload{
        0x00,                         // status
        0x00, 0x00, 0x00, 0x00,       // NFCC features (no optional features)
        0x01,                         // number of supported RF interfaces
        kRfInterfaceIsoDep,           // ISO-DEP
        0x01,                         // maximum logical connections
        0x00, 0x00,                   // no listen-mode routing table
        kMaxControlPayload,           // maximum control packet payload
        0xFF, 0xFF,                   // maximum size for large parameters
        0x00,                         // manufacturer ID unavailable
        0x00                          // manufacturer-specific information length
    };
    return Control(kMessageResponse, kCoreGroup, kCoreInit, payload);
}

inline std::vector<std::uint8_t> StatusResponse(std::uint8_t group, std::uint8_t opcode,
                                                 std::uint8_t status = 0) {
    const std::array<std::uint8_t, 1> payload{status};
    return Control(kMessageResponse, group, opcode, payload);
}

inline std::vector<std::uint8_t> TypeADiscoveryNotification() {
    // Synthetic NFC-A / ISO-DEP target. UID and ATS are deliberately stable placeholders:
    // the contact-card ATR does not reveal the card's contactless UID or ATS.
    constexpr std::array<std::uint8_t, 13> payload{
        0x01,                         // discovery ID
        kProtocolIsoDep,              // RF protocol
        kRfTechModePollA,             // RF technology and mode
        0x08,                         // RF technology specific parameter length
        0x04, 0x00,                   // SENS_RES
        0x04,                         // NFCID1 length
        0x04, 0x11, 0x22, 0x33,       // synthetic NFCID1
        0x20,                         // SEL_RES: ISO-DEP capable
        0x00                          // last discovery notification
    };
    return Control(kMessageNotification, kRfGroup, kRfDiscover, payload);
}

inline std::vector<std::uint8_t> TypeAActivatedNotification() {
    // NFC-A ISO-DEP activation with a synthetic ATS (TL=5, T0=0x75, TA=0x77,
    // TB=0x81, TC=0x02). The actual APDU exchange is forwarded to Windows PC/SC.
    constexpr std::array<std::uint8_t, 24> payload{
        0x01,                         // discovery ID
        kRfInterfaceIsoDep,           // RF interface
        kProtocolIsoDep,              // RF protocol
        kRfTechModePollA,             // activation RF technology and mode
        kMaxDataPacketPayload,        // max data packet payload
        0x01,                         // initial credits
        0x08,                         // RF technology specific parameter length
        0x04, 0x00,                   // SENS_RES
        0x04, 0x04, 0x11, 0x22, 0x33, // NFCID1 length and UID
        0x20,                         // SEL_RES
        0x00,                         // data exchange RF technology and mode: NFC-A poll
        0x00,                         // TX bit rate: 106 kbit/s
        0x00,                         // RX bit rate: 106 kbit/s
        0x05,                         // activation parameter length
        0x05, 0x75, 0x77, 0x81, 0x02  // ATS
    };
    return Control(kMessageNotification, kRfGroup, kRfIntfActivated, payload);
}

inline std::vector<std::uint8_t> DeactivationNotification(std::uint8_t type,
                                                            std::uint8_t reason) {
    const std::array<std::uint8_t, 2> payload{type, reason};
    return Control(kMessageNotification, kRfGroup, kRfDeactivate, payload);
}

inline std::vector<std::uint8_t> DataPacket(std::span<const std::uint8_t> payload,
                                            std::uint8_t connectionId = 0,
                                            bool moreFragments = false) {
    if (connectionId > 0x0F || payload.size() > 255) return {};
    std::vector<std::uint8_t> packet;
    packet.reserve(3 + payload.size());
    packet.push_back(static_cast<std::uint8_t>(kMessageData |
        (moreFragments ? 0x10 : 0x00) | connectionId));
    packet.push_back(0x00);
    packet.push_back(static_cast<std::uint8_t>(payload.size()));
    packet.insert(packet.end(), payload.begin(), payload.end());
    return packet;
}

}  // namespace WN::Nfc::Nci
