// WSA-Next © 2026 Marek Wesołowski - wesmar
// Portable NFC wire-protocol tests. No reader, card, Android image or network is required.
#include "nfc/Protocol.h"
#include "nfc/Nci.h"

#include <cstdint>
#include <iostream>
#include <span>
#include <vector>

using namespace WN::Nfc::Wire;

namespace {
int failures = 0;
#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": CHECK failed: " #condition "\n"; ++failures; \
} } while (false)

void EmptyFrame() {
    const auto bytes = Encode(Type::Hello, {});
    CHECK(bytes.size() == kHeaderSize);
    Decoder decoder;
    CHECK(decoder.Feed(bytes));
    const auto frame = decoder.Next();
    CHECK(frame.has_value());
    if (frame) {
        CHECK(frame->type == Type::Hello);
        CHECK(frame->payload.empty());
    }
    CHECK(!decoder.Next().has_value());
    CHECK(!decoder.failed());
}

void FragmentedHeaderAndPayload() {
    const std::vector<std::uint8_t> payload{0x00, 0xA4, 0x00, 0x00, 0x02, 0x3F, 0x00};
    const auto bytes = Encode(Type::ApduRequest, payload);
    Decoder decoder;
    CHECK(decoder.Feed(std::span(bytes).first(3)));
    CHECK(!decoder.Next().has_value());
    CHECK(decoder.Feed(std::span(bytes).subspan(3, 4)));
    CHECK(!decoder.Next().has_value());
    CHECK(decoder.Feed(std::span(bytes).subspan(7, 2)));
    CHECK(!decoder.Next().has_value());
    CHECK(decoder.Feed(std::span(bytes).subspan(9)));
    const auto frame = decoder.Next();
    CHECK(frame.has_value());
    if (frame) {
        CHECK(frame->type == Type::ApduRequest);
        CHECK(frame->payload == payload);
    }
}

void MultipleFramesInOneRead() {
    const std::vector<std::uint8_t> first{1, 2, 3};
    const std::vector<std::uint8_t> second{0x90, 0x00};
    auto bytes = Encode(Type::ApduRequest, first);
    const auto tail = Encode(Type::ApduResponse, second);
    bytes.insert(bytes.end(), tail.begin(), tail.end());

    Decoder decoder;
    CHECK(decoder.Feed(bytes));
    const auto a = decoder.Next();
    const auto b = decoder.Next();
    CHECK(a && a->type == Type::ApduRequest && a->payload == first);
    CHECK(b && b->type == Type::ApduResponse && b->payload == second);
    CHECK(!decoder.Next());
    CHECK(!decoder.failed());
}

void MaximumPayload() {
    const std::vector<std::uint8_t> payload(kMaxPayload, 0xA5);
    const auto bytes = Encode(Type::ApduRequest, payload);
    CHECK(bytes.size() == kHeaderSize + kMaxPayload);
    Decoder decoder;
    CHECK(decoder.Feed(bytes));
    const auto frame = decoder.Next();
    CHECK(frame && frame->payload == payload);
}

void RejectInvalidFrames() {
    auto bytes = Encode(Type::Hello, {});
    bytes[0] = 'X';
    Decoder badMagic;
    CHECK(badMagic.Feed(bytes));
    CHECK(!badMagic.Next());
    CHECK(badMagic.failed());

    bytes = Encode(Type::Hello, {});
    bytes[4] = static_cast<std::uint8_t>(kVersion + 1);
    Decoder badVersion;
    CHECK(badVersion.Feed(bytes));
    CHECK(!badVersion.Next());
    CHECK(badVersion.failed());

    bytes = Encode(Type::Hello, {});
    bytes[5] = 0xFF;
    Decoder badType;
    CHECK(badType.Feed(bytes));
    CHECK(!badType.Next());
    CHECK(badType.failed());

    Decoder overflow;
    const std::vector<std::uint8_t> tooMuch(kMaxBuffered + 1, 0);
    CHECK(!overflow.Feed(tooMuch));
    CHECK(overflow.failed());
}

