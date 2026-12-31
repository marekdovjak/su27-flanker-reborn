// A file given to another device and taken from it, over a network made here (.claude/docs/sharing.md "Tests"): whole
// or not at all, whatever comes on the way.
#include "data/Sha256.h"
#include "net/Bytes.h"
#include "net/Sharing.h"
#include "net/Transport.h"
#include "unit/Test.h"
#include "unit/net/MadeNetwork.h"

#include <array>
#include <span>
#include <string_view>

using namespace reborn;
using namespace reborn::net;
using data::MissionFileKind;
using data::ShareEnd;
using reborn::test::MadeNetwork;
using reborn::test::Owned;

namespace
{
using Ip = std::array<uint8_t, 4>;
using Getting = Sharing::Getting;
using Sending = Sharing::Sending;

// A device on the made network; what is sent to an address where nobody is goes nowhere.
struct Wire final : Datagrams
{
    MadeNetwork* network = nullptr;
    size_t at = 0;
    uint32_t questions = 0;
    uint32_t elsewhere = 0; // sent to another port than the sharing's

    void send(const Address& to, std::span<const uint8_t> bytes) override
    {
        elsewhere += to.port != kSharingPort ? 1u : 0u;

        for (const MadeNetwork::Computer& computer : network->computers)
        {
            if (computer.address == to)
            {
                network->computers[at].send(to, bytes);
                return;
            }
        }

        ++questions;
    }

    size_t receive(Address& from, std::span<uint8_t> into) override
    {
        return network->computers[at].receive(from, into);
    }

    bool isOwn(const Address& address) const override
    {
        return network->computers[at].isOwn(address);
    }
};

constexpr size_t kRoom = 200000;

struct Home
{
    MadeNetwork network;
    std::array<Wire, 3> wires;
    std::array<Sharing, 3> devices;
    std::array<uint8_t, kRoom> file{};
    std::array<uint8_t, kRoom> room{};

    Home()
    {
        for (MadeNetwork::Computer& computer : network.computers)
        {
            computer.address.port = kSharingPort;
        }

        constexpr std::array<std::string_view, 3> kNames{"ALPHA", "BRAVO", "Android tablet"};

        for (size_t i = 0; i < devices.size(); ++i)
        {
            wires[i].network = &network;
            wires[i].at = i;
            open(i);
            devices[i].setName(kNames[i]);
        }

        uint32_t random = 7;

        for (uint8_t& byte : file)
        {
            random = random * 1103515245u + 12345u;
            byte = static_cast<uint8_t>(random >> 16);
        }
    }

    void open(size_t i)
    {
        const std::array<Ip, 1> own{network.computers[i].address.ip};

        devices[i].begin(wires[i], own, static_cast<uint32_t>(100 + i));
    }

    void run(uint32_t ms)
    {
        for (uint32_t passed = 0; passed < ms; passed += 10)
        {
            network.now += 10;

            for (Sharing& device : devices)
            {
                device.look(network.now);
            }
        }
    }

    SharedFile told(size_t size, MissionFileKind kind = MissionFileKind::Mission) const
    {
        SharedFile told;

        told.kind = kind;
        told.size = static_cast<uint32_t>(size);
        told.digest = data::Sha256::of(std::span(file).first(size));
        told.name.set(kind == MissionFileKind::Track ? "DAWN-1.TRK" : "DAWN.MIS");
        told.title.set("Dawn patrol");

        return told;
    }

    // Offered by its address, without the search.
    bool offer(size_t from, size_t to, size_t size, uint64_t share)
    {
        Sharing::Device device;

        device.at = network.computers[to].address;

        return devices[from].offer(device, told(size), std::span(file).first(size), share, network.now);
    }

    void keep(size_t by)
    {
        devices[by].keep(std::span(room).first(devices[by].incoming().file.size), network.now);
    }

    bool same(size_t size) const
    {
        for (size_t i = 0; i < size; ++i)
        {
            if (room[i] != file[i])
            {
                return false;
            }
        }

        return true;
    }

