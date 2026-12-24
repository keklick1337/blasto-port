// The byte format of messages and the simulated bad network.
#include "framework/sh_test.h"

#include "net/protocol/wire.h"
#include "net/transport/netem.h"
#include "net/transport/peer_link.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace net = sh::net;

SH_TEST(net_varints_and_strings_read_back) {
    net::Writer w;
    w.varint(0);
    w.varint(127);
    w.varint(128);
    w.varint(0xFFFFFFFFFFFFFFFFull);
    w.svarint(-1);
    w.svarint(-1000000);
    w.str("Café");
    w.i32(-5);
    const std::vector<std::uint8_t> bytes = w.take();
    net::Reader r(bytes);
    SH_CHECK(r.varint() == 0);
    SH_CHECK(r.varint() == 127);
    SH_CHECK(r.varint() == 128);
    SH_CHECK(r.varint() == 0xFFFFFFFFFFFFFFFFull);
    SH_CHECK(r.svarint() == -1);
    SH_CHECK(r.svarint() == -1000000);
    SH_CHECK(r.str(16) == "Café");
    SH_CHECK(r.i32() == -5);
    SH_CHECK(r.at_end());
}

SH_TEST(net_fixed_byte_order_is_little_endian) {
    net::Writer w;
    w.u32(0x11223344u);
    w.u16(0xA1B2);
    const std::vector<std::uint8_t> want = {0x44, 0x33, 0x22, 0x11, 0xB2, 0xA1};
    SH_CHECK(w.bytes() == want);
}

SH_TEST(net_reader_refuses_overruns_and_bad_text) {
    const std::vector<std::uint8_t> short_bytes = {0x05, 'a', 'b'};
    net::Reader r(short_bytes);
    SH_CHECK(r.str(64).empty());
    SH_CHECK(r.failed());
    SH_CHECK(r.u32() == 0);  // values after a failure are zero

    const std::vector<std::uint8_t> control = {0x02, 'a', 0x01};
    net::Reader r2(control);
    r2.str(64);
    SH_CHECK(r2.failed());

    const std::vector<std::uint8_t> overlong = {0x02, 0xC0, 0x80};  // an overlong NUL
    net::Reader r3(overlong);
    r3.str(64);
    SH_CHECK(r3.failed());

    const std::vector<std::uint8_t> too_long = {0x04, 'a', 'b', 'c', 'd'};
    net::Reader r4(too_long);
    r4.str(3);
    SH_CHECK(r4.failed());

    // A count larger than the rest of the buffer could hold is refused before anything is allocated.
    const std::vector<std::uint8_t> huge_count = {0xFF, 0xFF, 0x03};
    net::Reader r5(huge_count);
    SH_CHECK(r5.count(1000000, 4) == 0);
    SH_CHECK(r5.failed());

    SH_CHECK(net::valid_text("Гарри"));
    SH_CHECK(!net::valid_text(std::string("a\0b", 3)));
}

SH_TEST(net_netem_delays_jitters_and_drops) {
    net::Netem<int> off;
    SH_CHECK(off.push(1, false, 100));
    SH_CHECK(off.take(100).size() == 1);

    net::Netem<int> delay(net::NetemSettings{50, 0, 0});
    delay.push(1, true, 1000);
    delay.push(2, true, 1010);
    SH_CHECK(delay.take(1049).empty());
    SH_CHECK(delay.take(1050) == std::vector<int>{1});
    SH_CHECK(delay.take(1060) == std::vector<int>{2});

    // The reliable channel never reorders, whatever the jitter.
    net::Netem<int> jitter(net::NetemSettings{10, 200, 0}, 5);
    for (int i = 0; i < 100; ++i) jitter.push(i, true, static_cast<std::uint64_t>(i));
    const std::vector<int> got = jitter.take(100000);
    SH_CHECK(got.size() == 100);
    for (std::size_t i = 1; i < got.size(); ++i) SH_CHECK(got[i - 1] < got[i]);

    net::Netem<int> loss(net::NetemSettings{0, 0, 50}, 3);
    int kept = 0;
    for (int i = 0; i < 1000; ++i) kept += loss.push(i, false, 0) ? 1 : 0;
    SH_CHECK(kept > 400 && kept < 600);
    for (int i = 0; i < 100; ++i) SH_CHECK(loss.push(i, true, 0));  // reliable messages are never dropped

    // A lag spike of 300 ms at the end of every second: what arrives within it waits for its end, the rest flows.
    net::NetemSettings spiky;
    spiky.spike_ms = 300;
    spiky.spike_every_ms = 1000;
    net::Netem<int> spike(spiky);
    spike.push(1, false, 1000);  // the first arrival starts the count: 0 ms into the first second
    spike.push(2, false, 1500);
    spike.push(3, true, 1800);  // within the spike
    spike.push(4, false, 1950);
    SH_CHECK(spike.take(1500) == (std::vector<int>{1, 2}));
    SH_CHECK(spike.take(1999).empty());
    SH_CHECK(spike.take(2000) == (std::vector<int>{3, 4}));
    spike.push(5, false, 2100);
    SH_CHECK(spike.take(2100) == std::vector<int>{5});
}

// Two links in one process: the signaling texts are handed over directly.
SH_TEST(net_two_links_exchange_messages) {
    if (!net::transport_available()) SH_SKIP("built without the transport (SH_NET)");
    std::mutex mutex;
    std::vector<std::string> to_host, to_guest;
    net::IceSettings ice;
    ice.bind_address = "127.0.0.1";
    const auto post = [&mutex](std::vector<std::string>& box) {
        return [&mutex, &box](std::string text) {
            const std::lock_guard lock(mutex);
            box.push_back(std::move(text));
        };
    };
    const auto guest = net::PeerLink::create(ice, true, post(to_host));
    const auto host = net::PeerLink::create(ice, false, post(to_guest));
    SH_CHECK(guest && host);
    if (!guest || !host) return;
    bool sent = false, got = false;
    for (int i = 0; i < 500 && !got; ++i) {
        std::vector<std::string> a, b;
        {
            const std::lock_guard lock(mutex);
            a.swap(to_host);
            b.swap(to_guest);
        }
        for (const std::string& t : a) SH_CHECK(host->signal_in(t));
        for (const std::string& t : b) SH_CHECK(guest->signal_in(t));
        if (!sent && guest->state() == net::PeerLink::State::Open && host->state() == net::PeerLink::State::Open)
            sent = guest->send(true, {1, 2, 3});
        for (const net::LinkMessage& m : host->take()) got = m.reliable && m.bytes == std::vector<std::uint8_t>{1, 2, 3};
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    SH_CHECK(got);
    guest->close();
    host->close();
}
