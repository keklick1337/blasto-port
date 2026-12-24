#include "session/host.h"

#include <algorithm>

namespace blasto::session {
namespace {

constexpr std::size_t kPiece = 16 * 1024;  // of a whole snapshot: what every WebRTC implementation carries
constexpr u8 kNoPlace = 0xFF;
constexpr std::size_t kMostInputs = 64;

Packet packet(bool reliable, sh::net::Writer& out) { return {reliable, out.take()}; }

}  // namespace

Host::Host(World& world, HostSettings settings) : world_(world), settings_(settings) {}

Host::Peer Host::connect() {
    clients_.emplace(next_peer_, Client{});
    return next_peer_++;
}

void Host::disconnect(Peer peer) {
    const auto found = clients_.find(peer);
    if (found == clients_.end()) return;
    if (found->second.slot >= 0) leaving_ = static_cast<u8>(leaving_ | 1 << found->second.slot);
    clients_.erase(found);
}

int Host::slot_of(Peer peer) const {
    const auto found = clients_.find(peer);
    return found == clients_.end() ? -1 : found->second.slot;
}

void Host::receive(Peer peer, std::span<const u8> bytes) {
    const auto found = clients_.find(peer);
    if (found == clients_.end() || bytes.empty()) return;
    Client& client = found->second;
    sh::net::Reader in(bytes);
    switch (static_cast<Message>(in.u8())) {
        case Message::Hello: {
            const bool same_rules = in.varint() == kProtocol && in.at_end();
            if (same_rules) client.wants_in = client.slot < 0;
            if (same_rules) break;
            sh::net::Writer out;
            out.u8(static_cast<u8>(Message::Welcome));
            out.varint(kProtocol);
            out.u8(kNoPlace);
            client.out.push_back(packet(true, out));
            break;
        }
        case Message::Input: {
            const u32 has_tick = static_cast<u32>(in.varint());
            u32 number = static_cast<u32>(in.varint());
            const std::size_t count = in.count(kMostInputs);
            std::vector<PlayerInput> inputs;
            for (std::size_t i = 0; i < count; ++i) inputs.push_back(read_input(in));
            if (!in.at_end()) return;
            if (has_tick <= tick_ && has_tick > client.has_tick) client.has_tick = has_tick;
            for (const PlayerInput& input : inputs) {
                if (number > client.used && number <= client.used + kMostInputs)
                    client.inputs.try_emplace(number, input);
                ++number;
            }
            break;
        }
        case Message::Bye:
            disconnect(peer);
            break;
        default:
            break;
    }
}

void Host::let_in(Client& client, TickInput& input) {
    client.wants_in = false;
    for (int slot = 1; slot < kMaxPlayers; ++slot) {
        const u8 bit = static_cast<u8>(1 << slot);
        const bool taken = world_.player(slot).connected != 0 || (input.join & bit) != 0 || (input.leave & bit) != 0;
        if (taken) continue;
        client.slot = slot;
        input.join |= bit;
        break;
    }
    sh::net::Writer out;
    out.u8(static_cast<u8>(Message::Welcome));
    out.varint(kProtocol);
    out.u8(client.slot < 0 ? kNoPlace : static_cast<u8>(client.slot));
    client.out.push_back(packet(true, out));
}

PlayerInput Host::next_input(Client& client) {
    const auto take = [&] {
        client.used = client.inputs.begin()->first;
        const PlayerInput input = client.inputs.begin()->second;
        client.inputs.erase(client.inputs.begin());
        return input;
    };
    if (client.inputs.empty()) {
        if (client.used != 0) ++statistics_.missing_inputs;
        // He goes on with what he did; a turn or a choice happens once.
        client.last.view_yaw = client.last.view_pitch = 0;
        client.last.request = MenuRequest::None;
        return client.last;
    }
    PlayerInput input = take();
    while (static_cast<int>(client.inputs.size()) > settings_.longest_input_queue) {
        // Two of his ticks become one: nothing that was pressed or turned is lost.
        const PlayerInput later = take();
        const PlayerInput earlier = input;
        input = later;
        input.buttons |= earlier.buttons;
        input.view_yaw = static_cast<s16>(input.view_yaw + earlier.view_yaw);
        input.view_pitch = static_cast<s16>(input.view_pitch + earlier.view_pitch);
        if (input.request == MenuRequest::None) {
            input.request = earlier.request;
            input.request_value = earlier.request_value;
        }
    }
    client.last = input;
    return input;
}

void Host::tick(const PlayerInput& own) {
    TickInput input;
    input.leave = std::exchange(leaving_, u8{0});
    input.players[0] = own;
    for (auto& [peer, client] : clients_) {
        if (client.wants_in) let_in(client, input);
        if (client.slot >= 0) input.players[static_cast<std::size_t>(client.slot)] = next_input(client);
    }
    world_.tick(input);
    played_ = input;
    ++tick_;
    if (clients_.empty()) {
        snapshots_.clear();
        return;
    }
    if (tick_ % static_cast<u32>(std::max(settings_.snapshot_every, 1)) == 0 || snapshots_.empty()) {
        snapshots_.push_back(take_snapshot(world_, tick_));
        while (static_cast<int>(snapshots_.size()) > std::max(settings_.kept_snapshots, 2)) snapshots_.pop_front();
    }
    for (auto& [peer, client] : clients_)
        if (client.slot >= 0) send(client);
}

const Snapshot* Host::snapshot(u32 tick) const {
    const auto found = std::ranges::find(snapshots_, tick, &Snapshot::tick);
    return found == snapshots_.end() ? nullptr : &*found;
}

void Host::send_whole(Client& client) {
    const Snapshot& now = snapshots_.back();
    const std::vector<u8> bytes = encode(nullptr, now);
    client.whole_tick = now.tick;
    ++statistics_.whole_count;
    statistics_.whole_bytes += bytes.size();
    const std::size_t count = (bytes.size() + kPiece - 1) / kPiece;
    for (std::size_t i = 0; i < count; ++i) {
        sh::net::Writer out;
        out.u8(static_cast<u8>(Message::Whole));
        out.varint(i);
        out.varint(count);
        out.varint(client.used);
        out.raw(std::span(bytes).subspan(i * kPiece, std::min(kPiece, bytes.size() - i * kPiece)));
        client.out.push_back(packet(true, out));
    }
}

void Host::send(Client& client) {
    if (!world_.events().empty()) {
        sh::net::Writer out;
        out.u8(static_cast<u8>(Message::Events));
        out.varint(tick_);
        std::vector<const Event*> events;
        for (const Event& event : world_.events())
            if (event.player < 0 || event.player == client.slot) events.push_back(&event);
        out.varint(events.size());
        for (const Event* event : events) write(out, *event);
        if (!events.empty()) {
            statistics_.event_bytes += out.size();
            client.out.push_back(packet(true, out));
        }
    }
    const Snapshot* base = client.has_tick != 0 ? snapshot(client.has_tick) : nullptr;
    if (base == nullptr) {
        // None yet, or too old. One whole state at a time.
        const bool on_its_way =
            client.whole_tick != 0 && client.has_tick < client.whole_tick && snapshot(client.whole_tick) != nullptr;
        if (!on_its_way) send_whole(client);
        return;
    }
    const Snapshot& now = snapshots_.back();
    if (now.tick != tick_ || now.tick == base->tick) return;
    sh::net::Writer out;
    out.u8(static_cast<u8>(Message::Tick));
    out.varint(client.used);
    for (const PlayerInput& input : played_.players) write(out, input);
    out.raw(encode(base, now));
    ++statistics_.tick_count;
    statistics_.tick_bytes += out.size();
    statistics_.largest_tick = std::max<u64>(statistics_.largest_tick, out.size());
    client.out.push_back(packet(false, out));
}

std::vector<Packet> Host::take(Peer peer) {
    const auto found = clients_.find(peer);
    return found == clients_.end() ? std::vector<Packet>{} : std::exchange(found->second.out, {});
}

}  // namespace blasto::session