    Getting got(size_t by) const
    {
        return devices[by].incoming().state;
    }

    Sending gave(size_t by) const
    {
        return devices[by].outgoing().state;
    }

    ShareEnd gaveEnd(size_t by) const
    {
        return devices[by].outgoing().end;
    }

    // A packet as if sent by the computer `from`, true to its form.
    void forge(size_t from, size_t to, const SharingPacket& says)
    {
        Packet packet;

        writeSharing(packet, says);
        network.computers[from].send(network.computers[to].address, packet.whole());
    }
};
} // namespace

TEST_CASE("sharing: a device is found, asked, and gets the file as it is")
{
    Owned<Home> home;

    home->network.delay = 5;
    home->devices[0].lookFor(77, home->network.now);
    home->run(400);
    REQUIRE(home->devices[0].devices().size() == 2); // not itself

    const Sharing::Device bravo = home->devices[0].devices()[0];

    CHECK(bravo.name.view() == "BRAVO");
    CHECK(bravo.at == home->network.computers[1].address);
    CHECK(home->devices[0].devices()[1].name.view() == "Android tablet");
    CHECK(home->devices[1].devices().empty()); // it only answers

    const size_t size = 100001;

    REQUIRE(home->devices[0].offer(bravo, home->told(size, MissionFileKind::Track), std::span(home->file).first(size),
                                   5, home->network.now));
    CHECK(home->gave(0) == Sending::Offered);
    CHECK_FALSE(home->offer(0, 2, 10, 6)); // one at a time
    home->run(5000);
    CHECK(home->gave(0) == Sending::Asked);
    REQUIRE(home->got(1) == Getting::Asked);

    const Sharing::Incoming& incoming = home->devices[1].incoming();

    CHECK(incoming.name.view() == "ALPHA");
    CHECK(incoming.file == home->told(size, MissionFileKind::Track));
    CHECK(incoming.done == 0); // nothing came before the yes
    CHECK(home->network.bytesSent < 20000);

    home->keep(1);
    home->run(3000);
    REQUIRE(home->got(1) == Getting::Whole);
    CHECK(home->same(size));
    CHECK(home->gave(0) == Sending::Going); // not kept until it is written
    home->devices[1].written(ShareEnd::Kept, home->network.now);
    CHECK(home->got(1) == Getting::Ended);
    home->devices[1].seen();
    home->run(100);
    CHECK(home->gave(0) == Sending::Ended);
    CHECK(home->gaveEnd(0) == ShareEnd::Kept);
    CHECK(home->got(1) == Getting::Nothing);
    CHECK(home->got(2) == Getting::Nothing);
    CHECK(home->network.noRoom == 0);
    CHECK(home->wires[0].elsewhere == 0); // never to the network game's port
    CHECK(home->wires[1].elsewhere == 0);
}

TEST_CASE("sharing: whole over a network that loses, doubles, delays and swaps")
{
    for (const size_t size : {size_t{1}, kPieceBytes - 1, kPieceBytes, kPieceBytes + 1, kPieceBytes * kPiecesAtOnce,
                              kPieceBytes * kPiecesAtOnce + 1, size_t{60000}})
    {
        for (uint32_t seed = 1; seed <= 4; ++seed)
        {
            CAPTURE(size);
            CAPTURE(seed);

            Owned<Home> home;

            home->network.seed(seed);
            home->network.delay = 5;
            home->network.delaySpread = 120;
            home->network.lostOf256 = 51;
            home->network.doubledOf256 = 40;
            REQUIRE(home->offer(0, 1, size, seed));
            home->run(3000);
            REQUIRE(home->got(1) == Getting::Asked);
            home->keep(1);

            for (int i = 0; i < 60 && home->got(1) != Getting::Whole; ++i)
            {
                home->run(500);
            }

            REQUIRE(home->got(1) == Getting::Whole);
            CHECK(home->same(size));
            home->devices[1].written(ShareEnd::Kept, home->network.now);
            home->devices[1].seen();
            home->run(6000); // the End may be lost: told again when the offer comes again
            CHECK(home->gaveEnd(0) == ShareEnd::Kept);
            CHECK(home->got(1) == Getting::Nothing); // the late ones ask nothing anew
            CHECK(home->network.noRoom == 0);
        }
    }
}

