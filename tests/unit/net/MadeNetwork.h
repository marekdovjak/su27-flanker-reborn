// A network made by a test: computers with addresses, datagrams that are late, lost, doubled and swapped by a generator
// of its own, the time the test's (.claude/docs/network.md "Tests").
#pragma once

#include "net/Datagrams.h"
#include "net/Packet.h"

#include <array>
#include <cstddef>
#include <span>

namespace reborn::test
{

class MadeNetwork
{
public:
    static constexpr size_t kComputers = 18;

    uint32_t now = 0;         // ms
    uint32_t delay = 0;       // of every datagram
    uint32_t delaySpread = 0; // up to this much more, each its own: they overtake each other
    uint32_t lostOf256 = 0;
    uint32_t doubledOf256 = 0;
    uint32_t sent = 0;
    uint32_t bytesSent = 0;
    uint32_t lost = 0;
    uint32_t noRoom = 0; // datagrams the test's room did not hold: a test checks it stays 0

    // What a test does to each datagram on its way.
    class OnTheWay
    {
    public:
        virtual void pass(const net::Address& to, std::array<uint8_t, net::kPacketBytes>& bytes, size_t& size) = 0;

    protected:
        ~OnTheWay() = default;
    };

    OnTheWay* onTheWay = nullptr;

    class Computer final : public net::Datagrams
    {
    public:
        MadeNetwork* network = nullptr;
        net::Address address;
        bool connected = true; // else nothing comes or goes

        void send(const net::Address& to, std::span<const uint8_t> bytes) override
        {
            if (connected)
            {
                network->put(address, to, bytes);
            }
        }

        size_t receive(net::Address& from, std::span<uint8_t> into) override
        {
            return connected ? network->take(address, from, into) : 0;
        }

        bool isOwn(const net::Address& other) const override
        {
            return other == address;
        }
    };

    MadeNetwork()
    {
        for (size_t i = 0; i < kComputers; ++i)
        {
            computers[i].network = this;
            computers[i].address = {{192, 168, 1, static_cast<uint8_t>(10 + i)}, net::kPort};
        }
    }

    std::array<Computer, kComputers> computers;

    uint32_t random()
    {
        random_ = random_ * 1664525u + 1013904223u;
        return random_ >> 8;
    }

    void seed(uint32_t seed)
    {
        random_ = seed;
    }

    void put(const net::Address& from, const net::Address& to, std::span<const uint8_t> bytes)
    {
        ++sent;
        bytesSent += static_cast<uint32_t>(bytes.size());

        if ((random() & 0xFF) < lostOf256)
        {
            ++lost;
            return;
        }

        const int times = (random() & 0xFF) < doubledOf256 ? 2 : 1;

        for (int i = 0; i < times; ++i)
        {
            Datagram* datagram = nullptr;

            for (Datagram& room : datagrams_)
            {
                if (room.size == 0)
                {
                    datagram = &room;
                    break;
                }
            }

            if (datagram == nullptr || bytes.size() > datagram->bytes.size())
            {
                ++noRoom;
                return;
            }

            datagram->from = from;
            datagram->to = to;
            datagram->size = bytes.size();
            datagram->order = ++order_;
            datagram->at = now + delay + (delaySpread != 0 ? random() % delaySpread : 0);

            for (size_t b = 0; b < bytes.size(); ++b)
            {
                datagram->bytes[b] = bytes[b];
            }

            if (onTheWay != nullptr)
            {
                onTheWay->pass(to, datagram->bytes, datagram->size);
            }
        }
    }

    size_t take(const net::Address& to, net::Address& from, std::span<uint8_t> into)
    {
        Datagram* first = nullptr;

        for (Datagram& datagram : datagrams_)
        {
            if (datagram.size != 0 && datagram.to == to && datagram.at <= now &&
                (first == nullptr || datagram.at < first->at ||
                 (datagram.at == first->at && datagram.order < first->order)))
            {
                first = &datagram;
            }
        }

        if (first == nullptr)
        {
            return 0;
        }

        const size_t size = first->size < into.size() ? first->size : into.size();

        for (size_t b = 0; b < size; ++b)
        {
            into[b] = first->bytes[b];
        }

        from = first->from;
        first->size = 0;

        return size;
    }

private:
    struct Datagram
    {
        net::Address from;
        net::Address to;
        uint32_t at = 0;
        uint32_t order = 0;
        size_t size = 0;
        std::array<uint8_t, net::kPacketBytes> bytes{};
    };

    std::array<Datagram, 2048> datagrams_{};
    uint32_t random_ = 1;
    uint32_t order_ = 0;
};

} // namespace reborn::test
