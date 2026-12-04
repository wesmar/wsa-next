// WSA-Next © 2026 Marek Wesołowski - wesmar
// Portable NFC wire-protocol tests. No reader, card, Android image or network is required.
#include "nfc/Protocol.h"

#include <cstdint>
#include <iostream>
#include <limits>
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
}  // namespace

int main() {
    EmptyFrame();
    FragmentedHeaderAndPayload();
    MultipleFramesInOneRead();
    MaximumPayload();
    RejectInvalidFrames();
    RejectInvalidEncode();
    if (failures) {
        std::cerr << failures << " NFC protocol test(s) failed\n";
        return 1;
    }
    std::cout << "All NFC protocol tests passed\n";
    return 0;
}