namespace
{
// Every third datagram gets another byte somewhere; with `closed` its sum is right again.
struct Spoiler final : MadeNetwork::OnTheWay
{
    uint32_t random = 1;
    bool closed = false;
    uint32_t spoiled = 0;

    uint32_t next()
    {
        random = random * 1103515245u + 12345u;
        return random >> 12;
    }

    void pass(const Address&, std::array<uint8_t, kPacketBytes>& bytes, size_t& size) override
    {
        if (next() % 3 != 0)
        {
            return;
        }

        ++spoiled;

        const uint32_t how = next() % 8;

        if (how == 0)
        {
            size = next() % size + 1; // cut
        }

        const size_t at = closed ? sizeof(PacketHead) + next() % (kPacketBytes - sizeof(PacketHead)) : next() % size;

        if (at < size)
        {
            bytes[at] = static_cast<uint8_t>(bytes[at] ^ (1u << (next() % 8)));
        }

        if (closed && size > sizeof(PacketHead))
        {
            Packet packet;

            packet.bytes = bytes;
            packet.size = static_cast<uint16_t>(size);
            packet.close(PacketKind::Share, false, 0);
            bytes = packet.bytes;
        }
    }
};
} // namespace

TEST_CASE("sharing: damaged packets are as lost ones")
{
    Owned<Home> home;
    Spoiler spoiler;

    home->network.onTheWay = &spoiler;
    REQUIRE(home->offer(0, 1, 60000, 5));
    home->run(2000);
    REQUIRE(home->got(1) == Getting::Asked);
    CHECK(home->devices[1].incoming().file == home->told(60000));
    home->keep(1);
    home->run(8000);
    REQUIRE(home->got(1) == Getting::Whole);
    CHECK(home->same(60000));
    CHECK(spoiler.spoiled > 50);
}

TEST_CASE("sharing: changed packets with a right sum never make another file")
{
    uint32_t whole = 0;
    uint32_t broken = 0;

    for (uint32_t seed = 1; seed <= 60; ++seed)
    {
        CAPTURE(seed);

        Owned<Home> home;
        Spoiler spoiler;

        spoiler.random = seed;
        spoiler.closed = true;
        home->network.onTheWay = &spoiler;

        const size_t size = 4000;

        REQUIRE(home->offer(0, 1, size, 5));
        home->devices[0].lookFor(9, home->network.now);

        for (int i = 0; i < 400; ++i)
        {
            home->run(50);

            if (home->got(1) == Getting::Asked)
            {
                if (home->devices[1].incoming().file.size > kRoom)
                {
                    home->devices[1].refuse(home->network.now);
                }
                else
                {
                    home->keep(1);
                }
            }

            if (home->got(1) == Getting::Whole)
            {
                CHECK(data::Sha256::of(std::span(home->room).first(home->devices[1].incoming().file.size)) ==
                      home->devices[1].incoming().file.digest);
                CHECK(home->devices[1].incoming().file.size == size);
                CHECK(home->same(size));
                ++whole;
                home->devices[1].written(ShareEnd::Kept, home->network.now);
            }

            if (home->got(1) == Getting::Ended)
            {
                broken += home->devices[1].incoming().end == ShareEnd::Broken ? 1u : 0u;
                home->devices[1].seen();
            }
        }

        CHECK(home->network.noRoom == 0);
        CHECK(home->devices[0].devices().size() <= Sharing::kDevices);
    }

    CHECK(broken > 0); // a piece changed so is found by the file's digest
    CHECK(whole > 0);
}

