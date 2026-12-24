// A host and its clients in one process, with a bad network between them: what arrives late, twice as late or never.
#include "net/transport/netem.h"
#include "party.h"
#include "session/client.h"
#include "session/host.h"

#include <cmath>
#include <functional>

namespace {

using namespace blasto;
using namespace blasto::session;
using test::apart;

constexpr u64 kTickMs = 33;

u64 hash_of(const std::vector<u8>& data) {
    World world(test::disc_source());
    return world.load_state(data) ? world.hash() : 0;
}

struct Remote {
    explicit Remote(sh::net::NetemSettings bad, u32 seed)
        : world(std::make_unique<World>(test::disc_source())),
          client(std::make_unique<Client>(*world)),
          to_host(bad, seed),
          to_client(bad, seed + 1) {}

    std::unique_ptr<World> world;
    std::unique_ptr<Client> client;
    sh::net::Netem<std::vector<u8>> to_host, to_client;
    Host::Peer peer = 0;
    std::vector<Event> heard;
    u64 sent_bytes = 0;
    Actor& body() { return *world->actor(world->player(client->slot()).actor); }
};

struct Room {
    explicit Room(s32 level, sh::net::NetemSettings bad = {}, HostSettings settings = {})
        : bad(bad),
          world(std::make_unique<World>(test::disc_source())),
          host(std::make_unique<Host>(*world, settings)) {
        levels(*world).begin_level(level);
        for (s32 i = 0; i < 250; ++i) world->tick({});
    }

    Remote& join() {
        remotes.push_back(std::make_unique<Remote>(bad, static_cast<u32>(remotes.size() * 10 + 1)));
        remotes.back()->peer = host->connect();
        return *remotes.back();
    }

    void tick(const TickInput& input) {
        for (auto& remote : remotes)
            for (const auto& bytes : remote->to_host.take(now)) host->receive(remote->peer, bytes);
        host->tick(input.players[0]);
        for (std::size_t i = 0; i < remotes.size(); ++i) {
            Remote& remote = *remotes[i];
            for (Packet& packet : host->take(remote.peer))
                remote.to_client.push(std::move(packet.bytes), packet.reliable, now);
            for (const auto& bytes : remote.to_client.take(now)) remote.client->receive(bytes);
            const std::size_t slot =
                remote.client->slot() < 0 ? i + 1 : static_cast<std::size_t>(remote.client->slot());
            remote.client->tick(input.players[slot % kMaxPlayers]);
            for (const Event& event : remote.client->events()) remote.heard.push_back(event);
            for (Packet& packet : remote.client->take()) {
                remote.sent_bytes += packet.bytes.size();
                remote.to_host.push(std::move(packet.bytes), packet.reliable, now);
            }
        }
        now += kTickMs;
    }

    void run(s32 ticks, const std::function<TickInput(s32)>& inputs = [](s32) { return TickInput{}; }) {
        for (s32 i = 0; i < ticks; ++i) tick(inputs(i));
    }

    sh::net::NetemSettings bad;
    std::unique_ptr<World> world;
    std::unique_ptr<Host> host;
    std::vector<std::unique_ptr<Remote>> remotes;
    u64 now = 1000;
};

const sh::net::NetemSettings kBad{.delay_ms = 50, .jitter_ms = 25, .loss_percent = 5};

TickInput walking(s32 tick) {
    TickInput input;
    for (std::size_t slot = 1; slot < 4; ++slot) {
        const s32 phase = (tick + static_cast<s32>(slot) * 17) % 120;
        input.players[slot].buttons = phase < 50   ? kButtonUp
                                      : phase < 70 ? kButtonUp | kButtonRight
                                      : phase < 90 ? kButtonCross
                                                   : kButtonDown;
    }
    return input;
}

}  // namespace

SH_TEST(inputs_and_events_survive_the_way) {
    PlayerInput input{.buttons = 0xF0F1,
                      .left_x = -127,
                      .left_y = 5,
                      .right_x = 0,
                      .right_y = 127,
                      .has_view = 3,
                      .view_yaw = -2000,
                      .view_pitch = 77,
                      .request = MenuRequest::Talkativeness,
                      .request_value = 9};
    Event event;
    event.type = EventType::PlaySound;
    event.player = 2;
    event.pos = {-5, 1 << 30, 7};
    event.args = {1, -2, 3, 0, 0x7FFFFFFF, -1};
    event.text = "text";
    sh::net::Writer out;
    write(out, input);
    write(out, PlayerInput{});
    write(out, event);
    sh::net::Reader in(out.bytes());
    const PlayerInput back = read_input(in);
    SH_CHECK(back.buttons == input.buttons && back.left_x == -127 && back.left_y == 5 && back.right_y == 127);
    SH_CHECK(back.has_view == 3 && back.view_yaw == -2000 && back.view_pitch == 77);
    SH_CHECK(back.request == MenuRequest::Talkativeness && back.request_value == 9);
    SH_CHECK(read_input(in).buttons == 0);
    const Event heard = read_event(in);
    SH_CHECK(in.at_end());
    SH_CHECK(heard.type == event.type && heard.player == 2 && heard.pos == event.pos && heard.args == event.args &&
             heard.text == "text");
}

