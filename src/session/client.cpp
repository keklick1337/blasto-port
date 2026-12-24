#include "session/client.h"

#include "engine/log/sh_log.h"

#include <algorithm>

namespace blasto::session {
namespace {

constexpr std::size_t kMostPieces = 1024;
constexpr std::size_t kMostEvents = 4096;
constexpr std::size_t kMostSent = 24;  // inputs in one packet

}  // namespace

Client::Client(World& world, ClientSettings settings) : world_(world), settings_(settings) {
    sh::net::Writer out;
    out.u8(static_cast<u8>(Message::Hello));
    out.varint(kProtocol);
    out_.push_back({true, out.take()});
}

void Client::leave() {
    sh::net::Writer out;
    out.u8(static_cast<u8>(Message::Bye));
    out_.push_back({true, out.take()});
}

void Client::take_snapshot(std::optional<Snapshot> snapshot) {
    if (!snapshot || snapshot->tick <= host_tick()) return;
    snapshots_.push_back(std::move(*snapshot));
    while (static_cast<int>(snapshots_.size()) > std::max(settings_.kept_snapshots, 2)) snapshots_.pop_front();
    fresh_ = true;
}

void Client::receive(std::span<const u8> bytes) {
    if (bytes.empty()) return;
    sh::net::Reader in(bytes);
    const auto rest = [&] { return bytes.subspan(bytes.size() - in.remaining()); };
    switch (static_cast<Message>(in.u8())) {
        case Message::Welcome: {
            const u64 protocol = in.varint();
            const u8 slot = in.u8();
            if (protocol != kProtocol || slot >= kMaxPlayers || !in.at_end()) {
                state_ = State::Refused;
                return;
            }
            slot_ = slot;
            break;
        }
        case Message::Whole: {
            const std::size_t number = static_cast<std::size_t>(in.varint());
            const std::size_t count = static_cast<std::size_t>(in.varint());
            const u32 used = static_cast<u32>(in.varint());
            if (in.failed() || count > kMostPieces || number >= count) return;
            if (number == 0) {
                whole_.clear();
                pieces_ = 0;
            }
            if (number != pieces_) return;
            whole_.insert(whole_.end(), rest().begin(), rest().end());
            if (++pieces_ < count) return;
            take_snapshot(decode(nullptr, whole_));
            used_ = std::max(used_, used);
            whole_.clear();
            pieces_ = 0;
            break;
        }
        case Message::Tick: {
            const u32 used = static_cast<u32>(in.varint());
            std::array<PlayerInput, kMaxPlayers> inputs;
            for (PlayerInput& input : inputs) input = read_input(in);
            sh::net::Reader head(rest());
            const u32 tick = static_cast<u32>(head.varint());
            const u64 base = head.varint();
            if (in.failed() || head.failed() || base == 0 || tick <= host_tick()) return;
            const auto found = std::ranges::find(snapshots_, static_cast<u32>(base - 1), &Snapshot::tick);
            if (found == snapshots_.end()) return;
            take_snapshot(decode(&*found, rest()));
            if (host_tick() != tick) return;
            used_ = std::max(used_, used);
            others_ = inputs;
            // What they turned and chose, they did once.
            for (PlayerInput& input : others_) {
                input.view_yaw = input.view_pitch = 0;
                input.request = MenuRequest::None;
            }
            break;
        }
        case Message::Events: {
            in.varint();  // the tick
            const std::size_t count = in.count(kMostEvents, 8);
            std::vector<Event> events;
            for (std::size_t i = 0; i < count; ++i) events.push_back(read_event(in));
            if (!in.at_end()) return;
            std::ranges::move(events, std::back_inserter(arriving_));
            break;
        }
        default:
            break;
    }
}

void Client::play(const PlayerInput& own) {
    TickInput input;
    input.players = others_;
    input.players[static_cast<std::size_t>(slot_)] = own;
    world_.tick(input);
}

void Client::send_inputs() {
    sh::net::Writer out;
    out.u8(static_cast<u8>(Message::Input));
    out.varint(host_tick());
    const std::size_t count = std::min(waiting_.size(), kMostSent);
    out.varint(count > 0 ? waiting_.front().number : 0);
    out.varint(count);
    for (std::size_t i = 0; i < count; ++i) write(out, waiting_[i].input);
    out_.push_back({false, out.take()});
}

bool Client::tick(const PlayerInput& own) {
    events_ = std::exchange(arriving_, {});
    if (state_ == State::Refused || slot_ < 0 || snapshots_.empty()) return false;
    const bool first = state_ == State::Joining;
    if (!first && !fresh_ && static_cast<int>(waiting_.size()) >= settings_.farthest) {
        send_inputs();  // the host does not answer: waiting is better than a world of guesses
        return false;
    }
    if (fresh_) {
        fresh_ = false;
        if (!first) smoother_.shown(world_);
        if (!world_.load_state(snapshots_.back().data)) {
            SH_LOG_ERROR(NET, "the state of the host does not fit this version of the game");
            state_ = State::Refused;
            return false;
        }
        std::erase_if(waiting_, [&](const Own& entry) { return entry.number <= used_; });
        for (const Own& entry : waiting_) play(entry.input);
        if (!first) smoother_.corrected(world_);
        state_ = State::Playing;
    }
    waiting_.push_back({++number_, own});
    send_inputs();
    play(own);
    smoother_.fade();
    return true;
}

}  // namespace blasto::session