TEST_CASE("sharing: no, no answer, given up, stopped")
{
    Owned<Home> home;

    REQUIRE(home->offer(0, 1, 5000, 1));
    home->run(100);
    home->devices[1].refuse(home->network.now);
    CHECK(home->devices[1].incoming().end == ShareEnd::No);
    home->devices[1].seen();
    home->run(100);
    CHECK(home->gaveEnd(0) == ShareEnd::No);

    REQUIRE(home->offer(0, 1, 5000, 2));
    home->run(Sharing::kAnswerWithin - 1000);
    CHECK(home->got(1) == Getting::Asked);
    CHECK(home->gave(0) == Sending::Asked);
    home->run(2000);
    CHECK(home->devices[1].incoming().end == ShareEnd::NoAnswer);
    home->devices[1].seen();
    CHECK(home->gaveEnd(0) == ShareEnd::NoAnswer);
    home->keep(1); // too late: nothing
    CHECK(home->got(1) == Getting::Nothing);

    // Given up while the person is asked: the question goes, and a late offer does not bring it back.
    home->open(1);
    REQUIRE(home->offer(0, 2, 5000, 3));
    home->run(100);
    CHECK(home->got(2) == Getting::Asked);
    home->devices[0].giveUp();
    CHECK(home->gaveEnd(0) == ShareEnd::GivenUp);
    home->run(100);
    CHECK(home->got(2) == Getting::Ended);
    CHECK(home->devices[2].incoming().end == ShareEnd::GivenUp);
    home->devices[2].seen();

    SharingPacket late;

    late.kind = SharingKind::Offer;
    late.share = 3;
    late.file = home->told(5000);
    home->forge(0, 2, late);
    home->run(100);
    CHECK(home->got(2) == Getting::Nothing);

    // Stopped by the one who gets it.
    home->network.delay = 40;
    REQUIRE(home->offer(0, 2, kRoom, 4));
    home->run(200);
    home->keep(2);
    home->run(300);
    CHECK(home->got(2) == Getting::Going);
    CHECK(home->gave(0) == Sending::Going);
    CHECK(home->devices[2].incoming().done > 0);
    home->devices[2].stop(home->network.now);
    home->devices[2].seen();
    home->run(200);
    CHECK(home->gaveEnd(0) == ShareEnd::Stopped);
    CHECK(home->got(2) == Getting::Nothing);
}

TEST_CASE("sharing: one of the two gone at any time ends it for the other")
{
    // Before the offer comes, while the person is asked, in the middle.
    for (int when = 0; when < 3; ++when)
    {
        for (const size_t gone : {size_t{0}, size_t{1}})
        {
            CAPTURE(when);
            CAPTURE(gone);

            Owned<Home> home;

            home->network.delay = 40;
            home->network.computers[gone].connected = when != 0;
            REQUIRE(home->offer(0, 1, kRoom, 5));
            home->run(200);

            if (when == 2)
            {
                home->keep(1);
                home->run(300);
                CHECK(home->got(1) == Getting::Going);
            }

            home->network.computers[gone].connected = false;
            home->run(Sharing::kSilence + 1000);
            CHECK(home->gave(0) == Sending::Ended);
            CHECK(home->gaveEnd(0) == ShareEnd::Gone);

            if (when == 0)
            {
                CHECK(home->got(1) == Getting::Nothing);
            }
            else
            {
                CHECK(home->got(1) == Getting::Ended);
                CHECK(home->devices[1].incoming().end == ShareEnd::Gone);
                home->devices[1].seen();
            }

            // Back again: the same two share as if nothing had happened.
            home->network.computers[gone].connected = true;
            home->run(1000);
            REQUIRE(home->offer(0, 1, 3000, 6));
            home->run(500);
            REQUIRE(home->got(1) == Getting::Asked);
            home->keep(1);
            home->run(1000);
            CHECK(home->got(1) == Getting::Whole);
            CHECK(home->same(3000));
        }
    }
}