SH_TEST(a_state_is_what_the_base_and_the_changes_make) {
    for (const s32 level : {1, 9, 17}) {
        test::Party party(level, 4);
        test::RandomPlayers players(3);
        std::vector<Snapshot> states;
        for (s32 i = 0; i < 240; ++i) {
            party.world->tick(players.next(4));
            if (i % 8 == 0) states.push_back(take_snapshot(*party.world, static_cast<u32>(i + 1)));
        }
        const auto whole = decode(nullptr, encode(nullptr, states.front()));
        SH_CHECK(whole && whole->data == states.front().data);
        for (std::size_t i = 1; i < states.size(); ++i) {
            const Snapshot& base = states[i - std::min<std::size_t>(i, 1 + i % 5)];
            const std::vector<u8> bytes = encode(&base, states[i]);
            const auto now = decode(&base, bytes);
            SH_CHECK(now && now->data == states[i].data && now->tick == states[i].tick);
            SH_CHECK(!decode(nullptr, bytes));
            // Damaged or cut bytes are refused, whatever they say.
            for (std::size_t n = 0; n < bytes.size(); n += 97) {
                std::vector<u8> damaged = bytes;
                damaged[n] ^= 0x55;
                const auto wrong = decode(&base, damaged);
                SH_CHECK(!wrong || wrong->data == states[i].data);
                damaged.resize(n);
                SH_CHECK(!decode(&base, damaged));
            }
        }
    }
}

SH_TEST(somebody_joins_in_the_middle) {
    for (const s32 level : {1, 12, 21}) {
        Room room(level, kBad);
        Remote& remote = room.join();
        room.run(60);
        SH_CHECK(remote.client->state() == Client::State::Playing);
        SH_CHECK(remote.client->slot() == 1);
        SH_CHECK(room.world->player(1).connected == 1);
        SH_CHECK(remote.world->game().level_id == level);
        // The state is the host's to the last bit.
        std::map<u32, u64> hashes;
        s32 compared = 0;
        room.run(200, walking);
        for (s32 i = 0; i < 100; ++i) {
            room.tick(walking(i));
            hashes[room.host->ticks()] = room.world->hash();
            const Snapshot* last = remote.client->last_snapshot();
            if (i % 10 != 0 || !hashes.contains(last->tick)) continue;
            SH_CHECK(hash_of(last->data) == hashes[last->tick]);
            ++compared;
        }
        SH_CHECK(compared >= 8);
    }
}

SH_TEST(the_client_moves_and_sees_it_at_once) {
    Room room(1, kBad);
    Remote& remote = room.join();
    room.run(90);
    const Vec3i before = room.world->actor(room.world->player(1).actor)->pos, shown = remote.body().pos;
    TickInput forward;
    forward.players[1].buttons = kButtonUp;
    s32 at_once = 0;
    for (s32 i = 0; i < 20; ++i) {
        room.tick(forward);
        const s32 there = apart(room.world->actor(room.world->player(1).actor)->pos, before),
                  here = apart(remote.body().pos, shown);
        SH_CHECK(here >= there);
        if (there == 0) at_once = here;
    }
    SH_CHECK(at_once > 50);  // he walked before the host knew of it
    SH_CHECK(apart(room.world->actor(room.world->player(1).actor)->pos, before) > 300);
    room.run(60);
    // Everybody stands: both worlds agree.
    SH_CHECK(apart(room.world->actor(room.world->player(1).actor)->pos, remote.body().pos) < 5);
}

// What the picture of a client does: his own man and the others go on without jumps, though packets are lost. How even
// a motion is: the largest change of the way made in a tick.
SH_TEST(corrections_are_smooth) {
    struct Track {
        std::array<Vec3i, 3> p{};
        double worst = 0;
        void add(const Vec3i& pos, bool counts) {
            p = {p[1], p[2], pos};
            const double change = std::hypot(p[2].x - 2 * p[1].x + p[0].x, p[2].z - 2 * p[1].z + p[0].z);
            if (counts) worst = std::max(worst, change);
        }
    };
    Room room(12, {.delay_ms = 60, .jitter_ms = 30, .loss_percent = 8});
    for (int i = 0; i < 3; ++i) room.join();
    room.run(120);
    Remote& remote = *room.remotes[0];
    std::array<Track, 4> truth, plain, smooth;
    for (s32 i = 0; i < 600; ++i) {
        room.tick(walking(i));
        for (int slot = 1; slot < 4; ++slot) {
            const std::size_t n = static_cast<std::size_t>(slot);
            const EntityRef ref = remote.world->player(slot).actor;
            const Vec3i pos = remote.world->actor(ref)->pos, offset = remote.client->smoother().offset(ref);
            truth[n].add(room.world->actor(room.world->player(slot).actor)->pos, i > 3);
            plain[n].add(pos, i > 3);
            smooth[n].add({pos.x + offset.x, pos.y + offset.y, pos.z + offset.z}, i > 3);
        }
    }
    for (std::size_t n = 1; n < 4; ++n) {
        std::printf(
            "  player %zu as player 1 sees him, largest change of his way in a tick: host %.0f, guessed %.0f, smoothed "
            "%.0f units\n",
            n, truth[n].worst, plain[n].worst, smooth[n].worst);
        SH_CHECK(smooth[n].worst < truth[n].worst + 120);
    }
    std::printf("  inputs that came too late: %llu of 1800\n",
                static_cast<unsigned long long>(room.host->statistics().missing_inputs));
}

