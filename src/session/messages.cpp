#include "session/messages.h"

namespace blasto::session {
namespace {

// Which parts of an input follow. Most inputs are a few buttons.
enum Has : u8 { kLeft = 1, kRight = 2, kView = 4, kRequest = 8, kButtons = 16 };
constexpr std::size_t kLongestText = 4096;

}  // namespace

void write(sh::net::Writer& out, const PlayerInput& input) {
    u8 has = 0;
    if (input.buttons != 0) has |= kButtons;
    if (input.left_x != 0 || input.left_y != 0) has |= kLeft;
    if (input.right_x != 0 || input.right_y != 0) has |= kRight;
    if (input.has_view != 0) has |= kView;
    if (input.request != MenuRequest::None) has |= kRequest;
    out.u8(has);
    if ((has & kButtons) != 0) out.varint(input.buttons);
    if ((has & kLeft) != 0) out.i8(input.left_x), out.i8(input.left_y);
    if ((has & kRight) != 0) out.i8(input.right_x), out.i8(input.right_y);
    if ((has & kView) != 0) {
        out.u8(input.has_view);
        out.svarint(input.view_yaw);
        out.svarint(input.view_pitch);
    }
    if ((has & kRequest) != 0) {
        out.u8(static_cast<u8>(input.request));
        out.svarint(input.request_value);
    }
}

PlayerInput read_input(sh::net::Reader& in) {
    PlayerInput input;
    const u8 has = in.u8();
    if ((has & kButtons) != 0) input.buttons = static_cast<u32>(in.varint());
    if ((has & kLeft) != 0) {
        input.left_x = in.i8();
        input.left_y = in.i8();
    }
    if ((has & kRight) != 0) {
        input.right_x = in.i8();
        input.right_y = in.i8();
    }
    if ((has & kView) != 0) {
        input.has_view = in.u8();
        input.view_yaw = static_cast<s16>(in.svarint());
        input.view_pitch = static_cast<s16>(in.svarint());
    }
    if ((has & kRequest) != 0) {
        const u8 request = in.u8();
        if (request > static_cast<u8>(MenuRequest::InvertSwim)) in.fail();
        input.request = static_cast<MenuRequest>(request);
        input.request_value = static_cast<s16>(in.svarint());
    }
    return in.failed() ? PlayerInput{} : input;
}

void write(sh::net::Writer& out, const Event& event) {
    out.varint(static_cast<u64>(event.type));
    out.svarint(event.player);
    out.varint(event.entity.id);
    for (const s32 value : {event.pos.x, event.pos.y, event.pos.z}) out.svarint(value);
    out.u32(event.bank);
    for (const char c : event.name.chars) out.u8(static_cast<u8>(c));
    for (const s32 value : event.args) out.svarint(value);
    out.str(event.text);
}

Event read_event(sh::net::Reader& in) {
    Event event;
    const u64 type = in.varint();
    if (type > static_cast<u64>(EventType::Custom)) in.fail();
    event.type = static_cast<EventType>(type);
    event.player = static_cast<s16>(in.svarint());
    event.entity.id = static_cast<u32>(in.varint());
    for (s32* value : {&event.pos.x, &event.pos.y, &event.pos.z}) *value = static_cast<s32>(in.svarint());
    event.bank = in.u32();
    for (char& c : event.name.chars) c = static_cast<char>(in.u8());
    for (s32& value : event.args) value = static_cast<s32>(in.svarint());
    const std::vector<u8> text = in.blob(kLongestText);
    event.text.assign(text.begin(), text.end());
    return event;
}

}  // namespace blasto::session