TEST_CASE("sharing: a program that ends or flies tells the other, and is no longer found")
{
    Owned<Home> home;

    home->devices[0].lookFor(77, home->network.now);
    home->run(400);
    CHECK(home->devices[0].devices().size() == 2);
    REQUIRE(home->offer(0, 1, 5000, 1));
    home->run(100);
    CHECK(home->got(1) == Getting::Asked);
    CHECK(home->devices[1].busy());
    home->devices[1].end();
    home->run(100);
    CHECK(home->gaveEnd(0) == ShareEnd::Stopped);
    home->run(Sharing::kForgotten + 500);
    CHECK(home->devices[0].devices().size() == 1);

    REQUIRE(home->offer(0, 2, 5000, 2));
    home->run(100);
    CHECK(home->got(2) == Getting::Asked);
    home->devices[0].end();
    home->run(100);
    CHECK(home->devices[2].incoming().end == ShareEnd::GivenUp);
    CHECK_FALSE(home->devices[0].look(home->network.now));
}

TEST_CASE("sharing: one question at a time, and not without an end")
{
    Owned<Home> home;

    REQUIRE(home->offer(0, 1, 5000, 1));
    home->run(100);
    REQUIRE(home->offer(2, 1, 4000, 2));
    home->run(100);
    CHECK(home->gaveEnd(2) == ShareEnd::Busy);
    CHECK(home->devices[1].incoming().file.size == 5000); // the first one's question stays
    CHECK(home->devices[1].incoming().name.view() == "ALPHA");
    home->devices[1].refuse(home->network.now);
    home->devices[1].seen();

    // Two more without a yes: then nobody is asked for a while, and the device is not found.
    for (uint64_t share = 3; share <= 4; ++share)
    {
        home->run(100);
        REQUIRE(home->offer(share == 3 ? 0u : 2u, 1, 5000, share));
        home->run(100);
        REQUIRE(home->got(1) == Getting::Asked);
        home->devices[1].refuse(home->network.now);
        home->devices[1].seen();
    }

    home->run(100);
    REQUIRE(home->offer(0, 1, 5000, 5));
    home->devices[2].lookFor(77, home->network.now);
    home->run(1000);
    CHECK(home->got(1) == Getting::Nothing);
    CHECK(home->gaveEnd(0) == ShareEnd::No);
    REQUIRE(home->devices[2].devices().size() == 1);
    CHECK(home->devices[2].devices()[0].name.view() == "ALPHA");

    // Closed and opened again (a flight between) changes nothing of it; the time does.
    home->devices[1].end();
    home->open(1);
    home->run(4000);
    CHECK(home->devices[2].devices().size() == 1);
    home->run(Sharing::kQuiet);
    CHECK(home->devices[2].devices().size() == 2);
    REQUIRE(home->offer(0, 1, 5000, 6));
    home->run(100);
    CHECK(home->got(1) == Getting::Asked);
}

TEST_CASE("sharing: a device that takes nothing is not found nor asked, and gives as any other")
{
    Owned<Home> home;

    home->devices[0].setTakes(false);
    home->devices[0].lookFor(77, home->network.now);
    home->devices[1].lookFor(78, home->network.now);
    home->run(400);
    REQUIRE(home->devices[1].devices().size() == 1);
    CHECK(home->devices[1].devices()[0].name.view() == "Android tablet");
    CHECK(home->devices[0].devices().size() == 2);
    REQUIRE(home->offer(1, 0, 5000, 1)); // by one who knows its address all the same
    home->run(100);
    CHECK(home->got(0) == Getting::Nothing);
    CHECK(home->gaveEnd(1) == ShareEnd::No);
    REQUIRE(home->offer(0, 1, 5000, 2));
    home->run(100);
    CHECK(home->got(1) == Getting::Asked);
    home->devices[0].setTakes(true);
    home->run(4000);
    CHECK(home->devices[1].devices().size() == 2);
}