SH_TEST(events_arrive_once_and_in_order) {
    Room room(1, kBad);
    Remote& remote = room.join();
    room.run(90);
    remote.heard.clear();
    std::vector<Event> made;
    for (s32 i = 0; i < 300; ++i) {
        TickInput input = i < 270 ? walking(i) : TickInput{};
        if (i < 270 && i % 6 < 3) input.players[0].buttons = kButtonSquare;
        room.tick(input);
        if (i < 270)
            for (const Event& event : room.world->events())
                if (event.player < 0 || event.player == 1) made.push_back(event);
    }
    SH_CHECK(made.size() > 20);
    SH_CHECK(remote.heard.size() >= made.size());
    // What was under way before the count began comes first.
    const auto same = [](const Event& a, const Event& b) {
        return a.type == b.type && a.args == b.args && a.pos == b.pos && a.bank == b.bank;
    };
    const auto found = std::search(remote.heard.begin(), remote.heard.end(), made.begin(), made.end(), same);
    SH_CHECK(found != remote.heard.end());
}

SH_TEST(three_clients_come_and_go) {
    Room room(1, kBad);
    for (int i = 0; i < 4; ++i) room.join();
    room.run(100, walking);
    int playing = 0, refused = 0;
    for (const auto& remote : room.remotes) {
        playing += remote->client->state() == Client::State::Playing;
        refused += remote->client->state() == Client::State::Refused;
    }
    SH_CHECK(playing == 3 && refused == 1);  // four players at most
    const int free = room.remotes[1]->client->slot();
    room.remotes[1]->client->leave();
    room.run(60);
    int connected = 0;
    for (const PlayerState& player : room.world->players()) connected += player.connected;
    SH_CHECK(connected == 3);
    SH_CHECK(room.host->slot_of(room.remotes[1]->peer) == -1);
    Remote& back = room.join();
    room.run(60);
    SH_CHECK(back.client->state() == Client::State::Playing && back.client->slot() == free);
}

SH_TEST(a_silent_network_is_survived) {
    Room room(1, {.delay_ms = 40, .spike_ms = 2500, .spike_every_ms = 6000});
    Remote& remote = room.join();
    room.run(600, walking);
    room.bad = {};
    remote.to_client.set({});
    remote.to_host.set({});
    room.run(60);
    SH_CHECK(remote.client->state() == Client::State::Playing);
    SH_CHECK(room.host->ticks() - remote.client->host_tick() < 5);
    SH_CHECK(apart(room.world->actor(room.world->player(1).actor)->pos, remote.body().pos) < 5);
}

SH_TEST(size_of_what_is_sent) {
    for (const s32 level : {1, 9, 17}) {
        for (const int every : {1, 3}) {
            Room room(level, {.delay_ms = 50}, {.snapshot_every = every});
            for (int i = 0; i < 3; ++i) room.join();
            test::RandomPlayers players(5);
            room.run(300, [&](s32) { return players.next(4); });
            const Host::Statistics& s = room.host->statistics();
            const double seconds = 300 / 30.0, clients = 3;
            std::printf(
                "  level %2d, a state every %d: whole %5.1f KB (raw %5.1f), changes %5.0f bytes on average, %5llu at "
                "most; "
                "to a client %4.0f kbit/s, events %3.0f; from a client %3.0f kbit/s; inputs that came too late %llu\n",
                level, every, static_cast<double>(s.whole_bytes) / static_cast<double>(s.whole_count) / 1024,
                static_cast<double>(room.world->save_state().size()) / 1024,
                static_cast<double>(s.tick_bytes) / static_cast<double>(s.tick_count),
                static_cast<unsigned long long>(s.largest_tick),
                static_cast<double>(s.tick_bytes) * 8 / 1000 / seconds / clients,
                static_cast<double>(s.event_bytes) * 8 / 1000 / seconds / clients,
                static_cast<double>(room.remotes[0]->sent_bytes) * 8 / 1000 / seconds,
                static_cast<unsigned long long>(s.missing_inputs));
            SH_CHECK(s.whole_bytes / s.whole_count < 64 * 1024);
            SH_CHECK(s.tick_bytes / s.tick_count < 4 * 1024);
        }
    }
}