void RejectInvalidEncode() {
    bool rejected = false;
    try {
        const std::vector<std::uint8_t> payload(kMaxPayload + 1);
        (void)Encode(Type::ApduRequest, payload);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    CHECK(rejected);
}

void NciCommandParsing() {
    using namespace WN::Nfc::Nci;
    const std::vector<std::uint8_t> command{0x21, 0x03, 0x01, 0x00};
    PacketView packet;
    CHECK(Parse(command, packet));
    CHECK(packet.messageType == kMessageCommand);
    CHECK(packet.groupOrConnection == kRfGroup);
    CHECK(packet.opcode == kRfDiscover);
    CHECK(packet.payload.size() == 1 && packet.payload[0] == 0x00);

    const std::vector<std::uint8_t> data{0x10, 0x00, 0x02, 0xAA, 0xBB};
    CHECK(Parse(data, packet));
    CHECK(packet.messageType == kMessageData);
    CHECK(packet.moreFragments);
    CHECK(packet.groupOrConnection == 0);
    CHECK(packet.payload.size() == 2);

    const std::vector<std::uint8_t> truncated{0x21, 0x03, 0x02, 0x00};
    CHECK(!Parse(truncated, packet));
    const std::vector<std::uint8_t> response{0x41, 0x03, 0x01, 0x00};
    CHECK(!Parse(response, packet)); // The HAL accepts host commands and data only.
}

void NciInitializationPackets() {
    using namespace WN::Nfc::Nci;
    const std::vector<std::uint8_t> reset{0x40, 0x00, 0x03, 0x00, 0x10, 0x00};
    CHECK(CoreResetResponse() == reset);

    const auto init = CoreInitResponse();
    CHECK(init.size() == 21);
    CHECK(init[0] == 0x40 && init[1] == kCoreInit && init[2] == 18);
    CHECK(init[3] == 0x00);
    CHECK(init[8] == 0x01);
    CHECK(init[9] == kRfInterfaceIsoDep);
    CHECK(init[10] == 0x01);
    CHECK(init[11] == 0x00 && init[12] == 0x00);
    CHECK(init[17] == 0x00);
}

void NciDiscoveryPackets() {
    using namespace WN::Nfc::Nci;
    const auto discover = TypeADiscoveryNotification();
    CHECK(discover.size() == 16);
    CHECK(discover[0] == (kMessageNotification | kRfGroup));
    CHECK(discover[1] == kRfDiscover);
    CHECK(discover[2] == 13);
    CHECK(discover[3] == 0x01);
    CHECK(discover[4] == kProtocolIsoDep);
    CHECK(discover[6] == 0x08);
    CHECK(discover[15] == 0x00);

    const auto activated = TypeAActivatedNotification();
    CHECK(activated.size() == 27);
    CHECK(activated[0] == (kMessageNotification | kRfGroup));
    CHECK(activated[1] == kRfIntfActivated);
    CHECK(activated[2] == 24);
    CHECK(activated[4] == kRfInterfaceIsoDep);
    CHECK(activated[5] == kProtocolIsoDep);
    CHECK(activated[18] == 0x00); // NFC-A poll mode
    CHECK(activated[22] == 0x05); // ATS length
}

void NciDataPackets() {
    using namespace WN::Nfc::Nci;
    const std::vector<std::uint8_t> payload{0x90, 0x00, 0xA5};
    const std::vector<std::uint8_t> expected{0x10, 0x00, 0x03, 0x90, 0x00, 0xA5};
    CHECK(DataPacket(payload, 0, true) == expected);
    CHECK(DataPacket(payload, 1, false)[0] == 0x01);
    const std::vector<std::uint8_t> empty;
    const std::vector<std::uint8_t> emptyPresenceCheck{0x00, 0x00, 0x00};
    CHECK(DataPacket(empty, 0) == emptyPresenceCheck);
    PacketView packet;
    CHECK(Parse(emptyPresenceCheck, packet));
    CHECK(packet.messageType == kMessageData && packet.payload.empty());
    CHECK(DataPacket(std::vector<std::uint8_t>(256), 0).empty());
}

}  // namespace

int main() {
    EmptyFrame();
    FragmentedHeaderAndPayload();
    MultipleFramesInOneRead();
    MaximumPayload();
    RejectInvalidFrames();
    RejectInvalidEncode();
    NciCommandParsing();
    NciInitializationPackets();
    NciDiscoveryPackets();
    NciDataPackets();
    if (failures) {
        std::cerr << failures << " NFC protocol test(s) failed\n";
        return 1;
    }
    std::cout << "All NFC protocol tests passed\n";
    return 0;
}