TEST_CASE("sharing: a yes lets the next ones ask")
{
    Owned<Home> home;

    for (uint64_t share = 1; share <= 8; ++share)
    {
        REQUIRE(home->offer(0, 1, 2000, share));
        home->run(100);
        REQUIRE(home->got(1) == Getting::Asked);

        if (share % 3 == 0)
        {
            home->keep(1);
            home->run(200);
            home->devices[1].written(share == 3 ? ShareEnd::NotSound : ShareEnd::NotWritten, home->network.now);
            home->run(20);
            CHECK(home->gaveEnd(0) == (share == 3 ? ShareEnd::NotSound : ShareEnd::NotWritten));
        }
        else
        {
            home->devices[1].refuse(home->network.now);
        }

        home->devices[1].seen();
        home->run(100);
    }
}

TEST_CASE("sharing: what cannot be shared is not offered, and not asked about")
{
    Owned<Home> home;

    CHECK_FALSE(home->offer(0, 1, 0, 1));

    Sharing::Device device;

    device.at = home->network.computers[1].address;
    CHECK_FALSE(home->devices[0].offer(device, home->told(10), std::span(home->file).first(11), 1, 0));
    CHECK(home->gave(0) == Sending::Nothing);

    SharingPacket says;

    says.kind = SharingKind::Offer;
    says.file = home->told(1000);

    for (const uint32_t size : {uint32_t{0}, static_cast<uint32_t>(data::kMostSharedBytes) + 1, 0xFFFFFFFFu})
    {
        says.share += 1;
        says.file.size = size;
        home->forge(0, 1, says);
        home->run(50);
        CHECK(home->got(1) == Getting::Nothing);
    }

    // The largest one is asked about, its room is the program's to give.
    says.share += 1;
    says.file.size = static_cast<uint32_t>(data::kMostSharedBytes);
    home->forge(0, 1, says);
    home->devices[1].look(home->network.now);
    CHECK(home->got(1) == Getting::Asked);
    home->devices[1].keep(std::span(home->room), home->network.now); // not its size
    CHECK(home->got(1) == Getting::Asked);

    // The other one knows nothing of it and says so: the question does not wait for the silence.
    home->run(50);
    CHECK(home->got(1) == Getting::Ended);
    CHECK(home->devices[1].incoming().end == ShareEnd::GivenUp);
}

TEST_CASE("sharing: forged pieces and words of others change nothing")
{
    Owned<Home> home;

    home->network.delay = 40;

    const size_t size = 10 * kPieceBytes + 7;

    REQUIRE(home->offer(0, 1, size, 5));
    home->run(100);

    std::array<uint8_t, kPieceBytes> made{};
    SharingPacket piece;

    piece.kind = SharingKind::Piece;
    piece.share = 5;
    piece.bytes = made;
    home->forge(0, 1, piece); // before the yes
    home->run(50);
    CHECK(home->devices[1].incoming().done == 0);
    home->keep(1);
    home->devices[1].look(home->network.now);
    home->network.computers[0].connected = false; // only the made ones come
    home->forge(2, 1, piece);                     // another device's

    SharingPacket others = piece;

    const auto sends = [&](const SharingPacket& says)
    {
        home->network.computers[0].connected = true;
        home->forge(0, 1, says);
        home->network.computers[0].connected = false;
    };

    others.share = 6;
    sends(others); // another share's
    others = piece;
    others.piece = 11;
    sends(others); // past the end
    others.piece = 0xFFFF;
    sends(others);
    others.piece = 10; // the last one has 7 bytes
    sends(others);
    others.piece = 3;
    others.bytes = std::span<const uint8_t>(made).first(479);
    sends(others);

    SharingPacket end;

    end.kind = SharingKind::GivenUp;
    end.share = 5;
    home->forge(2, 1, end);
    home->run(200);
    CHECK(home->got(1) == Getting::Going);
    CHECK(home->devices[1].incoming().done == 0);

    // One that fits is taken: the whole is then not what was offered, and is not given on.
    sends(piece);
    home->run(100);
    CHECK(home->devices[1].incoming().done == kPieceBytes);
    home->network.computers[0].connected = true;
    home->run(2000);
    CHECK(home->got(1) == Getting::Ended);
    CHECK(home->devices[1].incoming().end == ShareEnd::Broken);
    CHECK(home->gaveEnd(0) == ShareEnd::Broken);

    // Nor does another device end what it has no part in.
    home->devices[1].seen();
    REQUIRE(home->offer(0, 1, size, 7));
    home->run(100);
    end.share = 7;
    end.kind = SharingKind::End;
    end.end = ShareEnd::Kept;
    home->forge(2, 0, end);
    end.share = 8;
    home->forge(1, 0, end);
    home->run(100);
    CHECK(home->gave(0) == Sending::Asked);
}

TEST_CASE("sharing: a device of another network is not heard")
{
    Owned<Home> home;

    home->network.computers[2].address.ip = {10, 0, 0, 5};
    home->open(2);
    REQUIRE(home->offer(2, 1, 5000, 1));
    home->run(500);
    CHECK(home->got(1) == Getting::Nothing);
    CHECK(home->gave(2) == Sending::Offered);
}

TEST_CASE("sharing: packets cut short, too long and changed are refused or read, never past their end")
{
    std::array<uint8_t, 100> bytes{};
    std::array<SharingPacket, 8> all;

    for (size_t i = 0; i < all.size(); ++i)
    {
        all[i].kind = static_cast<SharingKind>(i + 1);
        all[i].token = 1;
        all[i].device = 2;
        all[i].share = 3;
        all[i].wanted = 5;
        all[i].end = ShareEnd::Busy;
        all[i].name.set("ALPHA");
        all[i].file.name.set("DAWN.MIS");
        all[i].file.title.set("Dawn patrol");
        all[i].file.size = 7;
        all[i].bytes = bytes;
    }

    for (const SharingPacket& says : all)
    {
        CAPTURE(static_cast<int>(says.kind));

        Packet packet;

        writeSharing(packet, says);
        CHECK(openPacket(packet.whole()).has_value());

        const std::span<const uint8_t> data = packet.data();
        const std::optional<SharingPacket> read = readSharing(data);

        REQUIRE(read.has_value());
        CHECK(read->kind == says.kind);

        for (size_t size = 0; size < data.size(); ++size)
        {
            // A piece's bytes have no length of their own: the file's size tells it (forged pieces, above).
            const bool cutPiece = says.kind == SharingKind::Piece && size > data.size() - bytes.size();

            CHECK(readSharing(data.first(size)).has_value() == cutPiece);
        }

        std::array<uint8_t, Packet::kDataRoom> more{};

        for (size_t i = 0; i < data.size(); ++i)
        {
            more[i] = data[i];
        }

        CHECK(readSharing(std::span(more).first(data.size() + 1)).has_value() == (says.kind == SharingKind::Piece));

        for (size_t i = 0; i < data.size(); ++i)
        {
            for (const uint8_t value : {uint8_t{0}, uint8_t{0x7F}, uint8_t{0xFF}})
            {
                std::array<uint8_t, Packet::kDataRoom> changed = more;

                changed[i] = value;

                const std::optional<SharingPacket> other = readSharing(std::span(changed).first(data.size()));

                CHECK((!other || (other->name.view().size() <= 48 && other->file.title.view().size() <= 120)));
            }
        }
    }

    CHECK_FALSE(readSharing({}).has_value());
}

TEST_CASE("sharing: the network game's transport passes such a packet over")
{
    Owned<Home> home;
    Owned<Transport> host;
    MadeNetwork::Computer& computer = home->network.computers[5];

    computer.address.port = kPort;
    host->host(computer, home->network.now);

    const uint32_t sent = home->network.sent;
    SharingPacket says;

    for (int kind = 1; kind <= 8; ++kind)
    {
        says.kind = static_cast<SharingKind>(kind);
        says.end = ShareEnd::No;
        says.bytes = std::span<const uint8_t>(home->file).first(10);
        home->forge(0, 5, says);
    }

    home->network.now += 100;
    CHECK_FALSE(host->receive(home->network.now).has_value());
    CHECK(home->network.sent == sent + 8); // nothing answered
    CHECK_FALSE(host->active(1));
}
